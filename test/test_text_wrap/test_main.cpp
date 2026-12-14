// Breaking a text into display lines between words
// (M1TestHarness/TextWrap.h).
//
// The console wraps at the character: a sentence that was split by hand for
// a wide panel breaks in the middle of a word on a narrow one. A text that
// is given whole is broken here, at the spaces, for the width there is.
#include <stdint.h>
#include <string.h>
#include <unity.h>

#include "Paging.h"
#include "Panels.h"
#include "TextWrap.h"

void setUp() {}
void tearDown() {}

namespace {

// The lines a text becomes at a width, joined with '|'.
const char* wrapped(const char* text, uint8_t columns) {
  static char out[256];
  out[0] = '\0';
  uint16_t at = 0;
  uint8_t guard = 0;
  while (text[at] != '\0' && guard++ < 50) {
    const TextWrap::Line line = TextWrap::firstLine(text + at, columns);
    if (out[0] != '\0') {
      strcat(out, "|");
    }
    strncat(out, text + at, line.length);
    TEST_ASSERT_TRUE_MESSAGE(line.next > 0, "a line must make progress");
    at = (uint16_t)(at + line.next);
  }
  return out;
}

}  // namespace

void test_a_text_that_fits_is_one_line() {
  TEST_ASSERT_EQUAL_STRING("Press MENU to go back.", wrapped("Press MENU to go back.", 39));
  // Exactly as wide as the display: the console does not wrap such a line.
  TEST_ASSERT_EQUAL_STRING("Press MENU to go back.", wrapped("Press MENU to go back.", 22));
}

void test_a_line_ends_at_the_last_space_that_fits() {
  TEST_ASSERT_EQUAL_STRING("Press MENU to go|back.", wrapped("Press MENU to go back.", 21));
  TEST_ASSERT_EQUAL_STRING("Tests the Model I|through its edge|connector.",
                           wrapped("Tests the Model I through its edge connector.", 17));
  // The space the line is broken at is not printed, at either end.
  TEST_ASSERT_EQUAL_STRING("ab|cd", wrapped("ab cd", 2));
  TEST_ASSERT_EQUAL_STRING("ab|cd", wrapped("ab cd", 4));
}

void test_the_same_text_fits_every_width() {
  const char* text =
      "Next: Target says what is on the cable, then the bus check asks you to press RESET on "
      "the Model I.";
  const uint8_t widths[] = {21, 26, 39, 53, 79};
  for (uint8_t i = 0; i < sizeof(widths); i++) {
    const char* lines = wrapped(text, widths[i]);
    // No line is wider than the display, and no word is cut: every line
    // starts with a word of the text and ends with one.
    uint8_t length = 0;
    for (const char* p = lines;; p++) {
      if (*p == '|' || *p == '\0') {
        TEST_ASSERT_LESS_OR_EQUAL_UINT8(widths[i], length);
        TEST_ASSERT_GREATER_THAN_UINT8(0, length);
        TEST_ASSERT_TRUE(p[-1] != ' ');
        length = 0;
        if (*p == '\0') {
          break;
        }
        TEST_ASSERT_TRUE(p[1] != ' ');
      } else {
        length++;
      }
    }
  }
  TEST_ASSERT_EQUAL_STRING(
      "Next: Target says what is on the cable,|then the bus check asks you to press|"
      "RESET on the Model I.",
      wrapped(text, 39));
}

// The lines of a text wrapped().
static uint16_t linesOf(const char* wrappedText) {
  uint16_t count = 1;
  for (const char* c = wrappedText; *c != '\0'; c++) {
    count = (uint16_t)(count + (*c == '|' ? 1 : 0));
  }
  return count;
}

// The welcome on a 128x64 panel: the version, the warning and the prompt
// fill the five lines of 21 characters a page that can wait holds there. A
// sixth would wait for a button before the boot's timer is armed, and MENU
// would only turn the page (1.7.0).
void test_the_small_welcome_fits_a_page_that_waits() {
  uint16_t count = 1;  // "Test Harness " and the version
  TEST_ASSERT_EQUAL_STRING("Tests overwrite the|Model I's memory.",
                           wrapped("Tests overwrite the Model I's memory.", 21));
  count = (uint16_t)(count + linesOf(wrapped("Tests overwrite the Model I's memory.", 21)));
  TEST_ASSERT_EQUAL_STRING("Target, bus check in|5 s. MENU: main menu.",
                           wrapped("Target, bus check in 5 s. MENU: main menu.", 21));
  count = (uint16_t)(count + linesOf(wrapped("Target, bus check in 5 s. MENU: main menu.", 21)));
  const Panels::Panel& oled = Panels::ALL[Panels::OLED];
  TEST_ASSERT_EQUAL_UINT16(
      Paging::pageLines(Panels::content(oled).height, Panels::chromeOf(oled).footerHeight, false),
      count);
}

void test_a_word_longer_than_the_line_is_cut_at_the_edge() {
  TEST_ASSERT_EQUAL_STRING("TRS-80-Model-I-Test-H|arness",
                           wrapped("TRS-80-Model-I-Test-Harness", 21));
  TEST_ASSERT_EQUAL_STRING("see|TRS-80-Model-I-Test-H|arness now",
                           wrapped("see TRS-80-Model-I-Test-Harness now", 21));
}

// A text put together at run time, with a number in it, breaks as the same
// text in flash does.
void test_a_text_in_ram_breaks_as_in_flash() {
  const char text[] = "Only 16KB was detected: errors from 8000 up are to be expected.";
  for (uint8_t columns = 21; columns <= 79; columns++) {
    for (uint8_t at = 0; at < sizeof(text) - 1;) {
      const TextWrap::Line flash = TextWrap::firstLine(text + at, columns);
      const TextWrap::Line ram = TextWrap::firstLineInRam(text + at, columns);
      TEST_ASSERT_EQUAL_UINT8(flash.length, ram.length);
      TEST_ASSERT_EQUAL_UINT8(flash.next, ram.next);
      at = (uint8_t)(at + flash.next);
    }
  }
  // Whole words at every width: "Only 16KB was" on 21 columns, "Only 16KB was
  // detected:" from 26 on.
  TEST_ASSERT_EQUAL_UINT8(13, TextWrap::firstLineInRam(text, 21).length);
  TEST_ASSERT_EQUAL_UINT8(23, TextWrap::firstLineInRam(text, 26).length);
}

void test_a_line_break_in_the_text_is_kept() {
  TEST_ASSERT_EQUAL_STRING("one|two three", wrapped("one\ntwo three", 39));
  TEST_ASSERT_EQUAL_STRING("one|two|three", wrapped("one\ntwo three", 5));
}

void test_several_spaces_do_not_make_empty_lines() {
  TEST_ASSERT_EQUAL_STRING("ab|cd", wrapped("ab   cd", 3));
}

// A text a screenful at a time (Help on the small panels): how many lines it
// takes, and where each begins. Past its end, its end.
void test_a_text_is_counted_and_entered_by_its_lines() {
  const char* text = "aaa bbb ccc\nddd";
  TEST_ASSERT_EQUAL_STRING("aaa bbb|ccc|ddd", wrapped(text, 7));
  TEST_ASSERT_EQUAL_UINT8(3, TextWrap::lineCountOf(text, 7, TextWrap::ramChar));
  TEST_ASSERT_EQUAL_UINT16(0, TextWrap::offsetOfLineOf(text, 7, 0, TextWrap::ramChar));
  TEST_ASSERT_EQUAL_UINT16(8, TextWrap::offsetOfLineOf(text, 7, 1, TextWrap::ramChar));
  TEST_ASSERT_EQUAL_UINT16(12, TextWrap::offsetOfLineOf(text, 7, 2, TextWrap::ramChar));
  TEST_ASSERT_EQUAL_UINT16(15, TextWrap::offsetOfLineOf(text, 7, 3, TextWrap::ramChar));
  TEST_ASSERT_EQUAL_UINT16(15, TextWrap::offsetOfLineOf(text, 7, 9, TextWrap::ramChar));
  // On a wider display the same text takes fewer lines.
  TEST_ASSERT_EQUAL_UINT8(2, TextWrap::lineCountOf(text, 21, TextWrap::ramChar));
  TEST_ASSERT_EQUAL_UINT8(0, TextWrap::lineCountOf("", 21, TextWrap::ramChar));
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_a_text_that_fits_is_one_line);
  RUN_TEST(test_a_line_ends_at_the_last_space_that_fits);
  RUN_TEST(test_the_same_text_fits_every_width);
  RUN_TEST(test_the_small_welcome_fits_a_page_that_waits);
  RUN_TEST(test_a_word_longer_than_the_line_is_cut_at_the_edge);
  RUN_TEST(test_a_text_in_ram_breaks_as_in_flash);
  RUN_TEST(test_a_line_break_in_the_text_is_kept);
  RUN_TEST(test_several_spaces_do_not_make_empty_lines);
  RUN_TEST(test_a_text_is_counted_and_entered_by_its_lines);
  return UNITY_END();
}
