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
#include <stdio.h>
#include <unity.h>

#include "KeyGeometry.h"
#include "KeyboardLayout.h"
#include "Notices.h"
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

// The face the tester draws on a panel: a 1-bit one, as the panel says
// (M1Shield.isMonochrome()), or a colour one.
KeyGeometry::Face faceFor(KeyTest::Look look, bool mono) {
  return KeyGeometry::faceOf(look, mono);
}

// What a panel shows of a face: its fill, and its label and the line across
// where they are drawn in a colour other than the fill's.
struct Seen {
  uint16_t fill;
  bool label;
  uint16_t labelInk;
  bool line;
};

Seen seenOn(const KeyGeometry::Face& face, bool mono) {
  Seen seen;
  seen.fill = mono ? Panels::onMono(face.fill) : face.fill;
  const uint16_t ink = mono ? Panels::onMono(face.ink) : face.ink;
  seen.label = face.label && ink != seen.fill;
  seen.labelInk = seen.label ? ink : 0;
  seen.line = face.struck && ink != seen.fill;
  return seen;
}

bool looksAlike(const Seen& a, const Seen& b) {
  return a.fill == b.fill && a.label == b.label && a.labelInk == b.labelInk && a.line == b.line;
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

// The Done page names a dead row "Row 3 (A3)" and a column "Col 5 (D5)": the
// grid names them so too, "A0"-"A7" left of the rows and "D0"-"D7" above the
// columns, on every panel that has the grid - two characters, with a pixel
// to spare, in the header beside the cells and in the narrowest cell, 17
// pixels on the 160 x 128 panel. A compact header keeps the bare numbers.
void test_the_grid_names_its_rows_and_columns_by_their_lines() {
  const uint8_t name = 2 * KeyGeometry::GLYPH_WIDTH;
  for (uint8_t i = 0; i < Panels::COUNT; i++) {
    const KeyGeometry::Grid grid = gridOn((Panels::Index)i);
    if (!grid.fits) {
      continue;
    }
    const char* panel = Panels::ALL[i].name;
    TEST_ASSERT_TRUE_MESSAGE(KeyGeometry::namesLines(grid), panel);
    TEST_ASSERT_GREATER_THAN_UINT8_MESSAGE(name, grid.header, panel);
    TEST_ASSERT_GREATER_THAN_UINT8_MESSAGE(name, grid.cellWidth, panel);
    TEST_ASSERT_GREATER_THAN_UINT8_MESSAGE(KeyGeometry::GLYPH_HEIGHT, grid.header, panel);
  }
  TEST_ASSERT_EQUAL_UINT8(17, gridOn(Panels::ST7735).cellWidth);
  // 85 rows: room for eight rows of text, not for the full header too.
  const KeyGeometry::Grid low = KeyGeometry::gridFor(300, 85);
  TEST_ASSERT_TRUE(low.fits);
  TEST_ASSERT_FALSE(KeyGeometry::namesLines(low));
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

// The four looks of a key - not pressed yet, pressed, down now, closed since
// the test began - differ on a colour panel and on a 1-bit one, as each
// shows them. Library 2.2.1 lights a 1-bit pixel from luminance 32, the
// dark green of a pressed key with it and not the dark red: the tester took
// the OLEDs for colour panels, a pressed key came out blank and lit, and a
// key closed at entry looked like one held down - the stuck key the screen
// is there to show.
void test_the_four_looks_of_a_key_differ_on_every_panel() {
  const KeyTest::Look looks[] = {KeyTest::Look::UNTESTED, KeyTest::Look::TESTED,
                                 KeyTest::Look::DOWN, KeyTest::Look::CLOSED_AT_ENTRY};
  for (uint8_t mono = 0; mono < 2; mono++) {
    for (uint8_t a = 0; a < 4; a++) {
      for (uint8_t b = (uint8_t)(a + 1); b < 4; b++) {
        char message[48];
        snprintf(message, sizeof(message), "%s panel, looks %u and %u", mono ? "1-bit" : "colour",
                 a, b);
        TEST_ASSERT_FALSE_MESSAGE(looksAlike(seenOn(faceFor(looks[a], mono != 0), mono != 0),
                                             seenOn(faceFor(looks[b], mono != 0), mono != 0)),
                                  message);
      }
    }
  }
}

// The footer says what the buttons do on the page that is shown. The Done
// page kept the keys' Reset, View and Done, every one of them wrong there:
// SEL ticks a line, RT records - once a session - and MENU goes back to the
// keys. Where no line is left SEL ticks nothing, and once recorded RT
// records nothing more.
void test_the_footer_says_what_the_buttons_do_on_the_page_shown() {
  const uint8_t keys = KeyGeometry::HINT_RESET | KeyGeometry::HINT_VIEW | KeyGeometry::HINT_DONE;
  TEST_ASSERT_EQUAL_HEX8(keys, KeyGeometry::footerHints(true, false, 0, false));
  TEST_ASSERT_EQUAL_HEX8(keys, KeyGeometry::footerHints(true, false, 3, true));
  TEST_ASSERT_EQUAL_HEX8(KeyGeometry::HINT_TICK | KeyGeometry::HINT_RECORD,
                         KeyGeometry::footerHints(true, true, 3, false));
  TEST_ASSERT_EQUAL_HEX8(KeyGeometry::HINT_TICK, KeyGeometry::footerHints(true, true, 3, true));
  TEST_ASSERT_EQUAL_HEX8(KeyGeometry::HINT_RECORD, KeyGeometry::footerHints(true, true, 0, false));
  TEST_ASSERT_EQUAL_HEX8(0, KeyGeometry::footerHints(true, true, 0, true));
  // Without the bus no key is read: no reset, no Done page; the views switch.
  TEST_ASSERT_EQUAL_HEX8(KeyGeometry::HINT_VIEWS, KeyGeometry::footerHints(false, false, 0, false));
}

// LEFT's hands-off watch (KeyWatch.h): offered on the keys where the ROM
// canary agreed, as a fifth hint after the four the keys had; while it runs
// only its end, LT:Stop, beside M:Back - nothing else acts then. Without the
// bus there is no watch.
void test_the_footer_offers_the_watch_and_its_end() {
  const uint8_t keys = KeyGeometry::HINT_RESET | KeyGeometry::HINT_VIEW | KeyGeometry::HINT_DONE;
  TEST_ASSERT_EQUAL_HEX8(keys | KeyGeometry::HINT_WATCH,
                         KeyGeometry::footerHints(true, false, 0, false, false, true));
  TEST_ASSERT_EQUAL_HEX8(keys, KeyGeometry::footerHints(true, false, 0, false, false, false));
  TEST_ASSERT_EQUAL_HEX8(KeyGeometry::HINT_STOP,
                         KeyGeometry::footerHints(true, false, 0, false, true, true));
  TEST_ASSERT_EQUAL_HEX8(KeyGeometry::HINT_VIEWS,
                         KeyGeometry::footerHints(false, false, 0, false, false, true));
  // The Done page has no watch to offer.
  TEST_ASSERT_EQUAL_HEX8(KeyGeometry::HINT_TICK | KeyGeometry::HINT_RECORD,
                         KeyGeometry::footerHints(true, true, 3, false, false, true));
  // The fifth hint is shown where a footer has room for one: 320 pixels.
  TEST_ASSERT_EQUAL_UINT8(5, Notices::hintsShown(5, 320, false));
  TEST_ASSERT_EQUAL_UINT8(4, Notices::hintsShown(5, 240, false));
}

// During the watch "Hands off: watching 60 s" stands where the count was:
// under either view, it fits the content area wherever a status line is
// drawn, as the lines on keys closed at entry (23 characters) do.
void test_the_watch_line_fits_where_the_count_is_drawn() {
  for (uint8_t i = 0; i < Panels::COUNT; i++) {
    const Panels::Area area = areaOf((Panels::Index)i);
    const char* name = Panels::ALL[i].name;
    const KeyGeometry::Drawing drawing = drawingOn((Panels::Index)i);
    const KeyGeometry::Grid grid = gridOn((Panels::Index)i);
    const uint16_t widths[2] = {drawing.width, grid.width};
    const uint16_t heights[2] = {drawing.height, grid.height};
    for (uint8_t view = 0; view < 2; view++) {
      if ((view == 1 && !grid.fits) ||
          KeyGeometry::statusLineCount(heights[view], area.height) == 0) {
        continue;
      }
      const uint16_t left = area.width > widths[view] ? (area.width - widths[view]) / 2 : 0;
      TEST_ASSERT_LESS_OR_EQUAL_UINT16_MESSAGE(
          area.width, left + KeyGeometry::WATCH_LINE_CHARS * KeyGeometry::GLYPH_WIDTH, name);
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
  RUN_TEST(test_the_grid_names_its_rows_and_columns_by_their_lines);
  RUN_TEST(test_the_status_lines_fit_under_the_keys);
  RUN_TEST(test_the_low_panels_make_room_for_the_status_lines);
  RUN_TEST(test_a_refusal_that_does_not_fit_under_a_view_takes_its_place);
  RUN_TEST(test_the_four_looks_of_a_key_differ_on_every_panel);
  RUN_TEST(test_the_footer_says_what_the_buttons_do_on_the_page_shown);
  RUN_TEST(test_the_footer_offers_the_watch_and_its_end);
  RUN_TEST(test_the_watch_line_fits_where_the_count_is_drawn);
  return UNITY_END();
}
