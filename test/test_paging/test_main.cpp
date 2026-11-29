// Paging.h against a stand-in for the library's console that waits as the
// library does (ConsoleScreen.cpp of the TRS-80 Model I library, at the
// commit platformio.ini pins): the newline that fills a page notes the
// wait, the next character waits, and in PAGING_AUTO_CLEAR that wait never
// ends; cls() leaves the note as it is; continuePaging() clears both.
#include <stdint.h>
#include <unity.h>

#include "Paging.h"

namespace {

enum Mode { AUTO_CLEAR, WAIT_BUTTON };

struct Console {
  uint8_t rows;
  uint8_t row = 0;
  bool waiting = false;
  Mode mode = WAIT_BUTTON;
  uint8_t clears = 0;
  uint8_t buttonWaits = 0;
  bool hung = false;  // stands for the library's endless wait

  explicit Console(uint8_t pageRows) : rows(pageRows) {}

  bool isWaitingForPaging() const {
    return waiting;
  }
  void setPagingMode(Mode m) {
    mode = m;
  }
  void cls() {
    clears++;
    row = 0;
  }
  void continuePaging() {
    if (waiting) {
      cls();
      waiting = false;
    }
  }
  // One line: the wait a full page noted runs first.
  void println() {
    if (hung) {
      return;
    }
    if (waiting) {
      if (mode == AUTO_CLEAR) {
        hung = true;  // no button, no timeout ends it
        return;
      }
      buttonWaits++;  // the operator presses one
      cls();
      waiting = false;
    }
    row++;
    if (row == rows) {
      if (mode == AUTO_CLEAR) {
        cls();
      } else {
        waiting = true;
      }
    }
  }
};

void fill(Console& console, uint8_t lines) {
  for (uint8_t i = 0; i < lines; i++) {
    console.println();
  }
}

}  // namespace

// The stand-in hangs where the library hangs: a page filled exactly, then
// auto-clear set the bare way. Six lines are Bus Check's intro on a
// 128x64 panel (21 columns, six rows).
void test_the_stand_in_hangs_as_the_library_does() {
  Console console(6);
  fill(console, 6);
  console.setPagingMode(AUTO_CLEAR);
  console.println();
  TEST_ASSERT_TRUE(console.hung);
}

void test_auto_clear_after_a_page_filled_exactly_goes_on() {
  Console console(6);
  fill(console, 6);
  Paging::autoClear(console, AUTO_CLEAR);
  fill(console, 20);
  TEST_ASSERT_FALSE(console.hung);
  TEST_ASSERT_EQUAL_UINT8(0, console.buttonWaits);
  TEST_ASSERT_TRUE(AUTO_CLEAR == console.mode);
}

void test_auto_clear_on_a_page_not_full_leaves_it_on_screen() {
  Console console(12);  // 53 columns, 12 rows: a 320x170 panel
  fill(console, 5);
  Paging::autoClear(console, AUTO_CLEAR);
  TEST_ASSERT_EQUAL_UINT8(0, console.clears);
  TEST_ASSERT_EQUAL_UINT8(5, console.row);
  TEST_ASSERT_TRUE(AUTO_CLEAR == console.mode);
}

void test_a_new_page_after_a_page_filled_exactly_waits_for_nothing() {
  Console console(6);
  fill(console, 6);
  Paging::newPage(console);
  console.println();
  TEST_ASSERT_EQUAL_UINT8(0, console.buttonWaits);
  TEST_ASSERT_EQUAL_UINT8(1, console.row);
}

void test_a_new_page_is_cleared_once() {
  Console console(6);
  fill(console, 3);
  Paging::newPage(console);
  TEST_ASSERT_EQUAL_UINT8(1, console.clears);
  TEST_ASSERT_EQUAL_UINT8(0, console.row);
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_the_stand_in_hangs_as_the_library_does);
  RUN_TEST(test_auto_clear_after_a_page_filled_exactly_goes_on);
  RUN_TEST(test_auto_clear_on_a_page_not_full_leaves_it_on_screen);
  RUN_TEST(test_a_new_page_after_a_page_filled_exactly_waits_for_nothing);
  RUN_TEST(test_a_new_page_is_cleared_once);
  return UNITY_END();
}
