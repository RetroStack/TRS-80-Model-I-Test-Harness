#ifndef SCOPE_BAR_H
#define SCOPE_BAR_H

// The oscilloscope's soft-key bar: a row of cells along the bottom of the
// screen, as on an oscilloscope, one of them highlighted. LEFT and RIGHT
// walk along it; SELECT acts on the highlighted cell or opens its pop-up, a
// framed list of the cell's options above the bar.
//
// Here: how many cells fit a panel, which of them are shown, where each is
// drawn, which one the highlight moves to, and where a pop-up goes, in
// pixels. The screen draws (SignalOscilloscope). Pure arithmetic without an
// Arduino dependency, for the host tests in test/test_scope_bar.

#include <stdint.h>

#include "./DisplayBasics.h"

namespace ScopeBar {

// The bar's text is size 1: characters 6 pixels wide and 8 high.
const uint8_t GLYPH_WIDTH = DisplayBasics::FONT_WIDTH;
const uint8_t GLYPH_HEIGHT = DisplayBasics::FONT_HEIGHT;

// A cell holds its label and its value in 11 characters, "Addr Multi1",
// and a space before the next.
const uint8_t CELL_CHARS = 12;
const uint16_t CELL_WIDTH = (uint16_t)CELL_CHARS * GLYPH_WIDTH;

// The marks at either end, "<" and ">", that say there are more cells that
// way. Their room is kept whether they are drawn or not.
const uint8_t MARK_WIDTH = GLYPH_WIDTH;

// How many cells a bar this wide shows: as many whole cells as fit between
// the marks, at least one, and not more than there are.
// Not inlined: two callers.
__attribute__((noinline)) inline uint8_t cellsShown(uint16_t width, uint8_t count) {
  const uint16_t room = width > 2 * MARK_WIDTH ? (uint16_t)(width - 2 * MARK_WIDTH) : 0;
  uint16_t shown = (uint16_t)(room / CELL_WIDTH);
  if (shown < 1) {
    shown = 1;
  }
  if (shown > count) {
    shown = count;
  }
  return (uint8_t)shown;
}

// The width each shown cell takes: the room between the marks, shared
// among them, so that the cells fill the bar.
inline uint16_t cellWidth(uint16_t width, uint8_t shown) {
  const uint16_t room = width > 2 * MARK_WIDTH ? (uint16_t)(width - 2 * MARK_WIDTH) : width;
  return shown > 0 ? (uint16_t)(room / shown) : room;
}

// The characters a cell's text has room for, a space kept at its end.
inline uint8_t cellChars(uint16_t cellWidthPixels) {
  const uint16_t chars = (uint16_t)(cellWidthPixels / GLYPH_WIDTH);
  return chars > 1 ? (uint8_t)(chars - 1) : 1;
}

// The first cell shown, so that the highlighted one is: the window moves no
// further than it has to, and shows no room past the last cell.
// Not inlined: two callers.
__attribute__((noinline)) inline uint8_t firstShown(uint8_t first, uint8_t selected, uint8_t shown,
                                                    uint8_t count) {
  if (count <= shown) {
    return 0;
  }
  if (selected < first) {
    first = selected;
  }
  if (selected >= first + shown) {
    first = (uint8_t)(selected - shown + 1);
  }
  if (first > count - shown) {
    first = (uint8_t)(count - shown);
  }
  return first;
}

// The left edge of a shown cell, behind the left mark.
inline uint16_t cellX(uint16_t left, uint16_t width, uint8_t shown, uint8_t first, uint8_t index) {
  return (uint16_t)(left + MARK_WIDTH + (uint16_t)(index - first) * cellWidth(width, shown));
}

inline bool moreBefore(uint8_t first) {
  return first > 0;
}

inline bool moreAfter(uint8_t first, uint8_t shown, uint8_t count) {
  return first + shown < count;
}

// Whether a cell can be highlighted: its bit in `enabled`.
inline bool isEnabled(uint32_t enabled, uint8_t index) {
  return index < 32 && (enabled & ((uint32_t)1 << index)) != 0;
}

// Where LEFT (backward) or RIGHT (forward) moves the highlight: to the next
// cell in that direction that can be highlighted. Where there is none it
// stays: the bar does not wrap, and its ends are where the marks stop.
inline uint8_t step(uint32_t enabled, uint8_t count, uint8_t from, bool forward) {
  uint8_t index = from;
  while (forward ? index + 1 < count : index > 0) {
    index = forward ? (uint8_t)(index + 1) : (uint8_t)(index - 1);
    if (isEnabled(enabled, index)) {
      return index;
    }
  }
  return from;
}

// The cell to highlight when the one that was can no longer be - TEST*
// let go greys most of them out: the nearest one before it that can, else
// the nearest after it, else the first.
inline uint8_t settle(uint32_t enabled, uint8_t count, uint8_t at) {
  if (at >= count) {
    at = (uint8_t)(count - 1);
  }
  if (isEnabled(enabled, at)) {
    return at;
  }
  const uint8_t before = step(enabled, count, at, false);
  if (before != at) {
    return before;
  }
  const uint8_t after = step(enabled, count, at, true);
  return after != at ? after : 0;
}

// Whether the screen draws the bar now, as its loop() asks: when the bar is
// stale and no notification shows. The library draws one in the bar's band
// on every panel - the footer, or on a panel without one the band at the
// bottom of the content area - and the bar would paint over it. It stays
// stale, and is drawn when the notification goes
// (SignalOscilloscope::_drawFooter(), _restoreOverlayContent()).
inline bool drawnNow(bool stale, bool notified) {
  return stale && !notified;
}

// ---------------------------------------------------------------------------
// The pop-up: a framed list of options in the content area just above the
// bar, its left edge under the highlighted cell's, moved left where it
// would run past the right edge.
// ---------------------------------------------------------------------------

const uint8_t ROW_HEIGHT = 10;  // a line of text with a pixel above and below
const uint8_t FRAME = 1;        // the frame's width
const uint8_t PADDING = 2;      // between the frame and the rows

struct Box {
  uint16_t x;
  uint16_t y;
  uint16_t width;
  uint16_t height;
  uint8_t rows;  // the options it shows at a time
};

// A pop-up of `options` options whose longest name has `longest`
// characters, in the area from (left, top), `width` wide, down to `bottom`
// (exclusive), the top of the bar. A row has room for a mark that says
// which option the setting is at, a space and the name.
inline Box popUp(uint16_t left, uint16_t top, uint16_t width, uint16_t bottom, uint16_t anchorX,
                 uint8_t options, uint8_t longest) {
  const uint16_t edges = 2 * (FRAME + PADDING);
  Box box;
  box.width = (uint16_t)((longest + 2) * GLYPH_WIDTH + edges);
  if (box.width > width) {
    box.width = width;
  }
  const uint16_t room = bottom > top ? (uint16_t)(bottom - top) : 0;
  uint16_t rows = room > edges ? (uint16_t)((room - edges) / ROW_HEIGHT) : 0;
  if (rows > options) {
    rows = options;
  }
  if (rows < 1) {
    rows = 1;
  }
  box.rows = (uint8_t)rows;
  box.height = (uint16_t)(rows * ROW_HEIGHT + edges);
  box.y = bottom > box.height ? (uint16_t)(bottom - box.height) : 0;
  if (box.y < top) {
    box.y = top;
  }
  box.x = anchorX;
  if (box.x + box.width > left + width) {
    box.x = (uint16_t)(left + width - box.width);
  }
  if (box.x < left) {
    box.x = left;
  }
  return box;
}

// The top of a row of a pop-up, the first one it shows counted as 0.
inline uint16_t rowY(const Box& box, uint8_t row) {
  return (uint16_t)(box.y + FRAME + PADDING + (uint16_t)row * ROW_HEIGHT);
}

}  // namespace ScopeBar

#endif  // SCOPE_BAR_H
