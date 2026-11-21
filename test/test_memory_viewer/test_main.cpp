// The memory viewer's arithmetic and text (M1TestHarness/MemoryViewer.h).
//
// These cases pin down what the three separate viewers did before they
// became one, so that merging them changed nothing on screen: the same
// regions, the same lines per page, the same paging limits and the same text.
#include <stdint.h>
#include <string.h>
#include <unity.h>

#include "MemoryViewer.h"

using MemoryViewer::Region;

void setUp() {}
void tearDown() {}

// ---------------------------------------------------------------------------
// Regions
// ---------------------------------------------------------------------------

void test_the_three_regions() {
  TEST_ASSERT_EQUAL_HEX16(0x0000, MemoryViewer::regionStart(Region::ROM));
  TEST_ASSERT_EQUAL_UINT32(0x3000UL, MemoryViewer::regionEnd(Region::ROM, 16));
  TEST_ASSERT_EQUAL_HEX16(0x3C00, MemoryViewer::regionStart(Region::VIDEO_RAM));
  TEST_ASSERT_EQUAL_UINT32(0x4000UL, MemoryViewer::regionEnd(Region::VIDEO_RAM, 16));
  TEST_ASSERT_EQUAL_HEX16(0x4000, MemoryViewer::regionStart(Region::DRAM));
}

void test_dram_ends_where_the_configured_size_says() {
  TEST_ASSERT_EQUAL_UINT32(0x5000UL, MemoryViewer::regionEnd(Region::DRAM, 4));
  TEST_ASSERT_EQUAL_UINT32(0x8000UL, MemoryViewer::regionEnd(Region::DRAM, 16));
  TEST_ASSERT_EQUAL_UINT32(0x10000UL, MemoryViewer::regionEnd(Region::DRAM, 48));
  // The size of the other regions does not depend on it.
  TEST_ASSERT_EQUAL_UINT32(0x3000UL, MemoryViewer::regionEnd(Region::ROM, 48));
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

void test_lines_per_page_leaves_two_lines_free() {
  TEST_ASSERT_EQUAL_UINT16(33, MemoryViewer::linesPerPage(280));
  TEST_ASSERT_EQUAL_UINT16(23, MemoryViewer::linesPerPage(200));
  TEST_ASSERT_EQUAL_UINT16(10, MemoryViewer::linesPerPage(100));
}

void test_lines_per_page_is_never_fewer_than_five() {
  TEST_ASSERT_EQUAL_UINT16(5, MemoryViewer::linesPerPage(56));  // room for exactly five
  TEST_ASSERT_EQUAL_UINT16(5, MemoryViewer::linesPerPage(40));  // room for three
}

void test_bytes_per_line_for_the_panel_widths() {
  TEST_ASSERT_EQUAL_UINT16(16, MemoryViewer::bytesPerLine(480));  // 80 characters
  TEST_ASSERT_EQUAL_UINT16(8, MemoryViewer::bytesPerLine(320));   // 53 characters
  TEST_ASSERT_EQUAL_UINT16(8, MemoryViewer::bytesPerLine(240));   // 40 characters
  // 39 characters hold "XXXX: " + 8 x 3 + 1 + 8 = 39: the narrowest that fits 8.
  TEST_ASSERT_EQUAL_UINT16(8, MemoryViewer::bytesPerLine(39 * 6));
}

void test_bytes_per_line_is_a_multiple_of_eight_between_8_and_32() {
  TEST_ASSERT_EQUAL_UINT16(8, MemoryViewer::bytesPerLine(128));   // too narrow for 8: still 8
  TEST_ASSERT_EQUAL_UINT16(8, MemoryViewer::bytesPerLine(0));
  TEST_ASSERT_EQUAL_UINT16(24, MemoryViewer::bytesPerLine(103 * 6));  // (103 - 7) / 4 = 24
  TEST_ASSERT_EQUAL_UINT16(32, MemoryViewer::bytesPerLine(135 * 6));  // exactly 32
  TEST_ASSERT_EQUAL_UINT16(32, MemoryViewer::bytesPerLine(2000));     // never more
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

void test_page_down_stops_when_the_next_page_would_pass_the_end() {
  const uint16_t page = 256;
  // Video RAM is four such pages.
  TEST_ASSERT_TRUE(MemoryViewer::canPageDown(0x3C00, 0x4000, page));
  TEST_ASSERT_TRUE(MemoryViewer::canPageDown(0x3E00, 0x4000, page));
  TEST_ASSERT_FALSE(MemoryViewer::canPageDown(0x3F01, 0x4000, page));
}

void test_page_down_is_computed_in_32_bits() {
  // 48 KB: the region ends at 0x10000. In 16 bits that end is 0 and no page
  // could ever be "at or before" it.
  const uint16_t page = 256;
  TEST_ASSERT_TRUE(MemoryViewer::canPageDown(0x4000, 0x10000UL, page));
  TEST_ASSERT_TRUE(MemoryViewer::canPageDown(0xFE00, 0x10000UL, page));
}

// ---------------------------------------------------------------------------
// Text
// ---------------------------------------------------------------------------

void test_address_is_four_lower_case_hex_digits_a_colon_and_a_space() {
  char text[MemoryViewer::ADDRESS_TEXT_SIZE];
  MemoryViewer::formatAddress(0x4000, text);
  TEST_ASSERT_EQUAL_STRING("4000: ", text);
  MemoryViewer::formatAddress(0x000A, text);
  TEST_ASSERT_EQUAL_STRING("000a: ", text);
  MemoryViewer::formatAddress(0x3CFF, text);
  TEST_ASSERT_EQUAL_STRING("3cff: ", text);
  MemoryViewer::formatAddress(0xFFFF, text);
  TEST_ASSERT_EQUAL_STRING("ffff: ", text);
}

void test_hex_column() {
  const uint8_t bytes[8] = {0x00, 0x0A, 0x3E, 0xFF, 0x20, 0x41, 0x7F, 0x80};
  char text[MemoryViewer::HEX_TEXT_SIZE];
  MemoryViewer::formatHex(0x4000, 8, 0x4000, 0x8000, bytes, text);
  TEST_ASSERT_EQUAL_STRING("00 0a 3e ff 20 41 7f 80 ", text);
}

void test_ascii_column_shows_printable_characters_and_dots() {
  const uint8_t bytes[8] = {0x00, 0x1F, 0x20, 'A', 'z', 0x7F, 0x80, 0xFF};
  char text[MemoryViewer::ASCII_TEXT_SIZE];
  MemoryViewer::formatAscii(0x4000, 8, 0x4000, 0x8000, bytes, text);
  TEST_ASSERT_EQUAL_STRING(" .. Az\x7F..", text);
}

void test_addresses_outside_the_region_are_dashes_and_spaces() {
  // A line that starts six bytes before the end of video RAM.
  const uint8_t bytes[8] = {'H', 'E', 'L', 'L', 'O', '!', 0xAA, 0xBB};
  char hex[MemoryViewer::HEX_TEXT_SIZE];
  char ascii[MemoryViewer::ASCII_TEXT_SIZE];
  MemoryViewer::formatHex(0x3FFA, 8, 0x3C00, 0x4000, bytes, hex);
  MemoryViewer::formatAscii(0x3FFA, 8, 0x3C00, 0x4000, bytes, ascii);
  TEST_ASSERT_EQUAL_STRING("48 45 4c 4c 4f 21 -- -- ", hex);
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

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_the_three_regions);
  RUN_TEST(test_dram_ends_where_the_configured_size_says);
  RUN_TEST(test_an_address_is_in_a_region_from_its_start_to_one_before_its_end);
  RUN_TEST(test_lines_per_page_leaves_two_lines_free);
  RUN_TEST(test_lines_per_page_is_never_fewer_than_five);
  RUN_TEST(test_bytes_per_line_for_the_panel_widths);
  RUN_TEST(test_bytes_per_line_is_a_multiple_of_eight_between_8_and_32);
  RUN_TEST(test_page_up_needs_a_whole_page_above);
  RUN_TEST(test_page_down_stops_when_the_next_page_would_pass_the_end);
  RUN_TEST(test_page_down_is_computed_in_32_bits);
  RUN_TEST(test_address_is_four_lower_case_hex_digits_a_colon_and_a_space);
  RUN_TEST(test_hex_column);
  RUN_TEST(test_ascii_column_shows_printable_characters_and_dots);
  RUN_TEST(test_addresses_outside_the_region_are_dashes_and_spaces);
  RUN_TEST(test_a_line_that_runs_past_the_top_of_memory_wraps_to_addresses_outside_the_region);
  RUN_TEST(test_the_longest_line_fits_its_buffers);
  return UNITY_END();
}
