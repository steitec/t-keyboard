#include <unity.h>
#include "RingQueue.h"

using kb::RingQueue;

void setUp() {}
void tearDown() {}

static void test_fifo_order() {
    RingQueue<4> q;
    TEST_ASSERT_TRUE(q.push(1));
    TEST_ASSERT_TRUE(q.push(2));
    TEST_ASSERT_TRUE(q.push(3));
    uint8_t v = 0;
    TEST_ASSERT_TRUE(q.pop(v)); TEST_ASSERT_EQUAL_UINT8(1, v);
    TEST_ASSERT_TRUE(q.pop(v)); TEST_ASSERT_EQUAL_UINT8(2, v);
    TEST_ASSERT_TRUE(q.pop(v)); TEST_ASSERT_EQUAL_UINT8(3, v);
}

static void test_full_rejects_push() {
    RingQueue<4> q;
    for (int i = 0; i < 4; ++i) TEST_ASSERT_TRUE(q.push(i));
    TEST_ASSERT_FALSE(q.push(9));
    TEST_ASSERT_EQUAL(4, q.size());
    TEST_ASSERT_EQUAL(4, (int)RingQueue<4>::capacity());
}

static void test_pop_empty_returns_false() {
    RingQueue<4> q;
    uint8_t v = 42;
    TEST_ASSERT_FALSE(q.pop(v));
    TEST_ASSERT_TRUE(q.empty());
}

static void test_clear_empties() {
    RingQueue<4> q;
    q.push(1); q.push(2);
    q.clear();
    TEST_ASSERT_TRUE(q.empty());
    TEST_ASSERT_EQUAL(0, q.size());
}

static void test_wraparound() {
    RingQueue<4> q;
    q.push(100);
    for (uint8_t i = 0; i < 10; ++i) {
        TEST_ASSERT_TRUE(q.push(i));
        uint8_t v = 0;
        TEST_ASSERT_TRUE(q.pop(v));
        TEST_ASSERT_EQUAL_UINT8(i == 0 ? 100 : i - 1, v);
    }
    TEST_ASSERT_EQUAL(1, q.size());
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_fifo_order);
    RUN_TEST(test_full_rejects_push);
    RUN_TEST(test_pop_empty_returns_false);
    RUN_TEST(test_clear_empties);
    RUN_TEST(test_wraparound);
    return UNITY_END();
}
