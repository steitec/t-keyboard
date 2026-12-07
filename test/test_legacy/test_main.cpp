#include <string.h>
#include <unity.h>
#include "Legacy.h"

using namespace kb;

void setUp() {}
void tearDown() {}

// Key positions (col, row) of the original layout
#define K_SYM 0, 2
#define K_ALT 0, 4
#define K_SPACE 0, 5
#define K_MIC 0, 6
#define K_LSHIFT 1, 6
#define K_RSHIFT 2, 3
#define K_ENTER 3, 3
#define K_BACKSP 4, 3

static void set(uint8_t* m, int col, int row) { m[col] |= (1u << row); }

struct Scan {
    uint8_t prev[kCols] = {};
    uint8_t now[kCols] = {};
    void hold(int col, int row) { set(prev, col, row); set(now, col, row); }
    void press(int col, int row) { set(now, col, row); }
    LegacyResult run() const { return translateLegacy(prev, now); }
};

static void expectChars(const LegacyResult& r, const uint8_t* expected, int n) {
    TEST_ASSERT_EQUAL(n, r.count);
    if (n) TEST_ASSERT_EQUAL_UINT8_ARRAY(expected, r.chars, n);
}

static void expectOne(const Scan& s, uint8_t c) {
    const LegacyResult r = s.run();
    expectChars(r, &c, 1);
    TEST_ASSERT_FALSE(r.toggleBacklight);
}

static void test_plain_letters() {
    { Scan s; s.press(0, 0); expectOne(s, 'q'); }
    { Scan s; s.press(4, 6); expectOne(s, 'k'); }
    { Scan s; s.press(K_SPACE); expectOne(s, ' '); }
    { Scan s; s.press(4, 4); expectOne(s, '$'); }
}

static void test_shift_uppercase() {
    { Scan s; s.hold(K_LSHIFT); s.press(0, 3); expectOne(s, 'A'); }
    { Scan s; s.hold(K_RSHIFT); s.press(0, 3); expectOne(s, 'A'); }
}

static void test_shift_space_gives_nothing() {
    Scan s; s.hold(K_LSHIFT); s.press(K_SPACE);
    expectChars(s.run(), nullptr, 0);
}

static void test_symbol_layer() {
    { Scan s; s.hold(K_SYM); s.press(0, 1); expectOne(s, '1'); }
    { Scan s; s.hold(K_SYM); s.press(K_MIC); expectOne(s, '0'); }
    { Scan s; s.hold(K_SYM); s.press(1, 3); expectOne(s, '@'); }
}

static void test_shift_on_symbol_quirk() {
    Scan s; s.hold(K_SYM); s.hold(K_LSHIFT); s.press(0, 1);
    expectOne(s, '1' - 32);
}

static void test_symbol_null_entry() {
    { Scan s; s.hold(K_SYM); s.press(0, 3); expectOne(s, '*'); }
    { Scan s; s.hold(K_SYM); s.press(K_SPACE); expectChars(s.run(), nullptr, 0); }
    { Scan s; s.hold(K_SYM); s.hold(K_LSHIFT); s.press(K_SPACE); expectOne(s, 0xE0); }
}

static void test_mic_without_sym_gives_nothing() {
    Scan s; s.press(K_MIC);
    expectChars(s.run(), nullptr, 0);
}

static void test_enter_backspace() {
    { Scan s; s.press(K_ENTER); expectOne(s, 0x0D); }
    { Scan s; s.press(K_BACKSP); expectOne(s, 0x08); }
    { Scan s; s.hold(K_LSHIFT); s.press(K_ENTER); expectOne(s, 0x0D); }
}

static void test_alt_b_toggles_without_char() {
    Scan s; s.hold(K_ALT); s.press(3, 4);
    const LegacyResult r = s.run();
    TEST_ASSERT_TRUE(r.toggleBacklight);
    TEST_ASSERT_EQUAL(0, r.count);
}

static void test_alt_c_gives_0x0c() {
    Scan s; s.hold(K_ALT); s.press(2, 5);
    expectOne(s, 0x0C);
}

static void test_alt_other_letter_passes() {
    Scan s; s.hold(K_ALT); s.press(1, 4);
    expectOne(s, 'x');
}

static void test_only_edges() {
    Scan s; s.hold(0, 0);
    expectChars(s.run(), nullptr, 0);
}

static void test_order_row_major() {
    Scan s; s.press(1, 3); s.press(0, 0);
    const uint8_t want[] = {'q', 'p'};
    expectChars(s.run(), want, 2);
}

static void test_modifiers_alone_silent() {
    { Scan s; s.press(K_SYM); expectChars(s.run(), nullptr, 0); }
    { Scan s; s.press(K_ALT); expectChars(s.run(), nullptr, 0); }
    { Scan s; s.press(K_LSHIFT); expectChars(s.run(), nullptr, 0); }
    { Scan s; s.press(K_RSHIFT); expectChars(s.run(), nullptr, 0); }
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_plain_letters);
    RUN_TEST(test_shift_uppercase);
    RUN_TEST(test_shift_space_gives_nothing);
    RUN_TEST(test_symbol_layer);
    RUN_TEST(test_shift_on_symbol_quirk);
    RUN_TEST(test_symbol_null_entry);
    RUN_TEST(test_mic_without_sym_gives_nothing);
    RUN_TEST(test_enter_backspace);
    RUN_TEST(test_alt_b_toggles_without_char);
    RUN_TEST(test_alt_c_gives_0x0c);
    RUN_TEST(test_alt_other_letter_passes);
    RUN_TEST(test_only_edges);
    RUN_TEST(test_order_row_major);
    RUN_TEST(test_modifiers_alone_silent);
    return UNITY_END();
}
