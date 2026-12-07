#include <string.h>
#include <unity.h>
#include "Debouncer.h"

using namespace kb;

void setUp() {}
void tearDown() {}

static void setKey(uint8_t* m, int col, int row, bool down) {
    if (down) m[col] |= (1u << row); else m[col] &= ~(1u << row);
}

static void test_initially_all_released() {
    Debouncer d;
    for (int c = 0; c < kCols; ++c) TEST_ASSERT_EQUAL_UINT8(0, d.stable()[c]);
}

static void test_press_accepted_after_stable_time() {
    Debouncer d;
    uint8_t raw[kCols] = {};
    setKey(raw, 2, 5, true);
    for (uint32_t t = 0; t <= 4; ++t) TEST_ASSERT_FALSE(d.update(raw, t));
    TEST_ASSERT_EQUAL_UINT8(0, d.stable()[2]);
    TEST_ASSERT_TRUE(d.update(raw, 5));
    TEST_ASSERT_EQUAL_UINT8(1u << 5, d.stable()[2]);
}

static void test_short_glitch_ignored() {
    Debouncer d;
    uint8_t raw[kCols] = {};
    for (uint32_t t = 0; t <= 20; ++t) {
        setKey(raw, 2, 5, t <= 2);
        TEST_ASSERT_FALSE(d.update(raw, t));
    }
    TEST_ASSERT_EQUAL_UINT8(0, d.stable()[2]);
}

static void test_bouncing_press_single_edge() {
    Debouncer d;
    uint8_t raw[kCols] = {};
    const bool seq[] = {1, 0, 1, 0, 1};
    int changes = 0;
    for (uint32_t t = 0; t <= 20; ++t) {
        setKey(raw, 1, 1, t < 5 ? seq[t] : true);
        if (d.update(raw, t)) ++changes;
    }
    TEST_ASSERT_EQUAL(1, changes);
    TEST_ASSERT_EQUAL_UINT8(1u << 1, d.stable()[1]);
}

static void test_release_debounced() {
    Debouncer d;
    uint8_t raw[kCols] = {};
    setKey(raw, 4, 6, true);
    for (uint32_t t = 0; t <= 10; ++t) d.update(raw, t);
    TEST_ASSERT_EQUAL_UINT8(1u << 6, d.stable()[4]);
    setKey(raw, 4, 6, false);
    for (uint32_t t = 11; t <= 15; ++t) TEST_ASSERT_FALSE(d.update(raw, t));
    TEST_ASSERT_EQUAL_UINT8(1u << 6, d.stable()[4]);
    TEST_ASSERT_TRUE(d.update(raw, 16));
    TEST_ASSERT_EQUAL_UINT8(0, d.stable()[4]);
}

static void test_independent_keys() {
    Debouncer d;
    uint8_t raw[kCols] = {};
    setKey(raw, 0, 0, true);
    d.update(raw, 0);
    d.update(raw, 1);
    d.update(raw, 2);
    setKey(raw, 3, 2, true);
    d.update(raw, 3);
    TEST_ASSERT_TRUE(d.update(raw, 5));  // key (0,0) stable
    TEST_ASSERT_EQUAL_UINT8(1, d.stable()[0]);
    TEST_ASSERT_EQUAL_UINT8(0, d.stable()[3]);
    TEST_ASSERT_TRUE(d.update(raw, 8));  // key (3,2) stable
    TEST_ASSERT_EQUAL_UINT8(1u << 2, d.stable()[3]);
}

static void test_millis_wraparound() {
    Debouncer d;
    uint8_t raw[kCols] = {};
    setKey(raw, 0, 3, true);
    const uint32_t start = 0xFFFFFFFEu;
    for (uint32_t i = 0; i < 5; ++i) TEST_ASSERT_FALSE(d.update(raw, start + i));
    TEST_ASSERT_TRUE(d.update(raw, start + 5));
    TEST_ASSERT_EQUAL_UINT8(1u << 3, d.stable()[0]);
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_initially_all_released);
    RUN_TEST(test_press_accepted_after_stable_time);
    RUN_TEST(test_short_glitch_ignored);
    RUN_TEST(test_bouncing_press_single_edge);
    RUN_TEST(test_release_debounced);
    RUN_TEST(test_independent_keys);
    RUN_TEST(test_millis_wraparound);
    return UNITY_END();
}
