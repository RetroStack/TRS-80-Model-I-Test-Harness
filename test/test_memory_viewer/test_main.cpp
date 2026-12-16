// The memory viewer's arithmetic and text (M1TestHarness/MemoryViewer.h).
//
// The viewer is shown on panels from 128 to 480 pixels wide and pages through
// regions that end anywhere up to the top of memory. What a page holds, where
// paging stops and what a line looks like is decided here, where it can be
// checked for every panel and every region without a Model I.
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <unity.h>

#include "MemoryViewer.h"
#include "Panels.h"

using MemoryViewer::Region;

void setUp() {}
void tearDown() {}

// ---------------------------------------------------------------------------
// Regions
// ---------------------------------------------------------------------------

void test_the_three_regions() {
  TEST_ASSERT_EQUAL_HEX16(0x0000, MemoryViewer::regionStart(Region::ROM));
  // ROM includes socket D: 1 KB at 0x3000, used by the Japanese machines.
  TEST_ASSERT_EQUAL_UINT32(0x3400UL, MemoryViewer::regionEnd(Region::ROM, 16));
  TEST_ASSERT_EQUAL_HEX16(0x3C00, MemoryViewer::regionStart(Region::VIDEO_RAM));
  TEST_ASSERT_EQUAL_UINT32(0x4000UL, MemoryViewer::regionEnd(Region::VIDEO_RAM, 16));
  TEST_ASSERT_EQUAL_HEX16(0x4000, MemoryViewer::regionStart(Region::DRAM));
}

void test_no_region_reaches_the_expansion_interface_io_block() {
  // Reading 0x37E0-0x37FF has side effects there (it clears interrupt latches).
  TEST_ASSERT_TRUE(MemoryViewer::regionEnd(Region::ROM, 48) <= MemoryMap::EI_IO_FIRST);
  TEST_ASSERT_TRUE(MemoryViewer::regionStart(Region::VIDEO_RAM) > MemoryMap::EI_IO_LAST);
  TEST_ASSERT_TRUE(MemoryViewer::regionStart(Region::EI_RAM) > MemoryMap::EI_IO_LAST);
}

// The interface's memory: both banks, 8000 to the top, whatever DRAM size is
// set - an interface alone has nothing at 4000, where the DRAM viewer starts.
void test_the_interface_region_is_its_two_banks() {
  TEST_ASSERT_EQUAL_HEX16(0x8000, MemoryViewer::regionStart(Region::EI_RAM));
  TEST_ASSERT_EQUAL_UINT32(0x10000UL, MemoryViewer::regionEnd(Region::EI_RAM, 0));
  TEST_ASSERT_EQUAL_UINT32(0x10000UL, MemoryViewer::regionEnd(Region::EI_RAM, 16));
}

void test_dram_ends_where_the_configured_size_says() {
  TEST_ASSERT_EQUAL_UINT32(0x5000UL, MemoryViewer::regionEnd(Region::DRAM, 4));
  TEST_ASSERT_EQUAL_UINT32(0x8000UL, MemoryViewer::regionEnd(Region::DRAM, 16));
  TEST_ASSERT_EQUAL_UINT32(0x10000UL, MemoryViewer::regionEnd(Region::DRAM, 48));
  // The size of the other regions does not depend on it.
  TEST_ASSERT_EQUAL_UINT32(0x3400UL, MemoryViewer::regionEnd(Region::ROM, 48));
}

void test_an_address_is_in_a_region_from_its_start_to_one_before_its_end() {
  TEST_ASSERT_FALSE(MemoryViewer::inRegion(0x3BFF, 0x3C00, 0x4000));
  TEST_ASSERT_TRUE(MemoryViewer::inRegion(0x3C00, 0x3C00, 0x4000));
  TEST_ASSERT_TRUE(MemoryViewer::inRegion(0x3FFF, 0x3C00, 0x4000));
  TEST_ASSERT_FALSE(MemoryViewer::inRegion(0x4000, 0x3C00, 0x4000));
  // The top of memory with 48 KB: 0xFFFF is the last DRAM address.
  TEST_ASSERT_TRUE(MemoryViewer::inRegion(0xFFFF, 0x4000, 0x10000UL));
  // No DRAM configured: nothing is in the region.
  TEST_ASSERT_FALSE(MemoryViewer::inRegion(0x4000, 0x4000, 0x4000));
}

// ---------------------------------------------------------------------------
// Layout
// ---------------------------------------------------------------------------

namespace {

void assertLayout(uint16_t width, uint8_t bytes, bool text, bool compact) {
  const MemoryViewer::Layout layout = MemoryViewer::layoutFor(width, 200);
  TEST_ASSERT_EQUAL_UINT8_MESSAGE(bytes, layout.bytesPerLine, "bytes per line");
  TEST_ASSERT_EQUAL_MESSAGE(text, layout.showText, "text column");
  TEST_ASSERT_EQUAL_MESSAGE(compact, layout.compactPosition, "compact position line");
}

}  // namespace

void test_layout_for_each_panel_width() {
  assertLayout(480, 16, true, false);  // 80 characters: 7 + 4 x 16 = 71
  assertLayout(320, 8, true, false);   // 53 characters: 16 bytes would need 71
  assertLayout(240, 8, true, false);   // 40 characters: 7 + 4 x 8 = 39
  assertLayout(160, 4, true, false);   // 26 characters: 7 + 4 x 4 = 23
  assertLayout(128, 4, false, true);   // 21 characters: hex only, 6 + 3 x 4 = 18
}

void test_a_line_never_exceeds_the_width_of_the_panel() {
  for (uint16_t width = 108; width <= 1000; width++) {
    const MemoryViewer::Layout layout = MemoryViewer::layoutFor(width, 200);
    const uint16_t maxChars = width / 6;
    const uint16_t lineChars =
        (uint16_t)(layout.showText ? 7 + 4 * layout.bytesPerLine : 5 + 3 * layout.bytesPerLine);
    char message[48];
    snprintf(message, sizeof(message), "a dump line wraps at %u pixels", (unsigned)width);
    TEST_ASSERT_TRUE_MESSAGE(lineChars <= maxChars, message);
    TEST_ASSERT_TRUE(layout.bytesPerLine == 4 || layout.bytesPerLine == 8 ||
                     layout.bytesPerLine == 16 || layout.bytesPerLine == 32);
  }
}

void test_the_widest_panels_show_32_bytes() {
  assertLayout(135 * 6, 32, true, false);  // 7 + 4 x 32 = 135 characters
  assertLayout(2000, 32, true, false);
}

void test_lines_per_page_leaves_room_for_the_position_line() {
  // Position line + dump lines, the last of them without a newline, stay
  // below the console's paging threshold.
  TEST_ASSERT_EQUAL_UINT16(33, MemoryViewer::layoutFor(480, 280).linesPerPage);
  TEST_ASSERT_EQUAL_UINT16(23, MemoryViewer::layoutFor(480, 200).linesPerPage);
  TEST_ASSERT_EQUAL_UINT16(10, MemoryViewer::layoutFor(480, 100).linesPerPage);
  for (uint16_t height = 24; height <= 480; height++) {
    const uint16_t lines = MemoryViewer::layoutFor(480, height).linesPerPage;
    // One position line and `lines` dump lines need lines newlines; the
    // console pages when the cursor's next line would not fit.
    char message[40];
    snprintf(message, sizeof(message), "height %u: page overflows", height);
    TEST_ASSERT_TRUE_MESSAGE((uint16_t)(lines * 8 + 8) < height || lines == 1, message);
  }
}

// The page against the console it is printed on, on every panel the firmware
// is built for: the content area the library lays out there, less the band
// its paging prompt takes where there is no footer (test/support/Panels.h).
// The position line and the dump lines - the last without a newline - fill
// at most the console's page: no character of the page needs room on a
// further one, so the console never waits for a button and the next press
// reaches the viewer. Up to 1.4.0 the press after a page was lost, put down
// to a page one line too long (TODO.md).
void test_a_page_fits_the_console_on_every_panel() {
  for (uint8_t i = 0; i < Panels::COUNT; i++) {
    const Panels::Panel& panel = Panels::ALL[i];
    const Panels::Area area = Panels::content(panel);
    const bool footer = Panels::chromeOf(panel).footerHeight > 0;
    const uint16_t pageHeight =
        (uint16_t)(footer ? area.height : area.height - Panels::overlayHeight(panel));
    const uint16_t consoleLines = (uint16_t)(pageHeight / 8);
    const MemoryViewer::Layout layout = MemoryViewer::layoutFor(area.width, area.height);
    TEST_ASSERT_TRUE_MESSAGE(1 + layout.linesPerPage <= consoleLines, panel.name);
    // And no more than one line of it is left empty.
    TEST_ASSERT_TRUE_MESSAGE(1 + layout.linesPerPage + 1 >= consoleLines, panel.name);
  }
  // The 128x64 panels: 52 rows, less the prompt's band of 10, hold five
  // lines - the position line and four of dump, four bytes each.
  const Panels::Area oled = Panels::content(Panels::ALL[Panels::OLED]);
  TEST_ASSERT_EQUAL_UINT16(52, oled.height);
  TEST_ASSERT_EQUAL_UINT16(4, MemoryViewer::layoutFor(oled.width, oled.height).linesPerPage);
}

void test_a_short_panel_gets_the_lines_that_fit_not_a_minimum_of_five() {
  TEST_ASSERT_EQUAL_UINT16(3, MemoryViewer::layoutFor(128, 40).linesPerPage);
  TEST_ASSERT_EQUAL_UINT16(1, MemoryViewer::layoutFor(128, 24).linesPerPage);
  TEST_ASSERT_EQUAL_UINT16(1, MemoryViewer::layoutFor(128, 8).linesPerPage);  // never none
}

// ---------------------------------------------------------------------------
// Paging
// ---------------------------------------------------------------------------

void test_page_up_needs_a_whole_page_above() {
  const uint16_t page = 16 * 33;
  TEST_ASSERT_FALSE(MemoryViewer::canPageUp(0x4000, 0x4000, page));
  TEST_ASSERT_FALSE(MemoryViewer::canPageUp(0x4000 + page - 1, 0x4000, page));
  TEST_ASSERT_TRUE(MemoryViewer::canPageUp(0x4000 + page, 0x4000, page));
  // ROM starts at 0.
  TEST_ASSERT_FALSE(MemoryViewer::canPageUp(0, 0, page));
  TEST_ASSERT_TRUE(MemoryViewer::canPageUp(page, 0, page));
}

void test_page_down_never_lands_on_a_page_that_starts_at_the_end() {
  const uint16_t page = 256;
  // Video RAM is exactly four such pages. From the fourth there is no fifth:
  // it would start at 0x4000 and show nothing but dashes.
  TEST_ASSERT_TRUE(MemoryViewer::canPageDown(0x3C00, 0x4000, page));
  TEST_ASSERT_TRUE(MemoryViewer::canPageDown(0x3E00, 0x4000, page));
  TEST_ASSERT_FALSE(MemoryViewer::canPageDown(0x3F00, 0x4000, page));
  // A last page that is only partly inside the region can still be reached.
  TEST_ASSERT_TRUE(MemoryViewer::canPageDown(0x3E80, 0x4000, page));
}

void test_page_down_at_the_top_of_memory_does_not_wrap_to_zero() {
  // 48 KB: the region ends at 0x10000. The page that starts at 0xFF00 is the
  // last one; one more step would put the 16-bit address at 0x0000.
  const uint16_t page = 256;
  TEST_ASSERT_TRUE(MemoryViewer::canPageDown(0x4000, 0x10000UL, page));
  TEST_ASSERT_TRUE(MemoryViewer::canPageDown(0xFE00, 0x10000UL, page));
  TEST_ASSERT_FALSE(MemoryViewer::canPageDown(0xFF00, 0x10000UL, page));
}

void test_walking_down_and_up_again_visits_the_same_pages() {
  // Every panel layout against every region size: paging down to the end
  // and back up returns to the start, and never leaves the region.
  const uint16_t pages[] = {4 * 3, 4 * 10, 8 * 23, 8 * 33, 16 * 33, 32 * 40};
  const uint32_t ends[] = {0x3400UL, 0x4000UL, 0x5000UL, 0x8000UL, 0xC000UL, 0x10000UL};
  const uint16_t starts[] = {0x0000, 0x3C00, 0x4000, 0x4000, 0x4000, 0x4000};
  for (uint8_t p = 0; p < 6; p++) {
    for (uint8_t r = 0; r < 6; r++) {
      uint16_t current = starts[r];
      uint16_t steps = 0;
      while (MemoryViewer::canPageDown(current, ends[r], pages[p])) {
        current = (uint16_t)(current + pages[p]);
        steps++;
        TEST_ASSERT_TRUE(MemoryViewer::inRegion(current, starts[r], ends[r]));
      }
      while (MemoryViewer::canPageUp(current, starts[r], pages[p])) {
        current = (uint16_t)(current - pages[p]);
        steps--;
      }
      TEST_ASSERT_EQUAL_HEX16(starts[r], current);
      TEST_ASSERT_EQUAL_UINT16(0, steps);
    }
  }
}

// SELECT and LEFT jump a KB, round the region: from its start SELECT visits
// every KB of it, each on a 1 KB boundary inside the region, and comes back
// to the start; LEFT visits them the other way round, the last KB first. On
// every region and DRAM size - ROM's 13 KB end with socket D's, and 48 KB
// of DRAM at the top of memory, where a 16-bit address would wrap to 0.
void test_select_and_left_jump_a_kb_round_the_region() {
  const Region regions[] = {Region::ROM, Region::VIDEO_RAM, Region::DRAM, Region::EI_RAM};
  const uint16_t sizes[] = {4, 16, 32, 48};
  for (uint8_t r = 0; r < sizeof(regions) / sizeof(regions[0]); r++) {
    for (uint8_t s = 0; s < sizeof(sizes) / sizeof(sizes[0]); s++) {
      const uint16_t start = MemoryViewer::regionStart(regions[r]);
      const uint32_t end = MemoryViewer::regionEnd(regions[r], sizes[s]);
      const uint32_t kbs = (end - start) / MemoryViewer::JUMP_BYTES;
      uint16_t forward = start;
      uint16_t back = start;
      for (uint32_t step = 1; step <= kbs; step++) {
        forward = MemoryViewer::jumpForward(forward, start, end);
        back = MemoryViewer::jumpBack(back, start, end);
        const uint16_t expectedForward = (uint16_t)(step == kbs ? start : start + step * 1024);
        const uint16_t expectedBack = (uint16_t)(step == kbs ? start : end - step * 1024);
        TEST_ASSERT_EQUAL_HEX16(expectedForward, forward);
        TEST_ASSERT_EQUAL_HEX16(expectedBack, back);
        TEST_ASSERT_TRUE(MemoryViewer::inRegion(forward, start, end));
        TEST_ASSERT_TRUE(MemoryViewer::inRegion(back, start, end));
      }
    }
  }
  TEST_ASSERT_EQUAL_UINT32(13, (MemoryViewer::regionEnd(Region::ROM, 0) - 0) / 1024);
  TEST_ASSERT_EQUAL_HEX16(0x3000, MemoryViewer::jumpBack(0x0000, 0x0000, 0x3400));
  TEST_ASSERT_EQUAL_HEX16(0x4000, MemoryViewer::jumpForward(0xFC00, 0x4000, 0x10000UL));
  // Video RAM is one KB: both stay on it.
  TEST_ASSERT_EQUAL_HEX16(0x3C00, MemoryViewer::jumpForward(0x3C00, 0x3C00, 0x4000));
  TEST_ASSERT_EQUAL_HEX16(0x3C00, MemoryViewer::jumpBack(0x3C00, 0x3C00, 0x4000));
}

// From a page inside a KB - UP and DOWN step by pages of 16 to 152 bytes -
// SELECT goes on to the next KB and LEFT back to the start of this one.
void test_a_jump_from_inside_a_kb_lands_on_a_boundary() {
  TEST_ASSERT_EQUAL_HEX16(0x4400, MemoryViewer::jumpForward(0x4010, 0x4000, 0x8000));
  TEST_ASSERT_EQUAL_HEX16(0x4000, MemoryViewer::jumpBack(0x4010, 0x4000, 0x8000));
  TEST_ASSERT_EQUAL_HEX16(0x4400, MemoryViewer::jumpBack(0x47F0, 0x4000, 0x8000));
  TEST_ASSERT_EQUAL_HEX16(0x4000, MemoryViewer::jumpForward(0x7FF0, 0x4000, 0x8000));
  TEST_ASSERT_EQUAL_HEX16(0x3C00, MemoryViewer::jumpBack(0x3FF0, 0x3C00, 0x4000));
}

// DRAM of no size has nothing to jump to: the viewer stays at its start.
void test_a_region_with_nothing_in_it_does_not_jump() {
  const uint32_t end = MemoryViewer::regionEnd(Region::DRAM, 0);
  TEST_ASSERT_EQUAL_HEX16(0x4000, MemoryViewer::jumpForward(0x4000, 0x4000, end));
  TEST_ASSERT_EQUAL_HEX16(0x4000, MemoryViewer::jumpBack(0x4000, 0x4000, end));
}

void test_only_lines_inside_the_region_are_shown() {
  // 0x4000 bytes, 16 per line, 33 lines per page.
  TEST_ASSERT_EQUAL_UINT16(33, MemoryViewer::linesOnPage(0x4000, 0x8000, 16, 33));
  // The last page of video RAM with 8 x 23 = 184 bytes per page starts at
  // 0x3F98 and has 104 bytes left: 13 lines.
  TEST_ASSERT_EQUAL_UINT16(13, MemoryViewer::linesOnPage(0x3F98, 0x4000, 8, 23));
  // Top of memory.
  TEST_ASSERT_EQUAL_UINT16(2, MemoryViewer::linesOnPage(0xFFE0, 0x10000UL, 16, 33));
  // Nothing configured: nothing to show.
  TEST_ASSERT_EQUAL_UINT16(0, MemoryViewer::linesOnPage(0x4000, 0x4000, 16, 33));
}

void test_position_line() {
  char text[MemoryViewer::POSITION_TEXT_SIZE];
  MemoryViewer::formatPosition(0x0000, 0x3400, 16 * 33, false, text);
  TEST_ASSERT_EQUAL_STRING("0000-020F of 33FF", text);
  MemoryViewer::formatPosition(0x4000, 0x10000UL, 16 * 33, false, text);
  TEST_ASSERT_EQUAL_STRING("4000-420F of FFFF", text);
  // The last page ends where the region ends.
  MemoryViewer::formatPosition(0x3F98, 0x4000, 8 * 23, false, text);
  TEST_ASSERT_EQUAL_STRING("3F98-3FFF of 3FFF", text);
  // On a 21-character panel.
  MemoryViewer::formatPosition(0x3C00, 0x4000, 4 * 3, true, text);
  TEST_ASSERT_EQUAL_STRING("3C00-3C0B/3FFF", text);
}

// ---------------------------------------------------------------------------
// Text
// ---------------------------------------------------------------------------

void test_address_is_four_upper_case_hex_digits_a_colon_and_a_space() {
  char text[MemoryViewer::ADDRESS_TEXT_SIZE];
  MemoryViewer::formatAddress(0x4000, text);
  TEST_ASSERT_EQUAL_STRING("4000: ", text);
  MemoryViewer::formatAddress(0x000A, text);
  TEST_ASSERT_EQUAL_STRING("000A: ", text);
  MemoryViewer::formatAddress(0x3CFF, text);
  TEST_ASSERT_EQUAL_STRING("3CFF: ", text);
  MemoryViewer::formatAddress(0xFFFF, text);
  TEST_ASSERT_EQUAL_STRING("FFFF: ", text);
}

void test_hex_column() {
  const uint8_t bytes[8] = {0x00, 0x0A, 0x3E, 0xFF, 0x20, 0x41, 0x7F, 0x80};
  char text[MemoryViewer::HEX_TEXT_SIZE];
  MemoryViewer::formatHex(0x4000, 8, 0x4000, 0x8000, bytes, text);
  TEST_ASSERT_EQUAL_STRING("00 0A 3E FF 20 41 7F 80 ", text);
}

void test_ascii_column_shows_printable_characters_and_dots() {
  const uint8_t bytes[8] = {0x00, 0x1F, 0x20, 'A', 'z', 0x7F, 0x80, 0xFF};
  char text[MemoryViewer::ASCII_TEXT_SIZE];
  MemoryViewer::formatAscii(0x4000, 8, 0x4000, 0x8000, bytes, text);
  // 0x7F is a dot: the console draws nothing for it, which would shorten the
  // column.
  TEST_ASSERT_EQUAL_STRING(" .. Az...", text);
}

void test_addresses_outside_the_region_are_dashes_and_spaces() {
  // A line that starts six bytes before the end of video RAM.
  const uint8_t bytes[8] = {'H', 'E', 'L', 'L', 'O', '!', 0xAA, 0xBB};
  char hex[MemoryViewer::HEX_TEXT_SIZE];
  char ascii[MemoryViewer::ASCII_TEXT_SIZE];
  MemoryViewer::formatHex(0x3FFA, 8, 0x3C00, 0x4000, bytes, hex);
  MemoryViewer::formatAscii(0x3FFA, 8, 0x3C00, 0x4000, bytes, ascii);
  TEST_ASSERT_EQUAL_STRING("48 45 4C 4C 4F 21 -- -- ", hex);
  TEST_ASSERT_EQUAL_STRING(" HELLO!  ", ascii);
}

void test_a_line_that_runs_past_the_top_of_memory_wraps_to_addresses_outside_the_region() {
  // 48 KB, a line starting at 0xFFFC: four bytes of DRAM, then 0x0000-0x0003,
  // which are not DRAM.
  const uint8_t bytes[8] = {1, 2, 3, 4, 5, 6, 7, 8};
  char hex[MemoryViewer::HEX_TEXT_SIZE];
  MemoryViewer::formatHex(0xFFFC, 8, 0x4000, 0x10000UL, bytes, hex);
  TEST_ASSERT_EQUAL_STRING("01 02 03 04 -- -- -- -- ", hex);
}

// The 128x64 panels, and no other panel, take the compact line: four bytes
// with their characters in the 21 columns, the address without its colon.
void test_the_compact_line_is_the_128x64_panels_and_fills_their_width() {
  for (uint8_t i = 0; i < Panels::COUNT; i++) {
    const Panels::Area area = Panels::content(Panels::ALL[i]);
    const MemoryViewer::Layout layout = MemoryViewer::layoutFor(area.width, area.height);
    TEST_ASSERT_EQUAL_MESSAGE(i == Panels::OLED, MemoryViewer::compactLineFits(area.width, layout),
                              Panels::ALL[i].name);
  }
  const Panels::Area oled = Panels::content(Panels::ALL[Panels::OLED]);
  TEST_ASSERT_EQUAL_UINT16(oled.width / 6, MemoryViewer::COMPACT_LINE_CHARS);
}

// The compact line follows the hex and the character column's rules: two
// digits and a space a byte, a dot where the console would draw nothing,
// dashes and spaces outside the region.
void test_the_compact_line_has_the_hex_and_the_characters() {
  char text[MemoryViewer::HEX_TEXT_SIZE];
  const uint8_t ready[4] = {'R', 'E', 'A', 'D'};
  MemoryViewer::formatCompactLine(0x3C00, 0x3C00, 0x4000, ready, text);
  TEST_ASSERT_EQUAL_STRING("3C00 52 45 41 44 READ", text);
  TEST_ASSERT_EQUAL_UINT(MemoryViewer::COMPACT_LINE_CHARS, strlen(text));
  const uint8_t odd[4] = {0x00, 0x7F, 0x20, 'z'};
  MemoryViewer::formatCompactLine(0x4000, 0x4000, 0x8000, odd, text);
  TEST_ASSERT_EQUAL_STRING("4000 00 7F 20 7A .. z", text);
  // Two bytes before the end of video RAM.
  const uint8_t ok[4] = {'O', 'K', 0xAA, 0xBB};
  MemoryViewer::formatCompactLine(0x3FFE, 0x3C00, 0x4000, ok, text);
  TEST_ASSERT_EQUAL_STRING("3FFE 4F 4B -- -- OK  ", text);
  TEST_ASSERT_EQUAL_UINT(MemoryViewer::COMPACT_LINE_CHARS, strlen(text));
}

void test_the_longest_line_fits_its_buffers() {
  uint8_t bytes[MemoryViewer::MAX_BYTES_PER_LINE];
  memset(bytes, 0x41, sizeof(bytes));
  char hex[MemoryViewer::HEX_TEXT_SIZE];
  char ascii[MemoryViewer::ASCII_TEXT_SIZE];
  MemoryViewer::formatHex(0x4000, MemoryViewer::MAX_BYTES_PER_LINE, 0x4000, 0x8000, bytes, hex);
  MemoryViewer::formatAscii(0x4000, MemoryViewer::MAX_BYTES_PER_LINE, 0x4000, 0x8000, bytes, ascii);
  TEST_ASSERT_EQUAL_UINT(MemoryViewer::HEX_TEXT_SIZE - 1, strlen(hex));
  TEST_ASSERT_EQUAL_UINT(MemoryViewer::ASCII_TEXT_SIZE - 1, strlen(ascii));
}

// ---------------------------------------------------------------------------
// The dump to the serial port: sixteen bytes to the line, whatever the display
// ---------------------------------------------------------------------------

void test_a_dump_line_is_the_address_and_its_bytes() {
  const uint8_t bytes[] = {0xF3, 0xAF, 0xC3, 0x74, 0x06, 0xC3, 0x00, 0x40,
                           0xC3, 0x00, 0x40, 0xE1, 0xE9, 0xC3, 0x9F, 0x06};
  char text[MemoryViewer::DUMP_LINE_SIZE];
  MemoryViewer::formatDumpLine(0x0000, 16, bytes, text);
  TEST_ASSERT_EQUAL_STRING("0000: F3 AF C3 74 06 C3 00 40 C3 00 40 E1 E9 C3 9F 06", text);
  // The longest line there is, and it fits its buffer exactly.
  TEST_ASSERT_EQUAL_UINT(MemoryViewer::DUMP_LINE_SIZE - 1, strlen(text));

  // A line that ends with the region is as long as what is left, and has no
  // space at its end either.
  MemoryViewer::formatDumpLine(0x33FC, 4, bytes, text);
  TEST_ASSERT_EQUAL_STRING("33FC: F3 AF C3 74", text);
  MemoryViewer::formatDumpLine(0xFFFF, 1, bytes, text);
  TEST_ASSERT_EQUAL_STRING("FFFF: F3", text);
}

void test_how_many_bytes_a_dump_line_holds() {
  TEST_ASSERT_EQUAL_UINT8(16, MemoryViewer::dumpLineBytes(0x0000, 0x1000));
  TEST_ASSERT_EQUAL_UINT8(16, MemoryViewer::dumpLineBytes(0x0FF0, 0x1000));
  TEST_ASSERT_EQUAL_UINT8(8, MemoryViewer::dumpLineBytes(0x0FF8, 0x1000));
  TEST_ASSERT_EQUAL_UINT8(0, MemoryViewer::dumpLineBytes(0x1000, 0x1000));
  // The top of memory: the end is 0x10000, which a 16-bit address cannot be.
  TEST_ASSERT_EQUAL_UINT8(16, MemoryViewer::dumpLineBytes(0xFFF0, 0x10000UL));
  TEST_ASSERT_EQUAL_UINT8(1, MemoryViewer::dumpLineBytes(0xFFFF, 0x10000UL));
}

void test_the_lines_of_a_dump_cover_the_region_once() {
  const uint32_t regions[][2] = {
      {0x0000, 0x1000},     // a 4 KB ROM
      {0x3000, 0x3400},     // the 1 KB one
      {0x3C00, 0x4000},     // video RAM
      {0x4000, 0x10000UL},  // 48 KB of DRAM, to the top of memory
      {0x4005, 0x4027},     // nothing aligned
  };
  for (uint8_t r = 0; r < sizeof(regions) / sizeof(regions[0]); r++) {
    const uint32_t end = regions[r][1];
    uint32_t address = regions[r][0];
    uint32_t lines = 0;
    while (address < end) {
      const uint8_t count = MemoryViewer::dumpLineBytes((uint16_t)address, end);
      TEST_ASSERT_TRUE(count >= 1 && count <= 16);
      address += count;
      lines++;
    }
    TEST_ASSERT_EQUAL_UINT32(end, address);
    TEST_ASSERT_EQUAL_UINT32((end - regions[r][0] + 15) / 16, lines);
  }
}

// The viewer's dump moves its progress bar on before each 1 KB of the region
// (dumpMemoryToSerial(), MemoryDump.cpp), between two lines: once a KB, the
// first at the start, the bar starting empty and moving on each time - and
// the lines are those of the dump without it.
void test_a_dump_moves_its_bar_on_once_a_kb_between_its_lines() {
  const Region regions[] = {Region::ROM, Region::VIDEO_RAM, Region::DRAM, Region::EI_RAM};
  const uint16_t sizes[] = {4, 16, 32, 48};
  for (uint8_t r = 0; r < sizeof(regions) / sizeof(regions[0]); r++) {
    for (uint8_t s = 0; s < sizeof(sizes) / sizeof(sizes[0]); s++) {
      const uint16_t start = MemoryViewer::regionStart(regions[r]);
      const uint32_t end = MemoryViewer::regionEnd(regions[r], sizes[s]);
      TEST_ASSERT_TRUE(MemoryViewer::dumpPieceStarts(start));
      uint32_t pieces = 0;
      uint8_t percent = 0;
      for (uint32_t address = start; address < end;
           address += MemoryViewer::dumpLineBytes((uint16_t)address, end)) {
        TEST_ASSERT_EQUAL_UINT8(16, MemoryViewer::dumpLineBytes((uint16_t)address, end));
        if (!MemoryViewer::dumpPieceStarts(address)) {
          continue;
        }
        const uint8_t now = MemoryViewer::dumpPercent(start, address, end);
        TEST_ASSERT_TRUE(pieces == 0 ? now == 0 : now > percent);
        TEST_ASSERT_TRUE(now < 100);
        percent = now;
        pieces++;
      }
      TEST_ASSERT_EQUAL_UINT32((end - start) / 1024, pieces);
    }
  }
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_the_three_regions);
  RUN_TEST(test_no_region_reaches_the_expansion_interface_io_block);
  RUN_TEST(test_the_interface_region_is_its_two_banks);
  RUN_TEST(test_dram_ends_where_the_configured_size_says);
  RUN_TEST(test_an_address_is_in_a_region_from_its_start_to_one_before_its_end);
  RUN_TEST(test_layout_for_each_panel_width);
  RUN_TEST(test_a_line_never_exceeds_the_width_of_the_panel);
  RUN_TEST(test_the_widest_panels_show_32_bytes);
  RUN_TEST(test_lines_per_page_leaves_room_for_the_position_line);
  RUN_TEST(test_a_page_fits_the_console_on_every_panel);
  RUN_TEST(test_a_short_panel_gets_the_lines_that_fit_not_a_minimum_of_five);
  RUN_TEST(test_page_up_needs_a_whole_page_above);
  RUN_TEST(test_page_down_never_lands_on_a_page_that_starts_at_the_end);
  RUN_TEST(test_page_down_at_the_top_of_memory_does_not_wrap_to_zero);
  RUN_TEST(test_walking_down_and_up_again_visits_the_same_pages);
  RUN_TEST(test_select_and_left_jump_a_kb_round_the_region);
  RUN_TEST(test_a_jump_from_inside_a_kb_lands_on_a_boundary);
  RUN_TEST(test_a_region_with_nothing_in_it_does_not_jump);
  RUN_TEST(test_only_lines_inside_the_region_are_shown);
  RUN_TEST(test_position_line);
  RUN_TEST(test_address_is_four_upper_case_hex_digits_a_colon_and_a_space);
  RUN_TEST(test_hex_column);
  RUN_TEST(test_ascii_column_shows_printable_characters_and_dots);
  RUN_TEST(test_addresses_outside_the_region_are_dashes_and_spaces);
  RUN_TEST(test_a_line_that_runs_past_the_top_of_memory_wraps_to_addresses_outside_the_region);
  RUN_TEST(test_the_compact_line_is_the_128x64_panels_and_fills_their_width);
  RUN_TEST(test_the_compact_line_has_the_hex_and_the_characters);
  RUN_TEST(test_the_longest_line_fits_its_buffers);
  RUN_TEST(test_a_dump_line_is_the_address_and_its_bytes);
  RUN_TEST(test_how_many_bytes_a_dump_line_holds);
  RUN_TEST(test_the_lines_of_a_dump_cover_the_region_once);
  RUN_TEST(test_a_dump_moves_its_bar_on_once_a_kb_between_its_lines);
  return UNITY_END();
}
