// The view of the video mirror (M1TestHarness/MirrorView.h): how much of the
// Model I's 64 x 16 screen a display shows, and where the buttons can move
// that view.
#include <stdint.h>
#include <unity.h>

#include "MirrorView.h"

void setUp() {}
void tearDown() {}

void test_whole_characters_that_fit() {
  // 480 x 320 panel: a content area of about 474 x 250 pixels.
  TEST_ASSERT_EQUAL_UINT8(79, MirrorView::visibleColumns(474));
  TEST_ASSERT_EQUAL_UINT8(20, MirrorView::visibleRows(250));
  // 320 x 240 panel.
  TEST_ASSERT_EQUAL_UINT8(52, MirrorView::visibleColumns(314));
  TEST_ASSERT_EQUAL_UINT8(14, MirrorView::visibleRows(170));
  // A partly visible character does not count.
  TEST_ASSERT_EQUAL_UINT8(1, MirrorView::visibleColumns(11));
  TEST_ASSERT_EQUAL_UINT8(0, MirrorView::visibleRows(11));
}

void test_one_press_moves_far_on_a_large_display_and_less_on_a_small_one() {
  TEST_ASSERT_EQUAL_UINT8(15, MirrorView::columnStep(52));
  TEST_ASSERT_EQUAL_UINT8(15, MirrorView::columnStep(30));
  TEST_ASSERT_EQUAL_UINT8(10, MirrorView::columnStep(29));
  TEST_ASSERT_EQUAL_UINT8(10, MirrorView::rowStep(14));
  TEST_ASSERT_EQUAL_UINT8(10, MirrorView::rowStep(12));
  TEST_ASSERT_EQUAL_UINT8(3, MirrorView::rowStep(11));
}

void test_the_last_column_can_be_scrolled_into_view() {
  for (uint8_t visible = 1; visible <= 64; visible++) {
    const uint8_t maxOffset = MirrorView::maxColumnOffset(visible);
    // With the largest offset the view ends exactly at column 63.
    TEST_ASSERT_EQUAL_UINT8(MirrorView::COLUMNS, (uint8_t)(maxOffset + visible));
  }
  // A display wider than the screen does not scroll.
  TEST_ASSERT_EQUAL_UINT8(0, MirrorView::maxColumnOffset(79));
}

void test_the_bottom_row_can_be_scrolled_into_view() {
  // The vertical range used to end one row early: with 14 of 16 rows visible
  // the view could move down by one row, and row 15 was never shown.
  for (uint8_t visible = 1; visible <= 16; visible++) {
    const uint8_t maxOffset = MirrorView::maxRowOffset(visible);
    TEST_ASSERT_EQUAL_UINT8(MirrorView::ROWS, (uint8_t)(maxOffset + visible));
  }
  TEST_ASSERT_EQUAL_UINT8(2, MirrorView::maxRowOffset(14));
  // A display taller than the screen does not scroll.
  TEST_ASSERT_EQUAL_UINT8(0, MirrorView::maxRowOffset(20));
}

void test_a_box_is_centred_in_its_area() {
  // "Reading VRAM..." at text size 2 is 180 pixels wide.
  TEST_ASSERT_EQUAL_INT16(3 + (474 - 180) / 2, MirrorView::centred(3, 474, 180));
  TEST_ASSERT_EQUAL_INT16(40 + (250 - 16) / 2, MirrorView::centred(40, 250, 16));
  TEST_ASSERT_EQUAL_INT16(0, MirrorView::centred(0, 180, 180));
}

void test_a_box_larger_than_its_area_starts_where_the_area_starts() {
  // In unsigned 16-bit arithmetic 126 - 180 is 65,482, and half of that put
  // the text 32,000 pixels to the right of a 128 pixel display.
  TEST_ASSERT_EQUAL_INT16(1, MirrorView::centred(1, 126, 180));
  TEST_ASSERT_EQUAL_INT16(20, MirrorView::centred(20, 8, 16));
}

void test_a_step_back_stops_at_the_start() {
  TEST_ASSERT_EQUAL_UINT8(5, MirrorView::stepBack(20, 15));
  TEST_ASSERT_EQUAL_UINT8(0, MirrorView::stepBack(15, 15));
  TEST_ASSERT_EQUAL_UINT8(0, MirrorView::stepBack(7, 15));
  TEST_ASSERT_EQUAL_UINT8(0, MirrorView::stepBack(0, 15));
}

void test_a_step_forward_stops_at_the_largest_offset() {
  TEST_ASSERT_EQUAL_UINT8(10, MirrorView::stepForward(0, 10, 12));
  TEST_ASSERT_EQUAL_UINT8(12, MirrorView::stepForward(10, 10, 12));
  TEST_ASSERT_EQUAL_UINT8(12, MirrorView::stepForward(12, 10, 12));
  // A range shorter than one step is still reached.
  TEST_ASSERT_EQUAL_UINT8(4, MirrorView::stepForward(0, 10, 4));
  // Nothing to scroll.
  TEST_ASSERT_EQUAL_UINT8(0, MirrorView::stepForward(0, 10, 0));
  // No wrap of the 8-bit sum.
  TEST_ASSERT_EQUAL_UINT8(250, MirrorView::stepForward(250, 15, 250));
}

void test_stepping_forward_and_back_stays_in_range() {
  for (uint8_t visible = 1; visible <= 64; visible++) {
    const uint8_t step = MirrorView::columnStep(visible);
    const uint8_t maxOffset = MirrorView::maxColumnOffset(visible);
    uint8_t offset = 0;
    for (uint8_t i = 0; i < 10; i++) {
      offset = MirrorView::stepForward(offset, step, maxOffset);
      TEST_ASSERT_TRUE(offset <= maxOffset);
    }
    TEST_ASSERT_EQUAL_UINT8(maxOffset, offset);
    for (uint8_t i = 0; i < 10; i++) {
      offset = MirrorView::stepBack(offset, step);
    }
    TEST_ASSERT_EQUAL_UINT8(0, offset);
  }
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_whole_characters_that_fit);
  RUN_TEST(test_one_press_moves_far_on_a_large_display_and_less_on_a_small_one);
  RUN_TEST(test_the_last_column_can_be_scrolled_into_view);
  RUN_TEST(test_the_bottom_row_can_be_scrolled_into_view);
  RUN_TEST(test_a_box_is_centred_in_its_area);
  RUN_TEST(test_a_box_larger_than_its_area_starts_where_the_area_starts);
  RUN_TEST(test_a_step_back_stops_at_the_start);
  RUN_TEST(test_a_step_forward_stops_at_the_largest_offset);
  RUN_TEST(test_stepping_forward_and_back_stays_in_range);
  return UNITY_END();
}
