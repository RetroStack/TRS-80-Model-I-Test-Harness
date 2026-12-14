#ifndef MIRROR_VIEW_H
#define MIRROR_VIEW_H

// The part of the Model I's 64 x 16 screen that the video mirror shows, and
// how its buttons move that part.
//
// No Arduino dependency: test/test_mirror_view runs this as it is.

#include <stdint.h>

namespace MirrorView {

const uint8_t COLUMNS = 64;  // the Model I's screen, in characters
const uint8_t ROWS = 16;

const uint8_t CELL_WIDTH_PX = 6;    // a character on the display
const uint8_t CELL_HEIGHT_PX = 12;  // eight rows of shape and four of spacing

// How many whole characters the content area shows.
inline uint8_t visibleColumns(uint16_t contentWidth) {
  return (uint8_t)(contentWidth / CELL_WIDTH_PX);
}

inline uint8_t visibleRows(uint16_t contentHeight) {
  return (uint8_t)(contentHeight / CELL_HEIGHT_PX);
}

// How far one press moves the view: far on a display that shows much of the
// screen, less on one that shows little.
inline uint8_t columnStep(uint8_t visibleColumns) {
  return visibleColumns >= 30 ? 15 : 10;
}

inline uint8_t rowStep(uint8_t visibleRows) {
  return visibleRows >= 12 ? 10 : 3;
}

// The largest offset of the view: with it, the last column or row of the
// Model I's screen is the last one shown.
inline uint8_t maxColumnOffset(uint8_t visibleColumns) {
  return COLUMNS > visibleColumns ? (uint8_t)(COLUMNS - visibleColumns) : 0;
}

inline uint8_t maxRowOffset(uint8_t visibleRows) {
  return ROWS > visibleRows ? (uint8_t)(ROWS - visibleRows) : 0;
}

// Whether the content area shows all of the Model I's screen: there is then
// nothing to scroll.
inline bool showsAll(uint16_t contentWidth, uint16_t contentHeight) {
  return visibleColumns(contentWidth) >= COLUMNS && visibleRows(contentHeight) >= ROWS;
}

// 32 characters to the line: the Model I shows every second column of its
// video RAM, the even ones, each as wide as two. 32 such cells take the room
// of 64, so the view, its steps and its bars are the same in both modes.
inline bool isShown(uint8_t column, bool wide) {
  return !wide || (column & 1) == 0;
}

inline uint8_t cellWidth(bool wide) {
  return wide ? (uint8_t)(2 * CELL_WIDTH_PX) : CELL_WIDTH_PX;
}

// Whether the character at `column` and `row` of the Model I's screen is
// drawn with the view at `columnOffset` and `rowOffset`: one the Model I
// shows, whose cell lies at least partly in the content area. A cell partly
// left of it or above it is drawn too, clipped to the area.
inline bool isDrawn(uint8_t column, uint8_t row, bool wide, uint8_t columnOffset, uint8_t rowOffset,
                    uint16_t contentWidth, uint16_t contentHeight) {
  const int16_t x = (int16_t)((column - columnOffset) * CELL_WIDTH_PX);
  const int16_t y = (int16_t)((row - rowOffset) * CELL_HEIGHT_PX);
  return isShown(column, wide) && x >= -(int16_t)cellWidth(wide) && x < (int16_t)contentWidth &&
         y >= -(int16_t)CELL_HEIGHT_PX && y < (int16_t)contentHeight;
}

// The cells a view can draw, as a window that moves with it: from two
// columns left of the view (a wide cell begins one column early and is two
// wide) and one row above it, to the last cell that reaches into the area.
// The mirror of a small panel keeps what it has drawn for these cells only
// (ScreenMirror.h).
constexpr uint8_t windowColumns(uint16_t contentWidth) {
  return (uint8_t)(2 + (contentWidth + CELL_WIDTH_PX - 1) / CELL_WIDTH_PX);
}

constexpr uint8_t windowRows(uint16_t contentHeight) {
  return (uint8_t)(1 + (contentHeight + CELL_HEIGHT_PX - 1) / CELL_HEIGHT_PX);
}

// The place in that window of a character that isDrawn() with the view
// there; below windowColumns(contentWidth) * windowRows(contentHeight).
inline uint16_t windowSlot(uint8_t column, uint8_t row, uint8_t columnOffset, uint8_t rowOffset,
                           uint16_t contentWidth) {
  return (uint16_t)((row - rowOffset + 1) * windowColumns(contentWidth) +
                    (column - columnOffset + 2));
}

// The bar beside the view that shows which part of the Model I's screen it
// is: of a track `trackPx` long that stands for all `total` columns or rows,
// the piece for the `visible` ones from `offset` on. At least two pixels
// long, never outside its track, and at the end of the track when the view
// is at its end.
struct Bar {
  uint16_t start;
  uint16_t length;
};

inline Bar bar(uint16_t trackPx, uint8_t total, uint8_t visible, uint8_t offset) {
  Bar result;
  if (total == 0 || visible >= total) {
    result.start = 0;
    result.length = trackPx;
    return result;
  }
  uint16_t length = (uint16_t)(((uint32_t)trackPx * visible) / total);
  if (length < 2) {
    length = 2;
  }
  if (length > trackPx) {
    length = trackPx;
  }
  uint16_t start = (uint16_t)(((uint32_t)trackPx * offset) / total);
  if ((uint16_t)offset + visible >= total || start + length > trackPx) {
    start = (uint16_t)(trackPx - length);
  }
  result.start = start;
  result.length = length;
  return result;
}

// The bars' colours (RGB565): the bar in the characters' white, on a track of
// dark gray.
const uint16_t BAR_INK = 0xFFFF;
const uint16_t TRACK_INK = 0x4208;

// Whether the track is drawn whole, under the bar. A monochrome panel
// (M1Shield.isMonochrome()) lights a pixel from a low luminance up, the dark
// gray as the white: there the track is left dark but for a pixel at each
// end, and the bar is the one lit line.
inline bool trackDrawnWhole(bool monochrome) {
  return !monochrome;
}

// One step toward the start: never below 0.
inline uint8_t stepBack(uint8_t offset, uint8_t step) {
  return offset >= step ? (uint8_t)(offset - step) : 0;
}

// One step toward the end: never past maxOffset.
inline uint8_t stepForward(uint8_t offset, uint8_t step, uint8_t maxOffset) {
  return (uint16_t)offset + step <= maxOffset ? (uint8_t)(offset + step) : maxOffset;
}

// Where a box of `box` pixels starts when it is centred in an area that
// begins at `start` and is `size` pixels long. A box larger than the area
// starts where the area starts.
inline int16_t centred(uint16_t start, uint16_t size, uint16_t box) {
  return (int16_t)(size > box ? start + (size - box) / 2 : start);
}

// ---------------------------------------------------------------------------
// Loads of video RAM, and a bus that is refused
// ---------------------------------------------------------------------------

// The least time from one attempt to load video RAM to the next, in
// milliseconds: each load is a bus takeover, and this limits their rate.
const uint16_t RELOAD_MS = 500;
// The most, while TEST* does not go LOW when driven: each attempt then drives
// it against what holds it HIGH, and the library logs that it did.
const uint16_t RETRY_MOST_MS = 8000;

// The time from an attempt to the next, after `refused` refused takeovers in
// a row. The first refusal keeps the reload interval: after a TEST* read LOW,
// or a target that is an interface's outward connector, the mirror does not
// take the bus again but looks at the pin, so that it reads as soon as TEST*
// lets go. Each refusal after it - which only a TEST* that stays HIGH gives -
// doubles the time, up to RETRY_MOST_MS.
inline uint16_t retryAfterMs(uint8_t refused) {
  uint16_t interval = RELOAD_MS;
  for (uint8_t i = 1; i < refused && interval < RETRY_MOST_MS; i++) {
    interval = (uint16_t)(interval * 2);
  }
  return interval;
}

// Whether a load is followed by a draw of the whole content area - cleared,
// its bars, every character - rather than of the characters that changed:
// the first load, at which the area is `measured`; and the first that took
// the bus (`loaded`) after the area showed a refusal on blue, nothing having
// been read before it (`wasLoaded`).
inline bool drawsAll(bool measured, bool wasLoaded, bool loaded) {
  return !measured || (loaded && !wasLoaded);
}

// What the title says: the picture is held; it is the last one read, the bus
// having been refused for the next (`refused`, with a picture `loaded`); or
// it follows the Model I.
enum class Title : uint8_t { LIVE, HELD, STALE };

inline Title titleOf(bool held, bool refused, bool loaded) {
  if (held) {
    return Title::HELD;
  }
  return refused && loaded ? Title::STALE : Title::LIVE;
}

}  // namespace MirrorView

#endif  // MIRROR_VIEW_H
