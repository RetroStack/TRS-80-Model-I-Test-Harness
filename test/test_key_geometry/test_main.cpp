// The size of the keyboard test's two views on a display
// (M1TestHarness/KeyGeometry.h).
//
// Both views were drawn with fixed sizes, 309 x 118 and 258 x 138 pixels,
// whatever the display. On a panel 240 pixels wide the keyboard ran off the
// right edge; on one 170 pixels high the grid ran off the bottom. The sizes
// are derived from the content area: as large as before where that fits,
// smaller where it does not. The content areas are those the pinned library
// lays out on each panel (test/support/Panels.h).
#include <stdint.h>
#include <unity.h>

#include "KeyGeometry.h"
#include "KeyboardLayout.h"
#include "Panels.h"

void setUp() {}
void tearDown() {}

namespace {

// The content area of a panel, as the pinned library lays it out.
Panels::Area areaOf(Panels::Index panel) {
  return Panels::content(Panels::ALL[panel]);
}

KeyGeometry::Drawing drawingOn(Panels::Index panel) {
  const Panels::Area area = areaOf(panel);
  return KeyGeometry::drawingFor(area.width, area.height);
}

KeyGeometry::Grid gridOn(Panels::Index panel) {
  const Panels::Area area = areaOf(panel);
  return KeyGeometry::gridFor(area.width, area.height);
}

}  // namespace

void test_where_there_is_room_the_keyboard_is_the_size_it_always_was() {
  const KeyGeometry::Drawing large = drawingOn(Panels::ST7796);
  const KeyGeometry::Drawing normal = drawingOn(Panels::ST7789_320x240);
  TEST_ASSERT_EQUAL_UINT8(22, normal.pitchX);
  TEST_ASSERT_EQUAL_UINT8(25, normal.pitchY);
  TEST_ASSERT_EQUAL_UINT8(20, normal.keyWidth);
  TEST_ASSERT_EQUAL_UINT8(18, normal.keyHeight);
  TEST_ASSERT_EQUAL_UINT8(3, normal.labelChars);  // "ENT", "CLR", "BRK"
  TEST_ASSERT_TRUE(normal.border);
  // A larger display does not get larger keys.
  TEST_ASSERT_EQUAL_UINT8(normal.pitchX, large.pitchX);
  TEST_ASSERT_EQUAL_UINT8(normal.pitchY, large.pitchY);
  const KeyGeometry::Drawing tall = drawingOn(Panels::HX8357);
  TEST_ASSERT_EQUAL_UINT8(normal.pitchX, tall.pitchX);
  TEST_ASSERT_EQUAL_UINT8(normal.pitchY, tall.pitchY);
}

void test_the_keyboard_fits_every_display() {
  for (uint8_t i = 0; i < Panels::COUNT; i++) {
    const Panels::Area area = areaOf((Panels::Index)i);
    const char* name = Panels::ALL[i].name;
    const KeyGeometry::Drawing drawing = drawingOn((Panels::Index)i);
    TEST_ASSERT_LESS_OR_EQUAL_UINT16_MESSAGE(area.width, drawing.width, name);
    TEST_ASSERT_LESS_OR_EQUAL_UINT16_MESSAGE(area.height, drawing.height, name);

    // Every key of every row is inside the drawing.
    for (uint8_t r = 0; r < KeyboardLayout::DRAWN_ROW_COUNT; r++) {
      const KeyboardLayout::DrawnRow row = KeyboardLayout::drawnRow(r);
      const uint16_t lastKeyWidth = r == 4 ? KeyGeometry::spaceBarWidth(drawing) : drawing.keyWidth;
      const uint16_t right = (uint16_t)(KeyGeometry::rowOffset(drawing, row.offsetEighths) +
                                        (row.count - 1) * drawing.pitchX + lastKeyWidth);
      TEST_ASSERT_LESS_OR_EQUAL_UINT16_MESSAGE(drawing.width, right, name);
    }

    // A key holds at least one character of the 6 x 8 font.
    TEST_ASSERT_GREATER_OR_EQUAL_UINT8_MESSAGE(1, drawing.labelChars, name);
    TEST_ASSERT_GREATER_OR_EQUAL_UINT8_MESSAGE(6 * drawing.labelChars, drawing.keyWidth, name);
    TEST_ASSERT_GREATER_OR_EQUAL_UINT8_MESSAGE(8, drawing.keyHeight, name);
    TEST_ASSERT_LESS_THAN_UINT8_MESSAGE(drawing.pitchX, drawing.keyWidth, name);
  }
}

void test_narrow_displays_get_narrow_keys_with_shorter_labels() {
  const KeyGeometry::Drawing square = drawingOn(Panels::ST7789_240x240);  // 238 wide
  TEST_ASSERT_EQUAL_UINT8(16, square.pitchX);
  TEST_ASSERT_EQUAL_UINT8(2, square.labelChars);
  TEST_ASSERT_TRUE(square.border);

  // 158 pixels: a pitch of 11, keys of 10 that hold one character and a
  // frame around it.
  const KeyGeometry::Drawing st7735 = drawingOn(Panels::ST7735);
  TEST_ASSERT_EQUAL_UINT8(11, st7735.pitchX);
  TEST_ASSERT_EQUAL_UINT8(10, st7735.keyWidth);
  TEST_ASSERT_EQUAL_UINT8(1, st7735.labelChars);
  TEST_ASSERT_TRUE(st7735.border);

  const KeyGeometry::Drawing oled = drawingOn(Panels::OLED);  // 126 x 52
  TEST_ASSERT_EQUAL_UINT8(8, oled.pitchX);
  TEST_ASSERT_EQUAL_UINT8(1, oled.labelChars);
  // Five rows in 52 pixels: no room for a frame around a character.
  TEST_ASSERT_FALSE(oled.border);
}

// 320 x 170: a content area as wide as the 320 x 240 panel's and 114
// pixels high. The keys keep their width and their three characters; the
// rows come closer.
void test_a_low_display_keeps_the_width_of_its_keys() {
  const KeyGeometry::Drawing low = drawingOn(Panels::ST7789_320x170);
  TEST_ASSERT_EQUAL_UINT8(22, low.pitchX);
  TEST_ASSERT_EQUAL_UINT8(20, low.keyWidth);
  TEST_ASSERT_EQUAL_UINT8(3, low.labelChars);
  TEST_ASSERT_TRUE(low.border);
  TEST_ASSERT_LESS_THAN_UINT8(KeyGeometry::FULL_PITCH_Y, low.pitchY);
}

void test_the_rows_are_staggered_as_on_the_machine() {
  const KeyGeometry::Drawing drawing = drawingOn(Panels::ST7789_320x240);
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
  const KeyGeometry::Grid grid = gridOn(Panels::ST7789_320x240);
  TEST_ASSERT_TRUE(grid.fits);
  TEST_ASSERT_EQUAL_UINT8(30, grid.cellWidth);
  TEST_ASSERT_EQUAL_UINT8(15, grid.cellHeight);
  TEST_ASSERT_EQUAL_UINT8(18, grid.header);
  TEST_ASSERT_EQUAL_UINT8(3, grid.labelChars);
}

void test_the_grid_fits_or_says_that_it_does_not() {
  for (uint8_t i = 0; i < Panels::COUNT; i++) {
    const Panels::Area area = areaOf((Panels::Index)i);
    const char* name = Panels::ALL[i].name;
    const KeyGeometry::Grid grid = gridOn((Panels::Index)i);
    // Eight rows of text do not fit the 52 pixels of the 128x64 panels:
    // they have the keyboard view only. Every other panel has the grid.
    TEST_ASSERT_EQUAL_MESSAGE(i != Panels::OLED, grid.fits, name);
    if (!grid.fits) {
      continue;
    }
    TEST_ASSERT_LESS_OR_EQUAL_UINT16_MESSAGE(area.width, grid.width, name);
    TEST_ASSERT_LESS_OR_EQUAL_UINT16_MESSAGE(area.height, grid.height, name);
    TEST_ASSERT_GREATER_OR_EQUAL_UINT8_MESSAGE(9, grid.cellHeight, name);  // a character, a frame
    TEST_ASSERT_GREATER_OR_EQUAL_UINT8_MESSAGE(1, grid.labelChars, name);
  }
}

// Under the keys go three lines: how many keys have been pressed, and the
// note on keys closed at entry - or, without the bus, why no key is read.
// Sized to the whole content area, the keys left no room for them on the
// 160 x 128 and the 320 x 170 panels (109 and 104 pixels high, under 116 and
// 114): the count and the note never showed there. Every panel but the
// 128x64 has all three now.
void test_the_status_lines_fit_under_the_keys() {
  for (uint8_t i = 0; i < Panels::COUNT; i++) {
    const Panels::Area area = areaOf((Panels::Index)i);
    const KeyGeometry::Drawing drawing = drawingOn((Panels::Index)i);
    const uint8_t expected = i == Panels::OLED ? 0 : KeyGeometry::STATUS_LINES;
    TEST_ASSERT_EQUAL_UINT8_MESSAGE(
        expected, KeyGeometry::statusLineCount(drawing.height, area.height), Panels::ALL[i].name);
    if (i != Panels::OLED) {
      TEST_ASSERT_LESS_OR_EQUAL_UINT16_MESSAGE(
          area.height, drawing.height + KeyGeometry::STATUS_HEIGHT, Panels::ALL[i].name);
    }
  }
}

// The keys of those two panels give the status lines their room: rows of
// 16 pixels, keys 12 high, 76 + 34 pixels. The others keep their keys: rows
// of 25 where there was room for the lines already, and the 128x64's, which
// would be too small to read with the lines under them.
void test_the_low_panels_make_room_for_the_status_lines() {
  const Panels::Index low[] = {Panels::ST7735, Panels::ST7789_320x170};
  for (uint8_t i = 0; i < 2; i++) {
    const KeyGeometry::Drawing drawing = drawingOn(low[i]);
    const char* name = Panels::ALL[low[i]].name;
    TEST_ASSERT_EQUAL_UINT8_MESSAGE(16, drawing.pitchY, name);
    TEST_ASSERT_EQUAL_UINT8_MESSAGE(12, drawing.keyHeight, name);
    TEST_ASSERT_EQUAL_UINT16_MESSAGE(76, drawing.height, name);
    TEST_ASSERT_TRUE_MESSAGE(drawing.border, name);
  }
  TEST_ASSERT_EQUAL_UINT8(KeyGeometry::FULL_PITCH_Y, drawingOn(Panels::ST7796).pitchY);
  TEST_ASSERT_EQUAL_UINT8(KeyGeometry::FULL_PITCH_Y, drawingOn(Panels::ST7789_240x240).pitchY);
  TEST_ASSERT_EQUAL_UINT8(10, drawingOn(Panels::OLED).pitchY);
}

// Without the bus the two lines that say why no key is read go under the
// view, or where they do not fit there, in its place: the keys on the
// 128x64, the grid on the 160 x 128 and the 320 x 170. A view that showed
// neither looked like a keyboard none of whose keys works.
void test_a_refusal_that_does_not_fit_under_a_view_takes_its_place() {
  for (uint8_t i = 0; i < Panels::COUNT; i++) {
    const Panels::Area area = areaOf((Panels::Index)i);
    const char* name = Panels::ALL[i].name;
    const KeyGeometry::Drawing drawing = drawingOn((Panels::Index)i);
    TEST_ASSERT_EQUAL_MESSAGE(i != Panels::OLED,
                              KeyGeometry::refusalFitsUnder(drawing.height, area.height), name);
    const KeyGeometry::Grid grid = gridOn((Panels::Index)i);
    if (grid.fits) {
      const bool low = i == Panels::ST7735 || i == Panels::ST7789_320x170;
      TEST_ASSERT_EQUAL_MESSAGE(!low, KeyGeometry::refusalFitsUnder(grid.height, area.height),
                                name);
    }
  }
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_where_there_is_room_the_keyboard_is_the_size_it_always_was);
  RUN_TEST(test_the_keyboard_fits_every_display);
  RUN_TEST(test_narrow_displays_get_narrow_keys_with_shorter_labels);
  RUN_TEST(test_a_low_display_keeps_the_width_of_its_keys);
  RUN_TEST(test_the_rows_are_staggered_as_on_the_machine);
  RUN_TEST(test_where_there_is_room_the_grid_is_the_size_it_always_was);
  RUN_TEST(test_the_grid_fits_or_says_that_it_does_not);
  RUN_TEST(test_the_status_lines_fit_under_the_keys);
  RUN_TEST(test_the_low_panels_make_room_for_the_status_lines);
  RUN_TEST(test_a_refusal_that_does_not_fit_under_a_view_takes_its_place);
  return UNITY_END();
}
