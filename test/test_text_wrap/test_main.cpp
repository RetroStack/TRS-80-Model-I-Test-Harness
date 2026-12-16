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
    const TextWrap::Line line = TextWrap::firstLineOf(text + at, columns, TextWrap::ramChar);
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

namespace {

// The lines of a text wrapped().
uint16_t linesOf(const char* wrappedText) {
  uint16_t count = 1;
  for (const char* c = wrappedText; *c != '\0'; c++) {
    count = (uint16_t)(count + (*c == '|' ? 1 : 0));
  }
  return count;
}

}  // namespace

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

// A word longer than the line - a link, About's repository - ends the line
// after its last "/" or "-" that fits, where it can be read on: never
// "github.com/RetroStac" over "k/" (1.7.0). One without either is cut at
// the edge, as the console would cut it.
void test_a_word_longer_than_the_line_breaks_after_a_slash_or_a_hyphen() {
  TEST_ASSERT_EQUAL_STRING("TRS-80-Model-I-Test-|Harness",
                           wrapped("TRS-80-Model-I-Test-Harness", 21));
  TEST_ASSERT_EQUAL_STRING("see|TRS-80-Model-I-Test-|Harness now",
                           wrapped("see TRS-80-Model-I-Test-Harness now", 21));
  TEST_ASSERT_EQUAL_STRING("github.com/|RetroStack/", wrapped("github.com/RetroStack/", 20));
  TEST_ASSERT_EQUAL_STRING("github.com/RetroStack/", wrapped("github.com/RetroStack/", 22));
  TEST_ASSERT_EQUAL_STRING("ABCDEFGHIJ|KLMNOP", wrapped("ABCDEFGHIJKLMNOP", 10));
  // A space before the word still ends the line first.
  TEST_ASSERT_EQUAL_STRING("Repository:|github.com/|RetroStack/",
                           wrapped("Repository: github.com/RetroStack/", 20));
}

// A text put together at run time, with a number in it, breaks between its
// words: "Only 16KB was" on 21 columns, "Only 16KB was detected:" from 26 on.
void test_a_text_in_ram_breaks_between_its_words() {
  const char text[] = "Only 16KB was detected: errors from 8000 up are to be expected.";
  TEST_ASSERT_EQUAL_UINT8(13, TextWrap::firstLineOf(text, 21, TextWrap::ramChar).length);
  TEST_ASSERT_EQUAL_UINT8(23, TextWrap::firstLineOf(text, 26, TextWrap::ramChar).length);
}

void test_a_line_break_in_the_text_is_kept() {
  TEST_ASSERT_EQUAL_STRING("one|two three", wrapped("one\ntwo three", 39));
  TEST_ASSERT_EQUAL_STRING("one|two|three", wrapped("one\ntwo three", 5));
  TEST_ASSERT_EQUAL_STRING("aaa bbb|ccc|ddd", wrapped("aaa bbb ccc\nddd", 7));
}

void test_several_spaces_do_not_make_empty_lines() {
  TEST_ASSERT_EQUAL_STRING("ab|cd", wrapped("ab   cd", 3));
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_a_text_that_fits_is_one_line);
  RUN_TEST(test_a_line_ends_at_the_last_space_that_fits);
  RUN_TEST(test_the_same_text_fits_every_width);
  RUN_TEST(test_the_small_welcome_fits_a_page_that_waits);
  RUN_TEST(test_a_word_longer_than_the_line_breaks_after_a_slash_or_a_hyphen);
  RUN_TEST(test_a_text_in_ram_breaks_between_its_words);
  RUN_TEST(test_a_line_break_in_the_text_is_kept);
  RUN_TEST(test_several_spaces_do_not_make_empty_lines);
  return UNITY_END();
}
