// The pages of a long menu on the small panels (M1TestHarness/MenuPages.h):
// how many rows a page has, how many pages a menu has, and the title that
// says which one is shown.
#include <stdint.h>
#include <unity.h>

#include "MenuPages.h"

void setUp() {}
void tearDown() {}

// A 128x64 panel's content holds five rows of ten pixels; 128x160 holds ten.
void test_a_page_holds_the_rows_that_fit() {
  TEST_ASSERT_EQUAL_UINT8(5, MenuPages::rowsPerPage(54));
  TEST_ASSERT_EQUAL_UINT8(5, MenuPages::rowsPerPage(50));
  TEST_ASSERT_EQUAL_UINT8(4, MenuPages::rowsPerPage(49));
  TEST_ASSERT_EQUAL_UINT8(10, MenuPages::rowsPerPage(108));
  // Never no row at all.
  TEST_ASSERT_EQUAL_UINT8(1, MenuPages::rowsPerPage(0));
}

// The main menu's fifteen rows are three pages of five; Board Rev's ten are
// two; the DRAM menu's four are one.
void test_a_menu_has_the_pages_its_rows_take() {
  TEST_ASSERT_EQUAL_UINT8(3, MenuPages::pageCount(15, 5));
  TEST_ASSERT_EQUAL_UINT8(2, MenuPages::pageCount(10, 5));
  TEST_ASSERT_EQUAL_UINT8(3, MenuPages::pageCount(12, 5));
  TEST_ASSERT_EQUAL_UINT8(1, MenuPages::pageCount(4, 5));
  TEST_ASSERT_EQUAL_UINT8(2, MenuPages::pageCount(15, 10));
}

void test_the_title_says_the_page_of_the_pages() {
  char title[MenuPages::TITLE_SIZE];
  MenuPages::titleOf(title, "Main Menu", 1, 3);
  TEST_ASSERT_EQUAL_STRING("Main Menu 2/3", title);
  MenuPages::titleOf(title, "DRAM Single", 0, 3);
  TEST_ASSERT_EQUAL_STRING("DRAM Single 1/3", title);
  // One page: the name alone.
  MenuPages::titleOf(title, "DRAM", 0, 1);
  TEST_ASSERT_EQUAL_STRING("DRAM", title);
}

// Whatever the name, the title fits a line of 21 characters.
void test_a_long_name_is_cut_so_that_the_title_fits() {
  char title[MenuPages::TITLE_SIZE];
  MenuPages::titleOf(title, "A name much longer than a line", 1, 3);
  TEST_ASSERT_TRUE(strlen(title) <= 21);
  TEST_ASSERT_EQUAL_STRING("A name much longe 2/3", title);
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_a_page_holds_the_rows_that_fit);
  RUN_TEST(test_a_menu_has_the_pages_its_rows_take);
  RUN_TEST(test_the_title_says_the_page_of_the_pages);
  RUN_TEST(test_a_long_name_is_cut_so_that_the_title_fits);
  return UNITY_END();
}
