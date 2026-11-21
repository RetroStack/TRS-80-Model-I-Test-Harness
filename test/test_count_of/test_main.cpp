// countOf() (M1TestHarness/CountOf.h): the number of elements of an array,
// as a compile-time constant.
//
// Menus pass it as the count that goes with their list of items, and check
// it against the enum that names the items. That check only means something
// if countOf() can be used in a static_assert on a local array - which is
// what the first test does, at compile time.
#include <stdint.h>
#include <unity.h>

#include "CountOf.h"

void setUp() {}
void tearDown() {}

void test_count_of_a_local_array_is_a_compile_time_constant() {
  const char* items[] = {"Mirror", "Viewer", "Test Suite"};
  static_assert(countOf(items) == 3, "usable in a static_assert");
  TEST_ASSERT_EQUAL_UINT8(3, countOf(items));
}

void test_count_does_not_depend_on_the_element_type() {
  const uint8_t bytes[7] = {};
  const uint32_t longs[7] = {};
  struct Pair {
    int a, b;
  };
  const Pair pairs[7] = {};
  TEST_ASSERT_EQUAL_UINT8(7, countOf(bytes));
  TEST_ASSERT_EQUAL_UINT8(7, countOf(longs));
  TEST_ASSERT_EQUAL_UINT8(7, countOf(pairs));
}

void test_count_of_a_table_of_fixed_width_strings_is_the_number_of_rows() {
  const char names[4][8] = {"A", "B", "C", "D"};
  TEST_ASSERT_EQUAL_UINT8(4, countOf(names));
  TEST_ASSERT_EQUAL_UINT8(8, countOf(names[0]));
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_count_of_a_local_array_is_a_compile_time_constant);
  RUN_TEST(test_count_does_not_depend_on_the_element_type);
  RUN_TEST(test_count_of_a_table_of_fixed_width_strings_is_the_number_of_rows);
  return UNITY_END();
}
