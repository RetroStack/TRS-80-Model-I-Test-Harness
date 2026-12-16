// ConsoleFit.h: the lines that take another form on the narrowest panels,
// at the console widths of the panels the harness is built for.
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <unity.h>

#include "ConsoleFit.h"
#include "Panels.h"

void setUp() {}
void tearDown() {}

namespace {

const uint8_t OLED = 21;    // 128 pixels: SSD1306, SH1106
const uint8_t ST7735 = 26;  // 160 pixels
const uint8_t NARROW = 39;  // 240 pixels
const uint8_t WIDE = 79;    // 480 pixels

uint8_t length(const char* text) {
  return (uint8_t)strlen(text);
}

}  // namespace

void test_columns_of_each_panel() {
  TEST_ASSERT_EQUAL_UINT8(OLED, ConsoleFit::columns(128));
  TEST_ASSERT_EQUAL_UINT8(ST7735, ConsoleFit::columns(160));
  TEST_ASSERT_EQUAL_UINT8(NARROW, ConsoleFit::columns(240));
  TEST_ASSERT_EQUAL_UINT8(53, ConsoleFit::columns(320));
  TEST_ASSERT_EQUAL_UINT8(WIDE, ConsoleFit::columns(480));
}

void test_the_longest_verdict_loses_its_frame_only_where_it_would_break() {
  // "=== RESULT: INCONCLUSIVE ===" is 28: broken inside the word at 21 and 26.
  TEST_ASSERT_FALSE(ConsoleFit::verdictFramed(OLED, length("RESULT"), length("INCONCLUSIVE")));
  TEST_ASSERT_FALSE(ConsoleFit::verdictFramed(ST7735, length("RESULT"), length("INCONCLUSIVE")));
  TEST_ASSERT_TRUE(ConsoleFit::verdictFramed(NARROW, length("RESULT"), length("INCONCLUSIVE")));
  // Bare, it fits the narrowest panel.
  TEST_ASSERT_LESS_OR_EQUAL_UINT8(OLED, length("RESULT: INCONCLUSIVE"));
  // "=== RESULT: PASS ===" is 20: framed everywhere.
  TEST_ASSERT_TRUE(ConsoleFit::verdictFramed(OLED, length("RESULT"), length("PASS")));
  // "=== RESULT: ABORTED ===" is 23.
  TEST_ASSERT_FALSE(ConsoleFit::verdictFramed(OLED, length("RESULT"), length("ABORTED")));
  TEST_ASSERT_TRUE(ConsoleFit::verdictFramed(ST7735, length("RESULT"), length("ABORTED")));
}

void test_a_rom_sum_keeps_its_four_digits_on_one_line() {
  // The line the constant is worked out from (ROMDetectionConsole.cpp).
  TEST_ASSERT_EQUAL_UINT8(ConsoleFit::ROM_SUM_LINE, length("ROM A 0000-0FFF: 0xAE5D"));
  TEST_ASSERT_FALSE(ConsoleFit::romSumPrefixed(OLED));
  TEST_ASSERT_LESS_OR_EQUAL_UINT8(OLED, length("ROM A 0000-0FFF: AE5D"));
  TEST_ASSERT_TRUE(ConsoleFit::romSumPrefixed(ST7735));
}

void test_a_chip_name_goes_whole_onto_the_next_line() {
  // "IC References: Z48,Z47" is 22: Z47 would be cut after its Z4.
  const uint8_t lead = length("IC References: Z48");
  TEST_ASSERT_FALSE(ConsoleFit::nameFits(lead, length("Z47"), OLED));
  TEST_ASSERT_TRUE(ConsoleFit::nameFits(lead, length("Z47"), ST7735));
  // "Main board: Z13,Z14" fits 21.
  TEST_ASSERT_TRUE(ConsoleFit::nameFits(length("Main board: Z13"), length("Z14"), OLED));
}

void test_an_ei_row_splits_below_32_columns() {
  // A label padded to 28 and the word: the row the constant is worked out
  // from (EiCheckConsole.cpp).
  TEST_ASSERT_EQUAL_UINT8(ConsoleFit::EI_ROW, length("Clock bit clears on a read  PASS"));
  TEST_ASSERT_FALSE(ConsoleFit::eiRowOnOneLine(OLED));
  TEST_ASSERT_FALSE(ConsoleFit::eiRowOnOneLine(ST7735));
  TEST_ASSERT_TRUE(ConsoleFit::eiRowOnOneLine(NARROW));
}

// The display's name is what tells the images apart: it is always there,
// and the size joins it where the line has room.
void test_about_names_the_display_and_its_size_where_they_fit() {
  TEST_ASSERT_TRUE(ConsoleFit::displaySizeFits(WIDE, length("ST7796S 480x320"), length("480x320")));
  TEST_ASSERT_TRUE(
      ConsoleFit::displaySizeFits(NARROW, length("ST7789 320x240"), length("320x240")));
  TEST_ASSERT_FALSE(
      ConsoleFit::displaySizeFits(ST7735, length("ST7735 160x128"), length("160x128")));
  TEST_ASSERT_FALSE(
      ConsoleFit::displaySizeFits(OLED, length("SSD1306 128x64 SPI"), length("128x64")));
  // The name alone fits the ST7735's line. On the OLEDs' 21 columns the
  // library's names (2.x, "SSD1306 128x64 SPI") take a second line.
  TEST_ASSERT_TRUE(length("Display: ST7735 160x128") <= ST7735);
}

// ROM Dump's line for an area while it is sent: "ROM A 0000-0FFF..." and
// its sum or " stopped" where the panel has the columns, "ROM A..." and the
// sum where it has not - whole on every panel. The long one broke "0x" from
// "AE5D" on the 128x64 panels, where auto-clear then took the sums of A to C
// off the page.
void test_rom_dumps_line_for_an_area_fits_every_panel() {
  TEST_ASSERT_EQUAL_UINT8(ConsoleFit::ROM_DUMP_LINE, length("ROM A 0000-0FFF... stopped"));
  for (uint8_t i = 0; i < Panels::COUNT; i++) {
    const Panels::Panel& panel = Panels::ALL[i];
    const uint8_t columns = ConsoleFit::columns(panel.width);
    const bool whole = ConsoleFit::romDumpLineFits(columns);
    const char* lead = whole ? "ROM A 0000-0FFF..." : "ROM A...";
    char line[40];
    snprintf(line, sizeof(line), "%s %sAE5D", lead,
             ConsoleFit::romSumPrefixed(columns) ? "0x" : "");
    TEST_ASSERT_LESS_OR_EQUAL_UINT8_MESSAGE(columns, length(line), panel.name);
    snprintf(line, sizeof(line), "%s stopped", lead);
    TEST_ASSERT_LESS_OR_EQUAL_UINT8_MESSAGE(columns, length(line), panel.name);
  }
  // The range goes only where it has to: the 128x64 panels.
  TEST_ASSERT_FALSE(ConsoleFit::romDumpLineFits(OLED));
  TEST_ASSERT_TRUE(ConsoleFit::romDumpLineFits(ST7735));
}

// "ROM Type:" and its value on one line where they fit; else the value on a
// line of its own, indented where that still fits. A ROM set's name is up to
// 21 characters (the library's ROMSignatures.h), the line of a 128x64 panel.
void test_rom_type_and_its_value_fit_every_panel() {
  TEST_ASSERT_EQUAL_UINT8(ConsoleFit::ROM_TYPE_LABEL, length("ROM Type: "));
  const char* const values[] = {"LII v1.3", "not recognised", "no ROM answers",
                                "System-80-ROM-5 Black"};
  for (uint8_t i = 0; i < Panels::COUNT; i++) {
    const Panels::Panel& panel = Panels::ALL[i];
    const uint8_t columns = ConsoleFit::columns(panel.width);
    for (const char* value : values) {
      const uint8_t valueLength = length(value);
      if (ConsoleFit::fitsOnLine(columns, ConsoleFit::ROM_TYPE_LABEL + valueLength)) {
        TEST_ASSERT_LESS_OR_EQUAL_UINT8_MESSAGE(columns, ConsoleFit::ROM_TYPE_LABEL + valueLength,
                                                panel.name);
      } else {
        const uint8_t indent = ConsoleFit::valueIndent(columns, valueLength);
        TEST_ASSERT_LESS_OR_EQUAL_UINT8_MESSAGE(columns, indent + valueLength, panel.name);
      }
    }
  }
  // On 21 columns: "ROM Type: LII v1.3" whole, "not recognised" under it,
  // indented, and a name of 21 at the start of its line.
  TEST_ASSERT_TRUE(ConsoleFit::fitsOnLine(OLED, ConsoleFit::ROM_TYPE_LABEL + length("LII v1.3")));
  TEST_ASSERT_FALSE(
      ConsoleFit::fitsOnLine(OLED, ConsoleFit::ROM_TYPE_LABEL + length("not recognised")));
  TEST_ASSERT_EQUAL_UINT8(2, ConsoleFit::valueIndent(OLED, length("not recognised")));
  TEST_ASSERT_EQUAL_UINT8(0, ConsoleFit::valueIndent(OLED, length("System-80-ROM-5 Black")));
  // A line exactly as wide as the panel is not wrapped.
  TEST_ASSERT_TRUE(ConsoleFit::fitsOnLine(OLED, OLED));
}

// Under the cassette tests' "Did not pass:", a step and its word on one line
// where they fit, else the word under the name: whole on every panel, and
// "NO ANSWER" never broken between its words, as a wrapped line broke it on
// 21 columns ("  Motor relay: NO" and "  ANSWER").
void test_a_cassette_step_and_its_word_fit_every_panel() {
  TEST_ASSERT_EQUAL_UINT8(ConsoleFit::CASSETTE_STEP_NAME, length("Input pulse rates"));
  TEST_ASSERT_EQUAL_UINT8(ConsoleFit::CASSETTE_STEP_WORD, length("NO ANSWER"));
  TEST_ASSERT_EQUAL_UINT16(
      length("  Input pulse rates: NO ANSWER"),
      ConsoleFit::notPassedLine(ConsoleFit::CASSETTE_STEP_NAME, ConsoleFit::CASSETTE_STEP_WORD));
  for (uint8_t i = 0; i < Panels::COUNT; i++) {
    const Panels::Panel& panel = Panels::ALL[i];
    const uint8_t columns = ConsoleFit::columns(panel.width);
    const uint16_t line =
        ConsoleFit::notPassedLine(ConsoleFit::CASSETTE_STEP_NAME, ConsoleFit::CASSETTE_STEP_WORD);
    if (ConsoleFit::fitsOnLine(columns, line)) {
      TEST_ASSERT_LESS_OR_EQUAL_UINT16_MESSAGE(columns, line, panel.name);
    } else {
      TEST_ASSERT_LESS_OR_EQUAL_UINT8_MESSAGE(columns, length("  Input pulse rates:"), panel.name);
      TEST_ASSERT_LESS_OR_EQUAL_UINT8_MESSAGE(columns, length("    NO ANSWER"), panel.name);
    }
  }
  // "  Motor relay: NO ANSWER" is 24: two lines on 21 columns, one on 26.
  TEST_ASSERT_FALSE(ConsoleFit::fitsOnLine(OLED, ConsoleFit::notPassedLine(11, 9)));
  TEST_ASSERT_TRUE(ConsoleFit::fitsOnLine(ST7735, ConsoleFit::notPassedLine(11, 9)));
  TEST_ASSERT_TRUE(ConsoleFit::fitsOnLine(OLED, ConsoleFit::notPassedLine(13, 4)));  // FAIL
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_columns_of_each_panel);
  RUN_TEST(test_the_longest_verdict_loses_its_frame_only_where_it_would_break);
  RUN_TEST(test_a_rom_sum_keeps_its_four_digits_on_one_line);
  RUN_TEST(test_a_chip_name_goes_whole_onto_the_next_line);
  RUN_TEST(test_an_ei_row_splits_below_32_columns);
  RUN_TEST(test_about_names_the_display_and_its_size_where_they_fit);
  RUN_TEST(test_rom_dumps_line_for_an_area_fits_every_panel);
  RUN_TEST(test_rom_type_and_its_value_fit_every_panel);
  RUN_TEST(test_a_cassette_step_and_its_word_fit_every_panel);
  return UNITY_END();
}
