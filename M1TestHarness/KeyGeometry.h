#ifndef KEY_GEOMETRY_H
#define KEY_GEOMETRY_H

// How large the keyboard test draws its two views on a display, the lines
// under them, how a key looks, and what its footer says.
//
// Both are as large as they always were where the content area has room for
// that - a larger display does not get larger keys - and smaller where it
// does not, down to keys that hold one character. The layout itself, which
// key is where, is in KeyboardLayout.h.
//
// No Arduino dependency: the host tests in test/test_key_geometry run this.

#include <stdint.h>

#include "./DisplayBasics.h"
#include "./KeyTestState.h"

namespace KeyGeometry {

// A character of the size-1 font.
const uint8_t GLYPH_WIDTH = DisplayBasics::FONT_WIDTH;
const uint8_t GLYPH_HEIGHT = DisplayBasics::FONT_HEIGHT;

// ---------------------------------------------------------------------------
// The keyboard as it is laid out on the machine
// ---------------------------------------------------------------------------

struct Drawing {
  uint8_t pitchX;  // from the left edge of a key to that of the next
  uint8_t pitchY;  // from the top of a row to that of the next
  uint8_t keyWidth;
  uint8_t keyHeight;
  uint8_t labelChars;  // how many characters of a label a key holds
  bool border;         // whether a key has room for a frame around its label
  uint16_t width;      // of the whole drawing
  uint16_t height;
};

// The widest row, in eighths of a key pitch: the number row, which starts
// nine eighths in and has thirteen keys (KeyboardLayout::DRAWN_ROWS).
const uint8_t WIDEST_ROW_EIGHTHS = 9 + 13 * 8;
const uint8_t ROWS = 5;

// The sizes drawn where there is room.
const uint8_t FULL_PITCH_X = 22;
const uint8_t FULL_PITCH_Y = 25;

// Under a view the tester writes up to three lines: how many keys have been
// pressed, and two of a note on keys closed at entry - or, without the bus,
// why no key is read. The first is STATUS_GAP under the view, each one
// STATUS_LINE below the one before; a line is a character high.
const uint8_t STATUS_GAP = 4;
const uint8_t STATUS_LINE = 10;
const uint8_t STATUS_LINES = 3;
const uint8_t STATUS_HEIGHT = STATUS_GAP + STATUS_LINES * STATUS_LINE;
// The least pitch of the rows that the status lines take their room from.
const uint8_t STATUS_PITCH_LEAST = 14;

// Where a view `viewHeight` high begins, in pixels below the top of the
// content area: centred together with its status lines, or at the top where
// the two do not fit.
inline uint16_t viewTop(uint16_t viewHeight, uint16_t contentHeight) {
  const uint16_t box = (uint16_t)(viewHeight + STATUS_HEIGHT);
  return contentHeight > box ? (uint16_t)((contentHeight - box) / 2) : 0;
}

// How many of the status lines fit under such a view: 0 to STATUS_LINES.
inline uint8_t statusLineCount(uint16_t viewHeight, uint16_t contentHeight) {
  const uint16_t first = (uint16_t)(viewTop(viewHeight, contentHeight) + viewHeight + STATUS_GAP);
  uint8_t lines = 0;
  while (lines < STATUS_LINES &&
         (uint16_t)(first + lines * STATUS_LINE + GLYPH_HEIGHT) <= contentHeight) {
    lines++;
  }
  return lines;
}

// Whether the two lines that say why no key is read fit under a view. Where
// they do not, the tester draws them in place of the view.
inline bool refusalFitsUnder(uint16_t viewHeight, uint16_t contentHeight) {
  return statusLineCount(viewHeight, contentHeight) >= 2;
}

inline Drawing drawingFor(uint16_t contentWidth, uint16_t contentHeight) {
  Drawing drawing;

  uint16_t pitchX = (uint16_t)(((uint32_t)contentWidth * 8) / WIDEST_ROW_EIGHTHS);
  if (pitchX > FULL_PITCH_X) {
    pitchX = FULL_PITCH_X;
  }
  if (pitchX < GLYPH_WIDTH + 1) {
    pitchX = GLYPH_WIDTH + 1;  // a character and a gap: nothing smaller is a key
  }
  // The status lines take their room from the rows where rows of
  // STATUS_PITCH_LEAST or more are left: sized to the whole area, the keys
  // of the 160 x 128 and 320 x 170 panels left the lines none.
  uint16_t rowsHeight = contentHeight;
  if (contentHeight >= STATUS_HEIGHT &&
      (contentHeight - STATUS_HEIGHT) / ROWS >= STATUS_PITCH_LEAST) {
    rowsHeight = (uint16_t)(contentHeight - STATUS_HEIGHT);
  }
  uint16_t pitchY = rowsHeight / ROWS;
  if (pitchY > FULL_PITCH_Y) {
    pitchY = FULL_PITCH_Y;
  }
  if (pitchY < GLYPH_HEIGHT + 1) {
    pitchY = GLYPH_HEIGHT + 1;
  }
  drawing.pitchX = (uint8_t)pitchX;
  drawing.pitchY = (uint8_t)pitchY;

  // Between keys: two pixels at full size, one below it.
  const uint8_t gapX = pitchX >= 20 ? 2 : 1;
  drawing.keyWidth = (uint8_t)(pitchX - gapX);

  // Between rows: 7 of 25 pixels at full size and in that proportion below
  // it, but never so much that a character no longer fits the key.
  uint8_t gapY = (uint8_t)((pitchY * 7) / FULL_PITCH_Y);
  if (gapY < 1) {
    gapY = 1;
  }
  if (pitchY - gapY < GLYPH_HEIGHT) {
    gapY = (uint8_t)(pitchY - GLYPH_HEIGHT);
  }
  drawing.keyHeight = (uint8_t)(pitchY - gapY);

  // A label is drawn with a pixel free at its left: 3 characters at full
  // size, where the longest labels have three.
  drawing.labelChars = (uint8_t)((drawing.keyWidth - 1) / GLYPH_WIDTH);
  if (drawing.labelChars < 1) {
    drawing.labelChars = 1;
  }
  if (drawing.labelChars > 3) {
    drawing.labelChars = 3;
  }
  drawing.border = drawing.keyHeight >= GLYPH_HEIGHT + 2 && drawing.keyWidth >= GLYPH_WIDTH + 3;

  drawing.width = (uint16_t)(((uint32_t)WIDEST_ROW_EIGHTHS * pitchX) / 8 - gapX);
  drawing.height = (uint16_t)((ROWS - 1) * pitchY + drawing.keyHeight);
  return drawing;
}

// Where a row begins, in pixels from the left edge of the drawing. A row is
// set in by a number of eighths of a key pitch (KeyboardLayout::DrawnRow).
inline uint16_t rowOffset(const Drawing& drawing, uint8_t offsetEighths) {
  return (uint16_t)(((uint16_t)offsetEighths * drawing.pitchX) / 8);
}

// The space bar: five and a half keys wide.
inline uint16_t spaceBarWidth(const Drawing& drawing) {
  return (uint16_t)((11 * (uint16_t)drawing.pitchX) / 2 - (drawing.pitchX - drawing.keyWidth));
}

// ---------------------------------------------------------------------------
// The key matrix as a grid of eight rows and eight columns
// ---------------------------------------------------------------------------

struct Grid {
  bool fits;  // false: this display cannot show the grid
  uint8_t cellWidth;
  uint8_t cellHeight;
  uint8_t header;  // room left of and above the cells for their numbers
  uint8_t labelChars;
  uint16_t width;  // of the whole grid, numbers included
  uint16_t height;
};

const uint8_t FULL_CELL_WIDTH = 30;
const uint8_t FULL_CELL_HEIGHT = 15;
const uint8_t FULL_HEADER = 18;

inline Grid gridFor(uint16_t contentWidth, uint16_t contentHeight) {
  Grid grid;
  grid.header = FULL_HEADER;
  // Where the full header leaves no room for eight rows, the numbers stand
  // close to the cells.
  if (contentHeight < (uint16_t)(FULL_HEADER + 8 * (GLYPH_HEIGHT + 1))) {
    grid.header = GLYPH_HEIGHT + 1;
  }

  uint16_t cellWidth = contentWidth > grid.header ? (contentWidth - grid.header) / 8 : 0;
  if (cellWidth > FULL_CELL_WIDTH) {
    cellWidth = FULL_CELL_WIDTH;
  }
  uint16_t cellHeight = contentHeight > grid.header ? (contentHeight - grid.header) / 8 : 0;
  if (cellHeight > FULL_CELL_HEIGHT) {
    cellHeight = FULL_CELL_HEIGHT;
  }
  grid.cellWidth = (uint8_t)cellWidth;
  grid.cellHeight = (uint8_t)cellHeight;

  // A cell is drawn one pixel smaller than its pitch and with a frame.
  grid.fits = cellHeight >= GLYPH_HEIGHT + 1 && cellWidth >= GLYPH_WIDTH + 3;
  grid.labelChars = cellWidth >= 3 ? (uint8_t)((cellWidth - 3) / GLYPH_WIDTH) : 0;
  if (grid.labelChars > 3) {
    grid.labelChars = 3;
  }
  grid.width = (uint16_t)(grid.header + 8 * cellWidth);
  grid.height = (uint16_t)(grid.header + 8 * cellHeight);
  return grid;
}

// Whether the grid names its rows and columns by the lines they are read on,
// "A3" beside a row and "D5" above a column, as the Done page does: where
// the full header leaves them room. In the compact header the numbers alone,
// close to the cells.
inline bool namesLines(const Grid& grid) {
  return grid.header == FULL_HEADER;
}

// ---------------------------------------------------------------------------
// How a key looks
// ---------------------------------------------------------------------------

// A key's colours (RGB565): dark red until it has been pressed, dark green
// after, white for as long as it is held, yellow while it has been closed
// since the test began.
const uint16_t KEY_UNTESTED = 0x8000;
const uint16_t KEY_TESTED = 0x0320;
const uint16_t KEY_DOWN = 0xFFFF;
const uint16_t KEY_CLOSED_AT_ENTRY = 0xFFE0;
const uint16_t KEY_BLACK = 0x0000;
const uint16_t KEY_WHITE = 0xFFFF;

// A key as it is drawn: a filled rectangle, its label in the middle, and a
// line across it, label and line in `ink`.
struct Face {
  uint16_t fill;
  uint16_t ink;
  bool label;   // the label is drawn
  bool struck;  // the line across is drawn
};

// The face of a key with this look. A colour panel tells the four looks
// apart by the fill. A monochrome one (M1Shield.isMonochrome()) lights a
// pixel from a low luminance up - the dark green of a pressed key with it,
// but not the dark red of one not pressed yet - and gets shapes instead: an
// empty key has not been pressed, a filled one has, a filled one without its
// label is down right now, and a struck-through one was closed when the test
// began. Comparisons, not a switch, which could become tables in RAM.
inline Face faceOf(KeyTest::Look look, bool monochrome) {
  Face face = {monochrome ? KEY_BLACK : KEY_UNTESTED, KEY_WHITE, true, false};
  if (look == KeyTest::Look::TESTED) {
    face.fill = monochrome ? KEY_WHITE : KEY_TESTED;
    face.ink = monochrome ? KEY_BLACK : KEY_WHITE;
  } else if (look == KeyTest::Look::DOWN) {
    face.fill = KEY_DOWN;
    face.ink = KEY_BLACK;
    face.label = !monochrome;
  } else if (look == KeyTest::Look::CLOSED_AT_ENTRY) {
    face.fill = monochrome ? KEY_BLACK : KEY_CLOSED_AT_ENTRY;
    face.ink = monochrome ? KEY_WHITE : KEY_BLACK;
    face.struck = monochrome;
  }
  return face;
}

// ---------------------------------------------------------------------------
// The footer
// ---------------------------------------------------------------------------

// The hints the footer shows after M:Back, as bits, in this order: LT:Stop
// during the hands-off watch; RT:Reset, DN:View and SEL:Done on the keys;
// UP/DN:View without the bus; SEL:Tick and RT:Record on the Done page; and
// LT:Watch on the keys, a fifth hint, where the panel shows one
// (Notices::hintsShown()).
const uint8_t HINT_RESET = 0x01;
const uint8_t HINT_VIEW = 0x02;
const uint8_t HINT_DONE = 0x04;
const uint8_t HINT_VIEWS = 0x08;
const uint8_t HINT_TICK = 0x10;
const uint8_t HINT_RECORD = 0x20;
const uint8_t HINT_WATCH = 0x40;
const uint8_t HINT_STOP = 0x80;

// The footer of what is shown: without the bus the views alone; during the
// watch (KeyWatch.h) only its end; the keys, and LEFT's watch where it may
// begin (`canWatch`: the ROM canary agreed); or the Done page with `lines`
// lines, which RIGHT records once a session (`recorded`).
inline uint8_t footerHints(bool busHeld, bool done, uint8_t lines, bool recorded,
                           bool watching = false, bool canWatch = false) {
  if (!busHeld) {
    return HINT_VIEWS;
  }
  if (watching) {
    return HINT_STOP;
  }
  if (!done) {
    return (uint8_t)(HINT_RESET | HINT_VIEW | HINT_DONE | (canWatch ? HINT_WATCH : 0));
  }
  return (uint8_t)((lines != 0 ? HINT_TICK : 0) | (recorded ? 0 : HINT_RECORD));
}

// The line that stands in place of the count during the watch, "Hands off:
// watching 60 s": this many characters, under either view wherever a status
// line is drawn (test/test_key_geometry).
const uint8_t WATCH_LINE_CHARS = 24;

}  // namespace KeyGeometry

#endif  // KEY_GEOMETRY_H
