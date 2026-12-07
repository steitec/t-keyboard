#include <string.h>
#include <unity.h>
#include <initializer_list>
#include <vector>
#include "Protocol.h"

using namespace kb;

void setUp() {}
void tearDown() {}

struct Rig {
    Protocol p;
    uint8_t state[kCols] = {};

    void send(std::initializer_list<uint8_t> bytes) {
        std::vector<uint8_t> v(bytes);
        p.onReceive(v.data(), v.size());
    }
    std::vector<uint8_t> read() {
        uint8_t buf[kMaxResponse] = {};
        const size_t n = p.onRequest(buf);
        return std::vector<uint8_t>(buf, buf + n);
    }
    void down(int col, int row) { state[col] |= (1u << row); p.onScan(state); }
    void up(int col, int row) { state[col] &= ~(1u << row); p.onScan(state); }
    void tap(int col, int row) { down(col, row); up(col, row); }
};

static void expectRead(Rig& r, std::initializer_list<uint8_t> want) {
    const std::vector<uint8_t> w(want);
    const std::vector<uint8_t> got = r.read();
    TEST_ASSERT_EQUAL(w.size(), got.size());
    TEST_ASSERT_EQUAL_UINT8_ARRAY(w.data(), got.data(), w.size());
}

static void test_boot_read_is_zero() {
    Rig r;
    expectRead(r, {0x00});
    TEST_ASSERT_TRUE(r.p.mode() == Mode::Key);
}

static void test_meshtastic_probe() {
    Rig r;
    r.send({0x04});
    expectRead(r, {0x00});
}

static void test_reset_via_0x04_hides_stale_char() {
    Rig r;
    r.tap(0, 0);  // 'q' queued, never read
    r.send({0x04});
    expectRead(r, {0x00});
}

static void test_chars_queued_not_lost() {
    Rig r;
    r.tap(0, 0);
    r.tap(0, 1);
    expectRead(r, {'q'});
    expectRead(r, {'w'});
    expectRead(r, {0x00});
}

static void test_raw_mode_five_bytes() {
    Rig r;
    r.send({0x03});
    r.down(2, 5);
    r.down(0, 0);
    expectRead(r, {0x01, 0x00, 0x20, 0x00, 0x00});
}

static void test_raw_mode_no_chars_after_return() {
    Rig r;
    r.send({0x03});
    r.tap(0, 0);
    r.send({0x04});
    expectRead(r, {0x00});
}

static void test_alt_b_in_raw_mode_toggles() {
    Rig r;
    r.send({0x03});
    r.down(0, 4);
    r.down(3, 4);
    TEST_ASSERT_EQUAL_UINT8(127, r.p.backlight().output());
}

static void test_brightness_cmd_no_fallthrough() {
    Rig r;
    r.send({0x01, 100, 0x05});
    TEST_ASSERT_EQUAL_UINT8(0, r.p.backlight().output());
    TEST_ASSERT_TRUE(r.p.backlight().asleep());
    r.send({0x06});
    TEST_ASSERT_EQUAL_UINT8(100, r.p.backlight().output());
}

static void test_brightness_without_argument_ignored() {
    Rig r;
    r.send({0x01});
    TEST_ASSERT_EQUAL_UINT8(0, r.p.backlight().output());
}

static void test_alt_b_duty_cmd() {
    Rig r;
    r.send({0x02, 50});
    r.down(0, 4);
    r.down(3, 4);
    TEST_ASSERT_EQUAL_UINT8(50, r.p.backlight().output());
}

static void test_multiple_commands_in_one_write() {
    Rig r;
    r.send({0x01, 90, 0x05, 0x06});
    TEST_ASSERT_EQUAL_UINT8(90, r.p.backlight().output());
    TEST_ASSERT_FALSE(r.p.backlight().asleep());
}

static void test_unknown_command_ignored() {
    Rig r;
    r.send({0x42, 0x04});
    TEST_ASSERT_TRUE(r.p.mode() == Mode::Key);
    expectRead(r, {0x00});
}

static void test_version_response() {
    Rig r;
    r.send({0x08});
    expectRead(r, {0xC3, 0x01});
    expectRead(r, {0x00});
}

static void test_version_keeps_pending_char() {
    Rig r;
    r.tap(0, 0);
    r.send({0x08});
    expectRead(r, {0xC3, 0x01});
    expectRead(r, {'q'});
}

static void test_event_press_release() {
    Rig r;
    r.send({0x07});
    TEST_ASSERT_TRUE(r.p.mode() == Mode::Event);
    r.down(0, 3);
    expectRead(r, {0x04});
    r.up(0, 3);
    expectRead(r, {0x84});
    expectRead(r, {0x00});
}

static void test_event_simultaneous() {
    Rig r;
    r.send({0x07});
    r.state[0] |= 1u;         // q (0,0)
    r.state[4] |= 1u << 6;    // k (4,6)
    r.p.onScan(r.state);
    expectRead(r, {0x01});
    expectRead(r, {0x23});
}

static void test_event_release_before_press_in_same_scan() {
    Rig r;
    r.send({0x07});
    r.down(4, 6);
    expectRead(r, {0x23});
    r.state[4] = 0;
    r.state[0] = 1u;
    r.p.onScan(r.state);
    expectRead(r, {0xA3});
    expectRead(r, {0x01});
}

static void test_event_mode_reports_held_keys_on_entry() {
    Rig r;
    r.down(1, 6);  // shift held in key mode
    r.send({0x07});
    expectRead(r, {0x0E});
    expectRead(r, {0x00});
}

static void test_event_mode_no_alt_shortcuts() {
    Rig r;
    r.send({0x07});
    r.down(0, 4);
    r.down(3, 4);
    TEST_ASSERT_EQUAL_UINT8(0, r.p.backlight().output());
    expectRead(r, {0x05});
    expectRead(r, {0x1A});
}

static void test_event_overflow_single_marker_then_recovers() {
    Rig r;
    r.send({0x07});
    for (int i = 0; i < 40; ++i) r.tap(0, 0);
    for (int i = 0; i < 31; ++i) {
        const std::vector<uint8_t> got = r.read();
        TEST_ASSERT_EQUAL(1, got.size());
        TEST_ASSERT_EQUAL_UINT8(i % 2 == 0 ? 0x01 : 0x81, got[0]);
    }
    expectRead(r, {kOverflowMarker});
    expectRead(r, {0x00});
    r.down(0, 1);
    expectRead(r, {0x02});
}

static void test_overflow_marker_again_after_drain() {
    Rig r;
    r.send({0x07});
    for (int i = 0; i < 20; ++i) r.tap(0, 0);
    for (int i = 0; i < 33; ++i) r.read();
    for (int i = 0; i < 20; ++i) r.tap(0, 0);
    int markers = 0;
    for (int i = 0; i < 33; ++i) markers += r.read()[0] == kOverflowMarker;
    TEST_ASSERT_EQUAL(1, markers);
}

static void test_sleep_keeps_reporting_keys() {
    Rig r;
    r.send({0x01, 100, 0x05});
    r.tap(0, 0);
    expectRead(r, {'q'});
    TEST_ASSERT_EQUAL_UINT8(0, r.p.backlight().output());
}

static void test_mode_switch_clears_queue() {
    Rig r;
    r.send({0x07});
    r.tap(0, 0);
    r.send({0x07});
    expectRead(r, {0x00});
}

static void test_mode_switch_clears_pending_version() {
    Rig r;
    r.send({0x08});
    r.send({0x04});
    expectRead(r, {0x00});
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_boot_read_is_zero);
    RUN_TEST(test_meshtastic_probe);
    RUN_TEST(test_reset_via_0x04_hides_stale_char);
    RUN_TEST(test_chars_queued_not_lost);
    RUN_TEST(test_raw_mode_five_bytes);
    RUN_TEST(test_raw_mode_no_chars_after_return);
    RUN_TEST(test_alt_b_in_raw_mode_toggles);
    RUN_TEST(test_brightness_cmd_no_fallthrough);
    RUN_TEST(test_brightness_without_argument_ignored);
    RUN_TEST(test_alt_b_duty_cmd);
    RUN_TEST(test_multiple_commands_in_one_write);
    RUN_TEST(test_unknown_command_ignored);
    RUN_TEST(test_version_response);
    RUN_TEST(test_version_keeps_pending_char);
    RUN_TEST(test_event_press_release);
    RUN_TEST(test_event_simultaneous);
    RUN_TEST(test_event_release_before_press_in_same_scan);
    RUN_TEST(test_event_mode_reports_held_keys_on_entry);
    RUN_TEST(test_event_mode_no_alt_shortcuts);
    RUN_TEST(test_event_overflow_single_marker_then_recovers);
    RUN_TEST(test_overflow_marker_again_after_drain);
    RUN_TEST(test_sleep_keeps_reporting_keys);
    RUN_TEST(test_mode_switch_clears_queue);
    RUN_TEST(test_mode_switch_clears_pending_version);
    return UNITY_END();
}
