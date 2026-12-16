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

// A label of `label` characters and its value of `value` on one line where
// printLabelled() keeps them together, else each on a line of its own:
// within the line either way, and on one line wherever they fit it.
void assertLabelledFits(uint8_t columns, uint8_t label, uint8_t value, const char* panel) {
  const uint8_t indent = ConsoleFit::valueBreak(columns, label, value);
  if (indent == ConsoleFit::SAME_LINE) {
    TEST_ASSERT_LESS_OR_EQUAL_UINT8_MESSAGE(columns, label + value, panel);
  } else {
    TEST_ASSERT_TRUE_MESSAGE(label + value > columns, panel);  // broken only where it must be
    TEST_ASSERT_LESS_OR_EQUAL_UINT8_MESSAGE(columns, label, panel);
    TEST_ASSERT_LESS_OR_EQUAL_UINT8_MESSAGE(columns, indent + value, panel);
  }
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
// line of its own, indented where that still fits (printLabelled()). A ROM
// set's name is up to 21 characters (the library's ROMSignatures.h), the line
// of a 128x64 panel.
void test_rom_type_and_its_value_fit_every_panel() {
  const uint8_t label = length("ROM Type: ");
  const char* const values[] = {"LII v1.3", "not recognised", "no ROM answers",
                                "System-80-ROM-5 Black"};
  for (uint8_t i = 0; i < Panels::COUNT; i++) {
    const Panels::Panel& panel = Panels::ALL[i];
    const uint8_t columns = ConsoleFit::columns(panel.width);
    for (const char* value : values) {
      assertLabelledFits(columns, label, length(value), panel.name);
    }
  }
  // On 21 columns: "ROM Type: LII v1.3" whole, "not recognised" under it,
  // indented, and a name of 21 at the start of its line.
  TEST_ASSERT_EQUAL_UINT8(ConsoleFit::SAME_LINE,
                          ConsoleFit::valueBreak(OLED, label, length("LII v1.3")));
  TEST_ASSERT_EQUAL_UINT8(2, ConsoleFit::valueBreak(OLED, label, length("not recognised")));
  TEST_ASSERT_EQUAL_UINT8(0, ConsoleFit::valueBreak(OLED, label, length("System-80-ROM-5 Black")));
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

// The steps of Bus Check as the boot chain shows them (BusCheckConsole.cpp):
// the label while the step runs, the short one where the label and the
// step's longest result would not fit, and the results that complete it.
struct Step {
  const char* label;
  const char* shortLabel;
  const char* results[3];
};

const Step BUS_STEPS[] = {
    {"Listening for the Model I...", "Model I...", {" running", " no activity", nullptr}},
    {"Checking TEST*...", "TEST*...", {" OK (HIGH)", " FAIL", nullptr}},
    {"Taking the bus (TEST* LOW)...", "Taking bus...", {" OK (pin LOW)", " FAIL", nullptr}},
    {"Testing data bus...", "Data bus...", {" done", nullptr, nullptr}},
    {"Testing address bus...", "Address bus...", {" done", nullptr, nullptr}},
    {"Testing control signals...", "Control bus...", {" done", nullptr, nullptr}},
    {"Testing crosstalk...", "Crosstalk...", {" done", nullptr, nullptr}},
    {"Releasing TEST*...", "Releasing...", {" OK (released)", " ? (floating)", " FAIL"}},
    {"Testing reset button...", "Reset button...", {"", nullptr, nullptr}},
};

// Where a result's detail in brackets begins: its length where it has none.
uint8_t wordOf(const char* result) {
  const char* detail = strstr(result, " (");
  return detail != nullptr ? (uint8_t)(detail - result) : length(result);
}

uint8_t longestOf(const Step& step) {
  uint8_t longest = 0;
  for (const char* result : step.results) {
    if (result != nullptr && length(result) > longest) {
      longest = length(result);
    }
  }
  return longest;
}

// The label printStep() shows on `columns`.
const char* labelOf(const Step& step, uint8_t columns) {
  return ConsoleFit::stepLabelFits(columns, length(step.label), longestOf(step)) ? step.label
                                                                                 : step.shortLabel;
}

// Every step of the boot chain's Bus Check is whole on every panel: its
// label on one line, its result after it, its detail or the result itself
// on the next line only where it does not fit - never broken at the
// character, as "Testing data bus... d|one" and "Releasing TEST*... OK (re|
// leased)" were on 21 columns.
void test_every_bus_check_step_fits_every_panel() {
  for (uint8_t i = 0; i < Panels::COUNT; i++) {
    const Panels::Panel& panel = Panels::ALL[i];
    const uint8_t columns = ConsoleFit::columns(panel.width);
    for (const Step& step : BUS_STEPS) {
      const uint8_t label = length(labelOf(step, columns));
      TEST_ASSERT_LESS_OR_EQUAL_UINT8_MESSAGE(columns, label, step.label);
      for (const char* result : step.results) {
        if (result == nullptr) {
          continue;
        }
        const uint8_t size = length(result);
        const uint8_t at = ConsoleFit::stepResultBreak(columns, label, wordOf(result), size);
        if (at == size) {
          TEST_ASSERT_LESS_OR_EQUAL_UINT8_MESSAGE(columns, label + size, result);
          continue;
        }
        TEST_ASSERT_TRUE_MESSAGE(label + size > columns, result);  // broken only where it must be
        TEST_ASSERT_LESS_OR_EQUAL_UINT8_MESSAGE(columns, label + at, result);
        const uint8_t rest = (uint8_t)(size - at - 1);  // without its space
        TEST_ASSERT_LESS_OR_EQUAL_UINT8_MESSAGE(
            columns, ConsoleFit::valueIndent(columns, rest) + rest, result);
      }
    }
  }
}

// What a step completes its line with, whatever the panel: "done", "FAIL"
// (the abort writes it after the label, not through the break) and every
// word of a result. Only a detail in brackets, and "no activity" after
// "Model I..." on 21 columns, go on the next line.
void test_a_steps_word_stays_on_its_line() {
  for (uint8_t i = 0; i < Panels::COUNT; i++) {
    const uint8_t columns = ConsoleFit::columns(Panels::ALL[i].width);
    for (const Step& step : BUS_STEPS) {
      const uint8_t label = length(labelOf(step, columns));
      for (const char* result : step.results) {
        if (result == nullptr || strcmp(result, " no activity") == 0) {
          continue;
        }
        TEST_ASSERT_TRUE_MESSAGE(ConsoleFit::fitsOnLine(columns, label + wordOf(result)), result);
      }
    }
  }
  // On 21 columns: the short labels, the detail of "Taking bus... OK" under
  // it, and "no activity" under "Model I...".
  const Step& take = BUS_STEPS[2];
  TEST_ASSERT_EQUAL_STRING("Taking bus...", labelOf(take, OLED));
  TEST_ASSERT_EQUAL_UINT8(length(" OK"),
                          ConsoleFit::stepResultBreak(OLED, length("Taking bus..."), length(" OK"),
                                                      length(" OK (pin LOW)")));
  TEST_ASSERT_EQUAL_UINT8(
      0, ConsoleFit::stepResultBreak(OLED, length("Model I..."), length(" no activity"),
                                     length(" no activity")));
  TEST_ASSERT_EQUAL_STRING("Data bus...", labelOf(BUS_STEPS[3], OLED));
  // The ST7735's 26 columns keep the labels whose lines fit.
  TEST_ASSERT_EQUAL_STRING("Testing data bus...", labelOf(BUS_STEPS[3], ST7735));
  TEST_ASSERT_EQUAL_STRING("Address bus...", labelOf(BUS_STEPS[4], ST7735));
}

// The panels of 53 columns and more show every step as before: the long
// label, and the result on its line.
void test_wide_panels_keep_every_step_as_it_was() {
  for (uint8_t i = 0; i < Panels::COUNT; i++) {
    const uint8_t columns = ConsoleFit::columns(Panels::ALL[i].width);
    if (columns < 53) {
      continue;
    }
    for (const Step& step : BUS_STEPS) {
      TEST_ASSERT_EQUAL_STRING_MESSAGE(step.label, labelOf(step, columns), Panels::ALL[i].name);
      for (const char* result : step.results) {
        if (result != nullptr) {
          TEST_ASSERT_EQUAL_UINT8(length(result),
                                  ConsoleFit::stepResultBreak(columns, length(step.label),
                                                              wordOf(result), length(result)));
        }
      }
    }
  }
  // On 39 columns too where a step's line fits: the two that do not are
  // the listening and the takeover (40 and 42 characters).
  TEST_ASSERT_EQUAL_STRING("Testing control signals...", labelOf(BUS_STEPS[5], NARROW));
  TEST_ASSERT_EQUAL_STRING("Model I...", labelOf(BUS_STEPS[0], NARROW));
  TEST_ASSERT_EQUAL_STRING("Taking bus...", labelOf(BUS_STEPS[2], NARROW));
}

// HW Detection's labels and the longest of their values
// (HardwareDetectionConsole.cpp): one line wherever they fit - every panel
// of 39 columns and more - and else the value under its label, whole.
void test_hw_detections_lines_fit_every_panel() {
  struct Labelled {
    const char* label;
    const char* value;
  };
  const Labelled lines[] = {
      {"Board Rev: ", "TEC 10 (manual)"},      {"Lowercase Mod: ", "INCONCLUSIVE"},
      {"  8000 answers, ", "wrong bits 0x08"}, {"Quick probes: ", "28 of 28 failed"},
      {"3000-37DF: ", "16 of 16 change"},      {"Edges: ", "as on a stock board"},
      {"ROM: ", "System-80-ROM-5 Black"},      {"DRAM Configured: ", "48KB (assumed)"},
  };
  for (uint8_t i = 0; i < Panels::COUNT; i++) {
    const Panels::Panel& panel = Panels::ALL[i];
    const uint8_t columns = ConsoleFit::columns(panel.width);
    for (const Labelled& line : lines) {
      assertLabelledFits(columns, length(line.label), length(line.value), line.label);
      if (columns >= NARROW) {
        TEST_ASSERT_EQUAL_UINT8_MESSAGE(
            ConsoleFit::SAME_LINE,
            ConsoleFit::valueBreak(columns, length(line.label), length(line.value)), line.label);
      }
    }
  }
  // "  8000 answers, wrong bits 0x08", 31 characters, on 21 columns: the
  // address, and under it the bits.
  TEST_ASSERT_EQUAL_UINT8(
      2, ConsoleFit::valueBreak(OLED, length("  8000 answers, "), length("wrong bits 0x08")));
  // "DRAM Configured: 48KB" is 21: whole.
  TEST_ASSERT_EQUAL_UINT8(
      ConsoleFit::SAME_LINE,
      ConsoleFit::valueBreak(OLED, length("DRAM Configured: "), length("48KB")));
}

// The label-and-value lines of EI Check and EI Writes, the RAM suites and
// Diagnosis, with the longest of their values: one line wherever they fit -
// every panel of 39 columns and more - else the value under its label.
void test_the_other_label_and_value_lines_fit_every_panel() {
  struct Labelled {
    const char* label;
    const char* value;
  };
  const Labelled lines[] = {
      // EI Check (EiCheckConsole.cpp)
      {"Requests 37E0: ", "40 driven 40"},
      {"37E1-37E3 as 37E0: ", "Yes"},
      {"RS-232 E8-EB: ", "a card answers"},
      {"RAM 8000: ", "nothing answers"},
      // ROM Detection
      {"Writes to the ROM: ", "kept, memory answers"},
      // The RAM suites (RAMTestSuiteConsole.cpp)
      {"Bit 3 (Z19): ", "n/a (not tested)"},
      {"First: 4000 exp 0x55 ", "wrong bits 0x08"},
      {"Failed passes: ", "18 of 19"},
      // Diagnosis (DiagnosisConsole.cpp): the heading, and a suspect
      {"PARTS LEDGER  ", "TEC 10 + EI"},
      {"Z19 4116: ", "DRAM 4000 bit 3 ~"},
  };
  for (uint8_t i = 0; i < Panels::COUNT; i++) {
    const uint8_t columns = ConsoleFit::columns(Panels::ALL[i].width);
    for (const Labelled& line : lines) {
      assertLabelledFits(columns, length(line.label), length(line.value), line.label);
      if (columns >= NARROW) {
        TEST_ASSERT_EQUAL_UINT8_MESSAGE(
            ConsoleFit::SAME_LINE,
            ConsoleFit::valueBreak(columns, length(line.label), length(line.value)), line.label);
      }
    }
  }
  // "Bit 3 (Z19): " and a count of up to eight digits fit 21 columns: the
  // count stays on its line.
  TEST_ASSERT_TRUE(ConsoleFit::fitsOnLine(OLED, length("Bit 3 (Z19): 12345678")));
  // The drive rows are EI rows: below 32 columns the word under the label.
  TEST_ASSERT_EQUAL_UINT8(ConsoleFit::EI_ROW, length("Drive 0 selected: READY     PASS"));
}

// The cassette tests' lines (CassetteTestSuiteConsole.cpp): a step's word
// after its name and "... " where the two fit, else under them, "Motor
// relay..." over "NO ANSWER" on 21 columns; the counts with "no answer" and
// its count under the rest where the line does not fit, never "no" at the
// end of one line and "answer" on the next. The VRAM suite's introduction:
// the size and the passes under the range.
void test_the_cassette_and_vram_lines_fit_every_panel() {
  const char* const names[] = {"Motor relay",     "Contacts at rest", "Output levels",
                               "Input flip-flop", "Output at rest",   "Output held",
                               "Crosstalk",       "Relay pattern",    "Input pulse rates",
                               "Input levels",    "Endurance"};
  const char* const words[] = {"PASS", "FAIL", "NO ANSWER", "DONE (no check)"};
  TEST_ASSERT_EQUAL_UINT8(ConsoleFit::VRAM_INTRO_LEAD, length("Video RAM 3C00-3FFF "));
  TEST_ASSERT_EQUAL_UINT8(ConsoleFit::VRAM_INTRO_REST, length("(1KB), 19 passes"));
  for (uint8_t i = 0; i < Panels::COUNT; i++) {
    const Panels::Panel& panel = Panels::ALL[i];
    const uint8_t columns = ConsoleFit::columns(panel.width);
    for (const char* name : names) {
      for (const char* word : words) {
        assertLabelledFits(columns, (uint8_t)(length(name) + length("... ")), length(word), name);
      }
    }
    // Every count the eleven steps can give.
    const uint8_t at = ConsoleFit::valueBreak(columns, ConsoleFit::CASSETTE_COUNTS_LEAD,
                                              ConsoleFit::CASSETTE_COUNTS_REST);
    for (uint8_t passed = 0; passed <= 11; passed++) {
      for (uint8_t failed = 0; passed + failed <= 11; failed++) {
        for (uint8_t noAnswer = 0; passed + failed + noAnswer <= 11; noAnswer++) {
          char lead[32];
          char rest[32];
          snprintf(lead, sizeof(lead), "Passed %u, failed %u, ", passed, failed);
          snprintf(rest, sizeof(rest), "no answer %u", noAnswer);
          TEST_ASSERT_LESS_OR_EQUAL_UINT8(ConsoleFit::CASSETTE_COUNTS_LEAD, length(lead));
          TEST_ASSERT_LESS_OR_EQUAL_UINT8(ConsoleFit::CASSETTE_COUNTS_REST, length(rest));
          if (at == ConsoleFit::SAME_LINE) {
            TEST_ASSERT_LESS_OR_EQUAL_UINT8_MESSAGE(columns, length(lead) + length(rest),
                                                    panel.name);
          } else {
            TEST_ASSERT_TRUE_MESSAGE(length(lead) + length(rest) > columns, panel.name);
            TEST_ASSERT_LESS_OR_EQUAL_UINT8_MESSAGE(columns, length(lead) - 1, panel.name);
            TEST_ASSERT_LESS_OR_EQUAL_UINT8_MESSAGE(columns, at + length(rest), panel.name);
          }
        }
      }
    }
    assertLabelledFits(columns, ConsoleFit::VRAM_INTRO_LEAD, ConsoleFit::VRAM_INTRO_REST,
                       panel.name);
    assertLabelledFits(columns, ConsoleFit::VRAM_INTRO_LEAD, length("(1KB), 1 pass"), panel.name);
    // The panels of 39 columns and more show every line as before.
    if (columns >= NARROW) {
      TEST_ASSERT_EQUAL_UINT8(ConsoleFit::SAME_LINE, at);
      TEST_ASSERT_EQUAL_UINT8(ConsoleFit::SAME_LINE,
                              ConsoleFit::valueBreak(columns, length("Input pulse rates... "),
                                                     length("DONE (no check)")));
      TEST_ASSERT_EQUAL_UINT8(ConsoleFit::SAME_LINE,
                              ConsoleFit::valueBreak(columns, ConsoleFit::VRAM_INTRO_LEAD,
                                                     ConsoleFit::VRAM_INTRO_REST));
    }
  }
  // On 21 columns "Motor relay... NO ANSWER" is 24: the word under the name,
  // indented; "Output levels... PASS" is 21 and whole.
  TEST_ASSERT_EQUAL_UINT8(
      2, ConsoleFit::valueBreak(OLED, length("Motor relay... "), length("NO ANSWER")));
  TEST_ASSERT_EQUAL_UINT8(
      ConsoleFit::SAME_LINE,
      ConsoleFit::valueBreak(OLED, length("Output levels... "), length("PASS")));
}

// About on every panel (AboutConsole.cpp): the display's name under its
// label where the two do not fit, DRAM under the board where "Board: Rev G
// DRAM: 16KB" does not fit, and the four lines of memory in their short form
// where the long ones do not fit - on 21 and 26 columns. The panels of 39
// columns and more show what they showed, with the line of the least free.
void test_abouts_lines_fit_every_panel() {
  const char* const longForm[] = {" Free, heap to stack: 8191 bytes",
                                  " Least free since start: 8191 bytes",
                                  " Used, at most: 8191 bytes", " Usage, at most: 100.0%"};
  const char* const shortForm[] = {" Free: 8191B", " Least free: 8191B", " Used: <=8191B",
                                   " Usage: <=100.0%"};
  const char* const boards[] = {"Unknown", "Rev G", "TEC 10"};
  const char* const drams[] = {"not set", "16KB", "48KB"};
  TEST_ASSERT_EQUAL_UINT8(ConsoleFit::ABOUT_MEMORY_LINE, length(longForm[1]));
  TEST_ASSERT_EQUAL_UINT8(ConsoleFit::ABOUT_DISPLAY_LABEL, length("Display: "));
  for (uint8_t i = 0; i < Panels::COUNT; i++) {
    const Panels::Panel& panel = Panels::ALL[i];
    const uint8_t columns = ConsoleFit::columns(panel.width);
    const bool brief = ConsoleFit::aboutMemoryShort(columns);
    for (uint8_t line = 0; line < 4; line++) {
      const char* text = brief ? shortForm[line] : longForm[line];
      TEST_ASSERT_LESS_OR_EQUAL_UINT8_MESSAGE(columns, length(text), text);
    }
    if (columns >= NARROW) {
      TEST_ASSERT_FALSE_MESSAGE(brief, panel.name);
    }
    assertLabelledFits(columns, ConsoleFit::ABOUT_DISPLAY_LABEL, length("SSD1306 128x64 SPI"),
                       panel.name);
    for (const char* board : boards) {
      for (const char* dram : drams) {
        const uint16_t whole =
            (uint16_t)(length("Board: ") + length(board) + length("   DRAM: ") + length(dram));
        if (ConsoleFit::boardAndDramFit(columns, length(board), length(dram))) {
          TEST_ASSERT_LESS_OR_EQUAL_UINT16_MESSAGE(columns, whole, panel.name);
        } else {
          TEST_ASSERT_TRUE_MESSAGE(whole > columns, panel.name);  // apart only where they must be
          TEST_ASSERT_LESS_OR_EQUAL_UINT8_MESSAGE(columns, length("Board: ") + length(board),
                                                  panel.name);
          TEST_ASSERT_LESS_OR_EQUAL_UINT8_MESSAGE(columns, length("DRAM: ") + length(dram),
                                                  panel.name);
        }
      }
    }
  }
  // "Board: Rev G   DRAM: 16KB" is 25: two lines on 21 columns, one on 26,
  // where "Board: Unknown   DRAM: not set", 30, takes two.
  TEST_ASSERT_FALSE(ConsoleFit::boardAndDramFit(OLED, length("Rev G"), length("16KB")));
  TEST_ASSERT_TRUE(ConsoleFit::boardAndDramFit(ST7735, length("Rev G"), length("16KB")));
  TEST_ASSERT_FALSE(ConsoleFit::boardAndDramFit(ST7735, length("Unknown"), length("not set")));
  TEST_ASSERT_TRUE(ConsoleFit::aboutMemoryShort(OLED));
  TEST_ASSERT_TRUE(ConsoleFit::aboutMemoryShort(ST7735));
}

// Diagnosis's counts on the panels of 26 columns or fewer - the ST7735 and
// the 128x64 panels - come after the ledger's conclusions, and the states no
// part is in are left out there, all but Suspect. The wider panels keep every
// count, first, as they had them.
void test_the_ledger_counts_follow_the_conclusions_on_the_small_panels() {
  for (uint8_t i = 0; i < Panels::COUNT; i++) {
    const uint8_t columns = ConsoleFit::columns(Panels::ALL[i].width);
    const char* name = Panels::ALL[i].name;
    const bool small = i == Panels::ST7735 || i == Panels::OLED;
    TEST_ASSERT_EQUAL_MESSAGE(small, ConsoleFit::ledgerCountsLast(columns), name);
    TEST_ASSERT_EQUAL_MESSAGE(!small, ConsoleFit::ledgerCountShown(columns, 0, false), name);
    TEST_ASSERT_TRUE_MESSAGE(ConsoleFit::ledgerCountShown(columns, 0, true), name);
    TEST_ASSERT_TRUE_MESSAGE(ConsoleFit::ledgerCountShown(columns, 1, false), name);
    TEST_ASSERT_TRUE_MESSAGE(ConsoleFit::ledgerCountShown(columns, 255, false), name);
  }
}

void test_digits_of_a_number() {
  TEST_ASSERT_EQUAL_UINT8(1, ConsoleFit::digits(0));
  TEST_ASSERT_EQUAL_UINT8(1, ConsoleFit::digits(9));
  TEST_ASSERT_EQUAL_UINT8(2, ConsoleFit::digits(10));
  TEST_ASSERT_EQUAL_UINT8(2, ConsoleFit::digits(48));
  TEST_ASSERT_EQUAL_UINT8(3, ConsoleFit::digits(100));
  TEST_ASSERT_EQUAL_UINT8(5, ConsoleFit::digits(65535));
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
  RUN_TEST(test_every_bus_check_step_fits_every_panel);
  RUN_TEST(test_a_steps_word_stays_on_its_line);
  RUN_TEST(test_wide_panels_keep_every_step_as_it_was);
  RUN_TEST(test_hw_detections_lines_fit_every_panel);
  RUN_TEST(test_the_other_label_and_value_lines_fit_every_panel);
  RUN_TEST(test_the_cassette_and_vram_lines_fit_every_panel);
  RUN_TEST(test_abouts_lines_fit_every_panel);
  RUN_TEST(test_the_ledger_counts_follow_the_conclusions_on_the_small_panels);
  RUN_TEST(test_digits_of_a_number);
  return UNITY_END();
}
