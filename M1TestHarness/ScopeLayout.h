#ifndef SCOPE_LAYOUT_H
#define SCOPE_LAYOUT_H

// How the oscilloscope divides its plot among the traces: which traces a
// page shows, how high a trace is, and how much room the labels take.
//
// On a display 240 pixels high or higher this is the layout the screen
// always had: an overview of all 37 traces, then pages of eight with large
// labels. Lower and narrower displays get what fits them.
//
// No Arduino dependency: the host tests in test/test_scope_layout run this.

#include <stdint.h>

namespace ScopeLayout {

// The traces: the bits of Model1.getStateData(), see SignalOscilloscope.
const uint8_t SIGNAL_COUNT = 37;

// The overview shows every trace at once. A trace needs three pixels there:
// HIGH, LOW under it, and an empty row under that (levelRows()).
inline bool hasOverview(uint16_t plotHeight) {
  return plotHeight >= (uint16_t)(SIGNAL_COUNT * 3);
}

// Traces on a page that is not the overview. Eight, which is a bus or half
// of one - or four, where eight labels of the small font do not fit one
// above the other.
inline uint8_t signalsPerPage(uint16_t plotHeight) {
  return plotHeight >= 8 * 9 ? 8 : 4;
}

inline uint8_t pageCount(uint16_t plotHeight) {
  const uint8_t perPage = signalsPerPage(plotHeight);
  const uint8_t pages = (uint8_t)((SIGNAL_COUNT + perPage - 1) / perPage);
  return (uint8_t)(pages + (hasOverview(plotHeight) ? 1 : 0));
}

inline bool isOverview(uint8_t page, uint16_t plotHeight) {
  return page == 0 && hasOverview(plotHeight);
}

// The first trace of a page, and how many it shows.
inline uint8_t firstSignal(uint8_t page, uint16_t plotHeight) {
  if (isOverview(page, plotHeight)) {
    return 0;
  }
  const uint8_t detailPage = (uint8_t)(page - (hasOverview(plotHeight) ? 1 : 0));
  return (uint8_t)(detailPage * signalsPerPage(plotHeight));
}

inline uint8_t signalsOn(uint8_t page, uint16_t plotHeight) {
  if (isOverview(page, plotHeight)) {
    return SIGNAL_COUNT;
  }
  const uint8_t perPage = signalsPerPage(plotHeight);
  const uint8_t left = (uint8_t)(SIGNAL_COUNT - firstSignal(page, plotHeight));
  return left < perPage ? left : perPage;
}

// The height of a trace, and the distance from the top of one to the top of
// the next.
struct Rows {
  uint8_t height;
  uint8_t pitch;
};

inline Rows rows(uint16_t plotHeight, uint8_t signals, bool overview) {
  Rows result;
  if (signals == 0) {
    signals = 1;
  }
  if (overview) {
    // All of the plot, shared out evenly, nothing between the traces.
    result.height = (uint8_t)(plotHeight / signals);
    result.pitch = result.height;
    return result;
  }
  // Two pixels between the traces. A high plot also keeps 20 pixels free,
  // as it always did; a low one cannot spare them.
  const uint16_t spare = plotHeight >= 100 ? 20 : (uint16_t)(2 * (signals - 1));
  const uint16_t height = plotHeight > spare ? (plotHeight - spare) / signals : 1;
  result.height = (uint8_t)(height > 255 - 2 ? 255 - 2 : height);
  result.pitch = (uint8_t)(result.height + 2);
  return result;
}

// Where a trace draws its levels, in rows from its top: HIGH from `highTop`,
// `highRows` high, and LOW on `lowRow`. In the overview, where a trace is 3
// to 11 pixels and nothing lies between two traces, HIGH starts at the top -
// two rows where the trace has four or more, one in three - and LOW is on the
// row above the last, which stays empty to part the trace from the next: a
// change of level is a step. A page of fewer traces has two pixels between
// them, and HIGH a row lower and three high, as it always had.
struct LevelRows {
  uint8_t highTop;
  uint8_t highRows;
  uint8_t lowRow;
};

inline LevelRows levelRows(uint8_t height, bool overview) {
  LevelRows rows;
  rows.highTop = overview ? 0 : 1;
  rows.highRows = overview ? (height >= 4 ? 2 : 1) : 3;
  rows.lowRow = (uint8_t)(height >= 2 ? height - 2 : 0);
  return rows;
}

// The text size of the labels of a page that is not the overview: the large
// font where a row is high enough for it and the display wide enough to
// give 70 pixels to labels.
inline uint8_t labelSize(uint8_t rowPitch, uint16_t contentWidth) {
  return rowPitch >= 18 && contentWidth >= 200 ? 2 : 1;
}

// The same for every page of a display that is not the overview: the last
// page has fewer traces and higher rows, and would otherwise be the one page
// with large labels.
inline uint8_t detailLabelSize(uint16_t plotHeight, uint16_t contentWidth) {
  return labelSize(rows(plotHeight, signalsPerPage(plotHeight), false).pitch, contentWidth);
}

// The width of the label column. The overview sets its labels in three
// columns 23 pixels apart, because 37 labels do not fit one above the other;
// large labels need the same 70 pixels. Small labels in one column need 28:
// four characters, "RAS*", and a margin.
inline uint8_t labelWidth(bool overview, uint8_t labelSize) {
  return overview || labelSize >= 2 ? 70 : 28;
}

}  // namespace ScopeLayout

#endif  // SCOPE_LAYOUT_H
