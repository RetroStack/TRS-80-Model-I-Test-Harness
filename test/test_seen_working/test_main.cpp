// SeenWorking.h: the ROM's prompt in video RAM and its keyboard scan on the
// bus. The texts and codes are what the emulator's video RAM holds after a
// start with each ROM, with and without the lower-case modification; the
// scan addresses are what its Level II and Level I ROMs read while they
// wait for a key.
#include <stdint.h>
#include <string.h>
#include <unity.h>

#include <vector>

#include "SeenWorking.h"
#include "boardsim/ProbeRun.h"

void setUp() {}
void tearDown() {}

namespace {

// Video RAM as a board that stores all eight bits would hold it.
struct Screen {
  uint8_t cells[1024];
  uint16_t reads;

  Screen() : reads(0) {
    memset(cells, 0x20, sizeof(cells));
  }
  uint8_t read(uint16_t address) {
    reads++;
    return cells[address - 0x3C00];
  }
  // Text as the ROM stores it on a stock board: the codes of the letters.
  void print(uint8_t line, uint8_t column, const char* text, uint8_t stride = 1) {
    for (; *text != '\0'; text++, column = (uint8_t)(column + stride)) {
      cells[line * 64 + column] = (uint8_t)*text;
    }
  }
  // The same on a board with the lower-case modification: the ROM writes
  // its letters without bit 6, and the board keeps that.
  void printWithoutBit6(uint8_t line, uint8_t column, const char* text) {
    for (; *text != '\0'; text++, column++) {
      const uint8_t code = (uint8_t)*text;
      cells[line * 64 + column] = (uint8_t)(code >= 0x40 ? code - 0x40 : code);
    }
  }
};

// The bus as a row of spans, each so many calls long: every call of the
// listener moves time on by one, as every port read on the Mega does.
struct Timeline {
  struct Span {
    uint8_t calls;
    bool ras;  // true: high
    bool rd;
    uint16_t address;
  };
  std::vector<Span> spans;
  uint32_t now;
  uint32_t length;

  Timeline() : now(0), length(0) {}
  void add(uint8_t calls, bool ras, bool rd, uint16_t address) {
    const Span span = {calls, ras, rd, address};
    spans.push_back(span);
    length += calls;
  }
  // A read cycle of the Z80, long enough for one sample, and a pause.
  void readCycle(uint16_t address) {
    add(5, false, false, address);
    add(3, true, true, 0xFFFF);
  }
  const Span& at() {
    uint32_t t = now++ % length;
    for (size_t i = 0;; i++) {
      if (t < spans[i].calls) {
        return spans[i];
      }
      t -= spans[i].calls;
    }
  }
  bool ras() {
    return at().ras;
  }
  bool rd() {
    return at().rd;
  }
  uint16_t address() {
    return at().address;
  }
};

}  // namespace

// ---------------------------------------------------------------------------
// The prompt
// ---------------------------------------------------------------------------

void test_a_blank_screen_is_no_prompt() {
  Screen screen;
  TEST_ASSERT_FALSE(SeenWorking::promptOnScreen(screen));
  // And it took a read or two per line and mode to say so, not the screen.
  TEST_ASSERT_TRUE(screen.reads < 200);
}

void test_the_cold_start_question_of_level_ii() {
  Screen early;
  early.print(0, 0, "MEMORY SIZE?");  // Level II 1.0 to 1.2
  TEST_ASSERT_TRUE(SeenWorking::promptOnScreen(early));
  Screen late;
  late.print(0, 0, "MEM SIZE?");  // Level II 1.3
  TEST_ASSERT_TRUE(SeenWorking::promptOnScreen(late));
}

void test_ready_with_the_prompt_below_it() {
  Screen level2;
  level2.print(0, 0, "MEM SIZE?");
  level2.print(1, 0, "R/S L2 BASIC");
  level2.print(2, 0, "READY");
  level2.print(3, 0, ">_");
  TEST_ASSERT_TRUE(SeenWorking::promptOnScreen(level2));
  Screen level1;  // nothing else on the screen
  level1.print(0, 0, "READY");
  level1.print(1, 0, ">_");
  TEST_ASSERT_TRUE(SeenWorking::promptOnScreen(level1));
  Screen scrolled;  // the screen has scrolled: the prompt is at its end
  scrolled.print(14, 0, "READY");
  scrolled.print(15, 0, ">");
  TEST_ASSERT_TRUE(SeenWorking::promptOnScreen(scrolled));
}

void test_the_prompt_on_a_board_that_stores_bit_6() {
  // The emulator with the lower-case modification: READY is 12 05 01 04 19.
  Screen screen;
  screen.printWithoutBit6(2, 0, "READY");
  screen.printWithoutBit6(3, 0, ">");
  TEST_ASSERT_EQUAL_HEX8(0x12, screen.cells[2 * 64]);
  TEST_ASSERT_TRUE(SeenWorking::promptOnScreen(screen));
  Screen cold;
  cold.printWithoutBit6(0, 0, "MEM SIZE?");
  TEST_ASSERT_TRUE(SeenWorking::promptOnScreen(cold));
}

void test_the_prompt_in_32_column_mode() {
  Screen screen;
  screen.print(4, 0, "READY", 2);
  screen.print(5, 0, ">", 2);
  TEST_ASSERT_TRUE(SeenWorking::promptOnScreen(screen));
}

void test_what_is_not_a_prompt() {
  Screen alone;  // READY, and no prompt below: a listing, a program's text
  alone.print(2, 0, "READY");
  TEST_ASSERT_FALSE(SeenWorking::promptOnScreen(alone));

  Screen last;  // on the last line there is no line below
  last.print(15, 0, "READY");
  TEST_ASSERT_FALSE(SeenWorking::promptOnScreen(last));

  Screen indented;  // the ROM prints it at the start of a line
  indented.print(2, 3, "READY");
  indented.print(3, 0, ">");
  TEST_ASSERT_FALSE(SeenWorking::promptOnScreen(indented));

  Screen graphics;  // the same low bits with bit 7 set are graphics blocks
  const uint8_t blocks[5] = {0x92, 0x85, 0x81, 0x84, 0x99};
  memcpy(&graphics.cells[2 * 64], blocks, sizeof(blocks));
  graphics.print(3, 0, ">");
  TEST_ASSERT_FALSE(SeenWorking::promptOnScreen(graphics));

  Screen lower;  // the ROM never prints lower case
  lower.print(2, 0, "ready");
  lower.print(3, 0, ">");
  TEST_ASSERT_FALSE(SeenWorking::promptOnScreen(lower));

  Screen cut;  // most of the question is not the question
  cut.print(0, 0, "MEM SIZE");
  TEST_ASSERT_FALSE(SeenWorking::promptOnScreen(cut));
}

void test_memory_as_it_powers_up_is_no_prompt() {
  // What a dead machine shows: whatever the chips came up with.
  for (uint32_t seed = 1; seed <= 200; seed++) {
    Screen screen;
    uint32_t x = seed * 2654435761UL;
    for (uint16_t i = 0; i < 1024; i++) {
      x = x * 1664525UL + 1013904223UL;
      screen.cells[i] = (uint8_t)(x >> 24);
    }
    TEST_ASSERT_FALSE(SeenWorking::promptOnScreen(screen));
  }
}

void test_the_prompt_in_the_video_ram_of_the_board_model() {
  // A Rev G board keeps seven bits and makes bit 6: what was written as
  // "READY" reads as "READY", and is found.
  BoardSim::RevGMachine machine;
  BoardSim::ProbeBus bus(machine.bus);
  for (uint16_t i = 0; i < 1024; i++) {
    machine.bus.writeMemory((uint16_t)(0x3C00 + i), 0x20);
  }
  TEST_ASSERT_FALSE(SeenWorking::promptOnScreen(bus));
  const char* ready = "READY";
  for (uint8_t i = 0; i < 5; i++) {
    machine.bus.writeMemory((uint16_t)(0x3C80 + i), (uint8_t)ready[i]);
  }
  TEST_ASSERT_FALSE(SeenWorking::promptOnScreen(bus));
  machine.bus.writeMemory(0x3CC0, '>');
  TEST_ASSERT_EQUAL_HEX8('R', machine.bus.readMemory(0x3C80));
  TEST_ASSERT_TRUE(SeenWorking::promptOnScreen(bus));
}

// ---------------------------------------------------------------------------
// The keyboard scan
// ---------------------------------------------------------------------------

void test_the_addresses_the_rom_scans() {
  static const uint16_t scanned[] = {0x3801, 0x3802, 0x3804, 0x3808, 0x3810,
                                     0x3820, 0x3840, 0x3880, 0x387F, 0x38FF};
  for (size_t i = 0; i < sizeof(scanned) / sizeof(scanned[0]); i++) {
    TEST_ASSERT_TRUE(SeenWorking::isScanAddress(scanned[i]));
  }
  TEST_ASSERT_FALSE(SeenWorking::isScanAddress(0x3800));  // no row at all
  TEST_ASSERT_FALSE(SeenWorking::isScanAddress(0x3803));  // two rows
  TEST_ASSERT_FALSE(SeenWorking::isScanAddress(0x3901));  // a mirror: the ROM uses 38xx
  TEST_ASSERT_FALSE(SeenWorking::isScanAddress(0x3C01));
}

void test_the_scan_of_level_ii_is_heard() {
  Timeline bus;
  for (uint8_t row = 0; row < 8; row++) {
    bus.readCycle((uint16_t)(0x3800 | (1 << row)));
    bus.readCycle(0x03E8);            // and the ROM reads itself in between
    bus.add(4, false, true, 0x0055);  // a refresh cycle: RAS* without RD*
  }
  const SeenWorking::Scan scan = SeenWorking::listenForKeyboardScan(bus, 400);
  TEST_ASSERT_TRUE(scan.reads >= SeenWorking::SCAN_MIN_READS);
  TEST_ASSERT_EQUAL_UINT16(0, scan.strays);
  TEST_ASSERT_TRUE(SeenWorking::romScansKeyboard(scan));
}

void test_the_scan_of_level_i_is_heard() {
  Timeline bus;
  bus.readCycle(0x387F);
  bus.readCycle(0x0B43);
  bus.readCycle(0x40AC);
  TEST_ASSERT_TRUE(SeenWorking::romScansKeyboard(SeenWorking::listenForKeyboardScan(bus, 400)));
}

void test_a_bus_that_is_silent_or_only_reads_elsewhere_is_no_scan() {
  Timeline silent;
  silent.add(8, true, true, 0xFFFF);
  SeenWorking::Scan scan = SeenWorking::listenForKeyboardScan(silent, 400);
  TEST_ASSERT_EQUAL_UINT16(0, scan.reads);
  TEST_ASSERT_FALSE(SeenWorking::romScansKeyboard(scan));

  Timeline elsewhere;  // a program that never asks for a key
  elsewhere.readCycle(0x0123);
  elsewhere.readCycle(0x4567);
  scan = SeenWorking::listenForKeyboardScan(elsewhere, 400);
  TEST_ASSERT_EQUAL_UINT16(0, scan.reads);
  TEST_ASSERT_FALSE(SeenWorking::romScansKeyboard(scan));
}

void test_a_cpu_that_ran_off_into_the_keyboard_is_no_scan() {
  // The keyboard reads 00, which is NOP: a lost CPU walks through its
  // range address by address. Some of those are rows. Most are not.
  Timeline bus;
  for (uint16_t address = 0x3800; address <= 0x3BFF; address++) {
    bus.readCycle(address);
  }
  const SeenWorking::Scan scan = SeenWorking::listenForKeyboardScan(bus, 20000);
  TEST_ASSERT_TRUE(scan.reads >= SeenWorking::SCAN_MIN_READS);  // it did pass the rows
  TEST_ASSERT_TRUE(scan.strays > 0);
  TEST_ASSERT_FALSE(SeenWorking::romScansKeyboard(scan));
}

void test_a_cycle_that_ends_while_the_address_is_read_does_not_count() {
  // RAS* and RD* low for three calls only: the address that was read may
  // already be the next cycle's.
  Timeline bus;
  bus.add(3, false, false, 0x3801);
  bus.add(5, true, true, 0xFFFF);
  const SeenWorking::Scan scan = SeenWorking::listenForKeyboardScan(bus, 400);
  TEST_ASSERT_EQUAL_UINT16(0, scan.reads);
  TEST_ASSERT_EQUAL_UINT16(0, scan.strays);
}

void test_a_write_or_a_refresh_at_a_row_address_is_not_a_read() {
  Timeline bus;
  bus.add(5, false, true, 0x3801);  // RAS* low, RD* high
  bus.add(3, true, true, 0xFFFF);
  TEST_ASSERT_EQUAL_UINT16(0, SeenWorking::listenForKeyboardScan(bus, 400).reads);
}

void test_too_few_reads_are_not_a_scan() {
  SeenWorking::Scan scan = {(uint16_t)(SeenWorking::SCAN_MIN_READS - 1), 0};
  TEST_ASSERT_FALSE(SeenWorking::romScansKeyboard(scan));
  scan.reads = SeenWorking::SCAN_MIN_READS;
  TEST_ASSERT_TRUE(SeenWorking::romScansKeyboard(scan));
  scan.strays = 1;
  TEST_ASSERT_FALSE(SeenWorking::romScansKeyboard(scan));
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_a_blank_screen_is_no_prompt);
  RUN_TEST(test_the_cold_start_question_of_level_ii);
  RUN_TEST(test_ready_with_the_prompt_below_it);
  RUN_TEST(test_the_prompt_on_a_board_that_stores_bit_6);
  RUN_TEST(test_the_prompt_in_32_column_mode);
  RUN_TEST(test_what_is_not_a_prompt);
  RUN_TEST(test_memory_as_it_powers_up_is_no_prompt);
  RUN_TEST(test_the_prompt_in_the_video_ram_of_the_board_model);
  RUN_TEST(test_the_addresses_the_rom_scans);
  RUN_TEST(test_the_scan_of_level_ii_is_heard);
  RUN_TEST(test_the_scan_of_level_i_is_heard);
  RUN_TEST(test_a_bus_that_is_silent_or_only_reads_elsewhere_is_no_scan);
  RUN_TEST(test_a_cpu_that_ran_off_into_the_keyboard_is_no_scan);
  RUN_TEST(test_a_cycle_that_ends_while_the_address_is_read_does_not_count);
  RUN_TEST(test_a_write_or_a_refresh_at_a_row_address_is_not_a_read);
  RUN_TEST(test_too_few_reads_are_not_a_scan);
  return UNITY_END();
}
