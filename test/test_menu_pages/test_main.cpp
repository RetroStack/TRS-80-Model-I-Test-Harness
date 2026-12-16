// The pages of a long menu on the small panels (M1TestHarness/MenuPages.h):
// how many rows a page has, how many pages a menu has, the title that says
// which one is shown, and the one counter a header shows on every panel
// (test/support/Panels.h).
#include <stdint.h>
#include <unity.h>

#include "MenuPages.h"
#include "Panels.h"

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

// Whatever the name, the title fits the header line of a small panel, its
// page with it: a name too long is cut, never the page.
void test_a_long_name_is_cut_so_that_the_title_fits() {
  char title[MenuPages::TITLE_SIZE];
  MenuPages::titleOf(title, "A name much longer than a line", 1, 3);
  TEST_ASSERT_EQUAL_STRING("A name much long 2/3", title);
}

// One counter in a menu's header, on every panel: where the menu runs over a
// page, the title says the page on the small panels and the library's "n/N"
// the row on the others - never both, as "Main Menu 2/3" and "7/15" side by
// side on a 128x64 panel up to 1.8.0 - and none where a page holds it all.
void test_a_header_shows_one_counter_on_every_panel() {
  for (uint8_t p = 0; p < Panels::COUNT; p++) {
    const Panels::Panel& panel = Panels::ALL[p];
    const bool small = Panels::isSmall(panel);
    const uint16_t perPage = Panels::menuRowsPerPage(panel);
    if (small) {
      // The harness's count of a page is the library's.
      TEST_ASSERT_EQUAL_UINT8_MESSAGE(
          perPage, MenuPages::rowsPerPage(Panels::content(panel).height), panel.name);
    }
    for (uint8_t rows = 1; rows <= 20; rows++) {
      const bool page =
          MenuPages::titleSaysPage(small) && MenuPages::pageCount(rows, (uint8_t)perPage) > 1;
      const bool row = MenuPages::showsRowPosition(small) && rows > perPage;  // the library's
      TEST_ASSERT_FALSE_MESSAGE(page && row, panel.name);
      TEST_ASSERT_EQUAL_MESSAGE(rows > perPage, page || row, panel.name);
    }
  }
}

// A title and its page are whole on the header line of every small panel -
// 20 characters on 128x64, 26 on 160x128 - from the longest name a screen
// may have, 13 characters (docs/conventions.md, 2.3), to one longer than
// any: up to 1.8.0 that took 21 characters, which the library cut to "...",
// the page with it.
void test_the_title_and_its_page_fit_the_header_of_every_small_panel() {
  char title[MenuPages::TITLE_SIZE];
  for (uint8_t p = 0; p < Panels::COUNT; p++) {
    const Panels::Panel& panel = Panels::ALL[p];
    if (!Panels::isSmall(panel)) {
      continue;
    }
    MenuPages::titleOf(title, "Exp Interface", 2, 3);
    TEST_ASSERT_EQUAL_STRING_MESSAGE("Exp Interface 3/3", title, panel.name);
    MenuPages::titleOf(title, "A name much longer than a line", 1, 3);
    TEST_ASSERT_TRUE_MESSAGE(strlen(title) <= Panels::headerChars(panel), panel.name);
    TEST_ASSERT_EQUAL_STRING_MESSAGE(" 2/3", title + strlen(title) - 4, panel.name);
  }
  TEST_ASSERT_EQUAL_UINT16(20, Panels::headerChars(Panels::ALL[Panels::OLED]));
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_a_page_holds_the_rows_that_fit);
  RUN_TEST(test_a_menu_has_the_pages_its_rows_take);
  RUN_TEST(test_the_title_says_the_page_of_the_pages);
  RUN_TEST(test_a_long_name_is_cut_so_that_the_title_fits);
  RUN_TEST(test_a_header_shows_one_counter_on_every_panel);
  RUN_TEST(test_the_title_and_its_page_fit_the_header_of_every_small_panel);
  return UNITY_END();
}
