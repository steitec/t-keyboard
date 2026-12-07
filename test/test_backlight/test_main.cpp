#include <unity.h>
#include "Backlight.h"

using kb::Backlight;

void setUp() {}
void tearDown() {}

static void test_boot_state() {
    Backlight b;
    TEST_ASSERT_EQUAL_UINT8(0, b.output());
    TEST_ASSERT_FALSE(b.asleep());
}

static void test_set_duty() {
    Backlight b;
    b.setDuty(200); TEST_ASSERT_EQUAL_UINT8(200, b.output());
    b.setDuty(0);   TEST_ASSERT_EQUAL_UINT8(0, b.output());
}

static void test_alt_b_from_boot_uses_default() {
    Backlight b;
    b.toggleAltB(); TEST_ASSERT_EQUAL_UINT8(127, b.output());
    b.toggleAltB(); TEST_ASSERT_EQUAL_UINT8(0, b.output());
}

static void test_alt_b_uses_user_duty() {
    Backlight b;
    b.setDuty(80);
    b.toggleAltB(); TEST_ASSERT_EQUAL_UINT8(0, b.output());
    b.toggleAltB(); TEST_ASSERT_EQUAL_UINT8(80, b.output());
}

static void test_alt_b_duty_threshold() {
    Backlight b;
    b.setAltBDuty(30);
    b.toggleAltB(); TEST_ASSERT_EQUAL_UINT8(127, b.output());
    Backlight c;
    c.setAltBDuty(31);
    c.toggleAltB(); TEST_ASSERT_EQUAL_UINT8(31, c.output());
}

static void test_sleep_wake_restores() {
    Backlight b;
    b.setDuty(150);
    b.sleep();
    TEST_ASSERT_EQUAL_UINT8(0, b.output());
    TEST_ASSERT_TRUE(b.asleep());
    b.wake();
    TEST_ASSERT_EQUAL_UINT8(150, b.output());
    TEST_ASSERT_FALSE(b.asleep());
}

static void test_double_sleep_keeps_restore() {
    Backlight b;
    b.setDuty(150);
    b.sleep(); b.sleep();
    b.wake();
    TEST_ASSERT_EQUAL_UINT8(150, b.output());
}

static void test_wake_without_sleep_noop() {
    Backlight b;
    b.setDuty(90);
    b.wake();
    TEST_ASSERT_EQUAL_UINT8(90, b.output());
}

static void test_set_duty_while_asleep() {
    Backlight b;
    b.setDuty(150);
    b.sleep();
    b.setDuty(60);
    TEST_ASSERT_EQUAL_UINT8(0, b.output());
    b.wake();
    TEST_ASSERT_EQUAL_UINT8(60, b.output());
}

// ALT+B is the user's explicit backlight key: it ends sleep (e.g. a sleeping app was
// replaced by one that never sends 0x06).
static void test_alt_b_while_asleep_wakes_and_lights() {
    Backlight b;
    b.setDuty(150);
    b.sleep();
    b.toggleAltB();
    TEST_ASSERT_FALSE(b.asleep());
    TEST_ASSERT_EQUAL_UINT8(150, b.output());
}

static void test_alt_b_while_asleep_light_was_off() {
    Backlight b;
    b.sleep();
    b.toggleAltB();
    TEST_ASSERT_FALSE(b.asleep());
    TEST_ASSERT_EQUAL_UINT8(127, b.output());
}



static void test_sleep_when_off_stays_off() {
    Backlight b;
    b.sleep(); b.wake();
    TEST_ASSERT_EQUAL_UINT8(0, b.output());
}

static void test_alt_b_after_wake() {
    Backlight b;
    b.setDuty(150);
    b.sleep(); b.wake();
    b.toggleAltB();
    TEST_ASSERT_EQUAL_UINT8(0, b.output());
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_boot_state);
    RUN_TEST(test_set_duty);
    RUN_TEST(test_alt_b_from_boot_uses_default);
    RUN_TEST(test_alt_b_uses_user_duty);
    RUN_TEST(test_alt_b_duty_threshold);
    RUN_TEST(test_sleep_wake_restores);
    RUN_TEST(test_double_sleep_keeps_restore);
    RUN_TEST(test_wake_without_sleep_noop);
    RUN_TEST(test_set_duty_while_asleep);
    RUN_TEST(test_alt_b_while_asleep_wakes_and_lights);
    RUN_TEST(test_alt_b_while_asleep_light_was_off);
    RUN_TEST(test_sleep_when_off_stays_off);
    RUN_TEST(test_alt_b_after_wake);
    return UNITY_END();
}
