// The size of the keyboard test's two views on a display
// (M1TestHarness/KeyGeometry.h).
//
// Both views were drawn with fixed sizes, 309 x 118 and 258 x 138 pixels,
// whatever the display. On a panel 240 pixels wide the keyboard ran off the
// right edge; on one 170 pixels high the grid ran off the bottom. The sizes
// are derived from the content area: as large as before where that fits,
// smaller where it does not.
#include <stdint.h>
#include <unity.h>

#include "KeyGeometry.h"
#include "KeyboardLayout.h"

void setUp() {}
void tearDown() {}

namespace {

// The content areas of the displays the harness supports: width, height.
const uint16_t AREAS[][2] = {
    {478, 253},  // 480 x 320
    {318, 173},  // 320 x 240
    {238, 173},  // 240 x 240
    {318, 103},  // 320 x 170
    {126, 93},   // 128 x 160
    {126, 49},   // 128 x 64
};
const uint8_t AREA_COUNT = sizeof(AREAS) / sizeof(AREAS[0]);

}  // namespace

void test_where_there_is_room_the_keyboard_is_the_size_it_always_was() {
  const KeyGeometry::Drawing large = KeyGeometry::drawingFor(478, 253);
  const KeyGeometry::Drawing normal = KeyGeometry::drawingFor(318, 173);
  TEST_ASSERT_EQUAL_UINT8(22, normal.pitchX);
  TEST_ASSERT_EQUAL_UINT8(25, normal.pitchY);
  TEST_ASSERT_EQUAL_UINT8(20, normal.keyWidth);
  TEST_ASSERT_EQUAL_UINT8(18, normal.keyHeight);
  TEST_ASSERT_EQUAL_UINT8(3, normal.labelChars);  // "ENT", "CLR", "BRK"
  TEST_ASSERT_TRUE(normal.border);
  // A larger display does not get larger keys.
  TEST_ASSERT_EQUAL_UINT8(normal.pitchX, large.pitchX);
  TEST_ASSERT_EQUAL_UINT8(normal.pitchY, large.pitchY);
}

void test_the_keyboard_fits_every_display() {
  for (uint8_t i = 0; i < AREA_COUNT; i++) {
    const KeyGeometry::Drawing drawing = KeyGeometry::drawingFor(AREAS[i][0], AREAS[i][1]);
    TEST_ASSERT_LESS_OR_EQUAL_UINT16(AREAS[i][0], drawing.width);
    TEST_ASSERT_LESS_OR_EQUAL_UINT16(AREAS[i][1], drawing.height);

    // Every key of every row is inside the drawing.
    for (uint8_t r = 0; r < KeyboardLayout::DRAWN_ROW_COUNT; r++) {
      const KeyboardLayout::DrawnRow row = KeyboardLayout::drawnRow(r);
      const uint16_t lastKeyWidth = r == 4 ? KeyGeometry::spaceBarWidth(drawing) : drawing.keyWidth;
      const uint16_t right = (uint16_t)(KeyGeometry::rowOffset(drawing, row.offsetEighths) +
                                        (row.count - 1) * drawing.pitchX + lastKeyWidth);
      TEST_ASSERT_LESS_OR_EQUAL_UINT16(drawing.width, right);
    }

    // A key holds at least one character of the 6 x 8 font.
    TEST_ASSERT_GREATER_OR_EQUAL_UINT8(1, drawing.labelChars);
    TEST_ASSERT_GREATER_OR_EQUAL_UINT8(6 * drawing.labelChars, drawing.keyWidth);
    TEST_ASSERT_GREATER_OR_EQUAL_UINT8(8, drawing.keyHeight);
    TEST_ASSERT_LESS_THAN_UINT8(drawing.pitchX, drawing.keyWidth);
  }
}

void test_narrow_displays_get_narrow_keys_with_shorter_labels() {
  const KeyGeometry::Drawing square = KeyGeometry::drawingFor(238, 173);  // 240 x 240
  TEST_ASSERT_EQUAL_UINT8(16, square.pitchX);
  TEST_ASSERT_EQUAL_UINT8(2, square.labelChars);
  TEST_ASSERT_TRUE(square.border);

  const KeyGeometry::Drawing oled = KeyGeometry::drawingFor(126, 49);  // 128 x 64
  TEST_ASSERT_EQUAL_UINT8(8, oled.pitchX);
  TEST_ASSERT_EQUAL_UINT8(1, oled.labelChars);
  // Five rows in 49 pixels: no room for a frame around a character.
  TEST_ASSERT_FALSE(oled.border);
}

void test_the_rows_are_staggered_as_on_the_machine() {
  const KeyGeometry::Drawing drawing = KeyGeometry::drawingFor(318, 173);
  // The number row starts a little more than a key to the right of the row
  // below it, the two rows under that half a key, the space bar four and a
  // half. In pixels at full size: 24, 0, 11, 11, 99 (drawn by hand before:
  // 25, 0, 10, 10, 100).
  TEST_ASSERT_EQUAL_UINT16(
      24, KeyGeometry::rowOffset(drawing, KeyboardLayout::drawnRow(0).offsetEighths));
  TEST_ASSERT_EQUAL_UINT16(
      0, KeyGeometry::rowOffset(drawing, KeyboardLayout::drawnRow(1).offsetEighths));
  TEST_ASSERT_EQUAL_UINT16(
      11, KeyGeometry::rowOffset(drawing, KeyboardLayout::drawnRow(2).offsetEighths));
  TEST_ASSERT_EQUAL_UINT16(
      11, KeyGeometry::rowOffset(drawing, KeyboardLayout::drawnRow(3).offsetEighths));
  TEST_ASSERT_EQUAL_UINT16(
      99, KeyGeometry::rowOffset(drawing, KeyboardLayout::drawnRow(4).offsetEighths));
  // The space bar is five and a half keys wide.
  TEST_ASSERT_EQUAL_UINT16(119, KeyGeometry::spaceBarWidth(drawing));
}

void test_where_there_is_room_the_grid_is_the_size_it_always_was() {
  const KeyGeometry::Grid grid = KeyGeometry::gridFor(318, 173);
  TEST_ASSERT_TRUE(grid.fits);
  TEST_ASSERT_EQUAL_UINT8(30, grid.cellWidth);
  TEST_ASSERT_EQUAL_UINT8(15, grid.cellHeight);
  TEST_ASSERT_EQUAL_UINT8(18, grid.header);
  TEST_ASSERT_EQUAL_UINT8(3, grid.labelChars);
}

void test_the_grid_fits_or_says_that_it_does_not() {
  for (uint8_t i = 0; i < AREA_COUNT; i++) {
    const KeyGeometry::Grid grid = KeyGeometry::gridFor(AREAS[i][0], AREAS[i][1]);
    if (!grid.fits) {
      continue;
    }
    TEST_ASSERT_LESS_OR_EQUAL_UINT16(AREAS[i][0], grid.width);
    TEST_ASSERT_LESS_OR_EQUAL_UINT16(AREAS[i][1], grid.height);
    TEST_ASSERT_GREATER_OR_EQUAL_UINT8(9, grid.cellHeight);  // a character and its frame
    TEST_ASSERT_GREATER_OR_EQUAL_UINT8(1, grid.labelChars);
  }
  // Eight rows of text do not fit 49 pixels: the smallest panel has the
  // keyboard view only.
  TEST_ASSERT_FALSE(KeyGeometry::gridFor(126, 49).fits);
  TEST_ASSERT_TRUE(KeyGeometry::gridFor(126, 93).fits);
  TEST_ASSERT_TRUE(KeyGeometry::gridFor(318, 103).fits);
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_where_there_is_room_the_keyboard_is_the_size_it_always_was);
  RUN_TEST(test_the_keyboard_fits_every_display);
  RUN_TEST(test_narrow_displays_get_narrow_keys_with_shorter_labels);
  RUN_TEST(test_the_rows_are_staggered_as_on_the_machine);
  RUN_TEST(test_where_there_is_room_the_grid_is_the_size_it_always_was);
  RUN_TEST(test_the_grid_fits_or_says_that_it_does_not);
  return UNITY_END();
}
