// How the oscilloscope divides its plot among the traces
// (M1TestHarness/ScopeLayout.h).
//
// It has 37 traces. It showed all of them on a first page, whatever the
// height of the display, and eight per page after that with a label column
// of 70 pixels - more than half of a 128-pixel panel. What is shown now
// follows from the size of the plot: the content area the pinned library
// lays out on the panel (test/support/Panels.h), less a margin of two rows
// (SignalOscilloscope::_plotHeight()).
#include <stdint.h>
#include <unity.h>

#include "Panels.h"
#include "ScopeLayout.h"

void setUp() {}
void tearDown() {}

namespace {

uint16_t plotOn(Panels::Index panel) {
  return (uint16_t)(Panels::content(Panels::ALL[panel]).height - 2);
}

uint16_t widthOn(Panels::Index panel) {
  return Panels::content(Panels::ALL[panel]).width;
}

}  // namespace

void test_a_240_pixel_panel_is_laid_out_as_it_always_was() {
  // Content 318 x 170, of which the plot is 168 high.
  const uint16_t plot = plotOn(Panels::ST7789_320x240);
  TEST_ASSERT_EQUAL_UINT16(168, plot);
  TEST_ASSERT_TRUE(ScopeLayout::hasOverview(plot));
  TEST_ASSERT_EQUAL_UINT8(8, ScopeLayout::signalsPerPage(plot));
  TEST_ASSERT_EQUAL_UINT8(6, ScopeLayout::pageCount(plot));  // the overview and five pages of eight

  // The overview: every trace 4 pixels, none between them.
  TEST_ASSERT_TRUE(ScopeLayout::isOverview(0, plot));
  TEST_ASSERT_EQUAL_UINT8(37, ScopeLayout::signalsOn(0, plot));
  const ScopeLayout::Rows overview = ScopeLayout::rows(plot, 37, true);
  TEST_ASSERT_EQUAL_UINT8(4, overview.height);
  TEST_ASSERT_EQUAL_UINT8(4, overview.pitch);

  // A page of eight: 18 pixels each, 20 from one to the next, large labels.
  TEST_ASSERT_FALSE(ScopeLayout::isOverview(1, plot));
  const ScopeLayout::Rows detail = ScopeLayout::rows(plot, 8, false);
  TEST_ASSERT_EQUAL_UINT8(18, detail.height);
  TEST_ASSERT_EQUAL_UINT8(20, detail.pitch);
  TEST_ASSERT_EQUAL_UINT8(2, ScopeLayout::labelSize(detail.pitch, widthOn(Panels::ST7789_320x240)));
  TEST_ASSERT_EQUAL_UINT8(70, ScopeLayout::labelWidth(false, 2));
  TEST_ASSERT_EQUAL_UINT8(70, ScopeLayout::labelWidth(true, 1));

  // The 240 x 240 panel has the same plot.
  TEST_ASSERT_EQUAL_UINT16(plot, plotOn(Panels::ST7789_240x240));
}

void test_the_pages_cover_every_trace_once() {
  for (uint8_t i = 0; i < Panels::COUNT; i++) {
    const uint16_t height = plotOn((Panels::Index)i);
    const char* name = Panels::ALL[i].name;
    uint8_t next = 0;
    for (uint8_t page = 0; page < ScopeLayout::pageCount(height); page++) {
      if (ScopeLayout::isOverview(page, height)) {
        TEST_ASSERT_EQUAL_UINT8_MESSAGE(0, ScopeLayout::firstSignal(page, height), name);
        TEST_ASSERT_EQUAL_UINT8_MESSAGE(ScopeLayout::SIGNAL_COUNT,
                                        ScopeLayout::signalsOn(page, height), name);
        continue;
      }
      TEST_ASSERT_EQUAL_UINT8_MESSAGE(next, ScopeLayout::firstSignal(page, height), name);
      TEST_ASSERT_GREATER_THAN_UINT8_MESSAGE(0, ScopeLayout::signalsOn(page, height), name);
      next = (uint8_t)(next + ScopeLayout::signalsOn(page, height));
    }
    TEST_ASSERT_EQUAL_UINT8_MESSAGE(ScopeLayout::SIGNAL_COUNT, next, name);
  }
}

void test_an_overview_needs_three_pixels_a_trace() {
  // 37 traces need 3 pixels each to be told apart: 111.
  TEST_ASSERT_TRUE(ScopeLayout::hasOverview(111));
  TEST_ASSERT_FALSE(ScopeLayout::hasOverview(110));
}

// 320 x 170 and 160 x 128: plots of 112 and 114 pixels, an overview with
// traces of 3 pixels, then pages of eight.
void test_the_low_colour_panels_have_an_overview_of_3_pixel_traces() {
  const Panels::Index panels[] = {Panels::ST7789_320x170, Panels::ST7735};
  for (uint8_t i = 0; i < sizeof(panels) / sizeof(panels[0]); i++) {
    const uint16_t plot = plotOn(panels[i]);
    const char* name = Panels::ALL[panels[i]].name;
    TEST_ASSERT_TRUE_MESSAGE(ScopeLayout::isOverview(0, plot), name);
    TEST_ASSERT_EQUAL_UINT8_MESSAGE(3, ScopeLayout::rows(plot, 37, true).height, name);
    TEST_ASSERT_EQUAL_UINT8_MESSAGE(8, ScopeLayout::signalsOn(1, plot), name);
    TEST_ASSERT_EQUAL_UINT8_MESSAGE(6, ScopeLayout::pageCount(plot), name);
    TEST_ASSERT_EQUAL_UINT8_MESSAGE(5, ScopeLayout::signalsOn(5, plot), name);  // 37 = 4 x 8 + 5
  }
  TEST_ASSERT_EQUAL_UINT16(112, plotOn(Panels::ST7789_320x170));
  TEST_ASSERT_EQUAL_UINT16(114, plotOn(Panels::ST7735));
}

void test_the_lowest_display_shows_four_traces_to_the_page() {
  // 128 x 64: a plot of 50 pixels, too low for an overview. Eight labels of
  // 8 pixels do not fit.
  const uint16_t plot = plotOn(Panels::OLED);
  TEST_ASSERT_EQUAL_UINT16(50, plot);
  TEST_ASSERT_FALSE(ScopeLayout::isOverview(0, plot));
  TEST_ASSERT_EQUAL_UINT8(4, ScopeLayout::signalsPerPage(plot));
  TEST_ASSERT_EQUAL_UINT8(10, ScopeLayout::pageCount(plot));  // 37 = 9 x 4 + 1
  TEST_ASSERT_EQUAL_UINT8(1, ScopeLayout::signalsOn(9, plot));
  TEST_ASSERT_EQUAL_UINT8(8, ScopeLayout::firstSignal(2, plot));
}

void test_the_rows_of_a_page_fit_the_plot_and_hold_a_label() {
  for (uint8_t i = 0; i < Panels::COUNT; i++) {
    const uint16_t height = plotOn((Panels::Index)i);
    const char* name = Panels::ALL[i].name;
    const uint8_t signals = ScopeLayout::signalsPerPage(height);
    const ScopeLayout::Rows rows = ScopeLayout::rows(height, signals, false);
    // From the top of the first row to the bottom of the last.
    TEST_ASSERT_LESS_OR_EQUAL_UINT16_MESSAGE(height, (signals - 1) * rows.pitch + rows.height,
                                             name);
    // A label of the small font is 8 pixels high.
    TEST_ASSERT_GREATER_OR_EQUAL_UINT8_MESSAGE(8, rows.pitch, name);
    TEST_ASSERT_GREATER_OR_EQUAL_UINT8_MESSAGE(4, rows.height, name);  // a level above a level
  }
}

void test_labels_are_large_only_where_rows_and_width_allow() {
  TEST_ASSERT_EQUAL_UINT8(2, ScopeLayout::labelSize(20, 318));
  // 320 x 170: rows 13 pixels apart on its pages of eight.
  const uint8_t lowPitch = ScopeLayout::rows(plotOn(Panels::ST7789_320x170), 8, false).pitch;
  TEST_ASSERT_EQUAL_UINT8(13, lowPitch);
  TEST_ASSERT_EQUAL_UINT8(1, ScopeLayout::labelSize(lowPitch, 318));
  TEST_ASSERT_EQUAL_UINT8(1, ScopeLayout::labelSize(20, 126));  // a narrow panel keeps its plot
  // Small labels need 28 pixels - four characters and a margin - and leave a
  // 128-pixel panel 96 for the plot.
  TEST_ASSERT_EQUAL_UINT8(28, ScopeLayout::labelWidth(false, 1));
}

void test_every_page_of_a_display_has_the_same_label_size() {
  const uint8_t expected[Panels::COUNT] = {
      2,  // 480 x 320
      2,  // 320 x 480
      2,  // 320 x 240
      2,  // 240 x 240
      1,  // 320 x 170
      1,  // 160 x 128: 158 wide
      1,  // 128 x 64
  };
  for (uint8_t i = 0; i < Panels::COUNT; i++) {
    TEST_ASSERT_EQUAL_UINT8_MESSAGE(
        expected[i],
        ScopeLayout::detailLabelSize(plotOn((Panels::Index)i), widthOn((Panels::Index)i)),
        Panels::ALL[i].name);
  }
  // 320 x 170: the last page has five traces in rows 20 pixels apart, which
  // would hold a large label. The pages of eight do not, and it follows them.
  TEST_ASSERT_EQUAL_UINT8(20, ScopeLayout::rows(plotOn(Panels::ST7789_320x170), 5, false).pitch);
}

// In the overview a trace has no rows between it and the next: HIGH and LOW
// must lie on rows of their own, and its last row stays empty, so that a
// change of level is a step and not a line grown a pixel thicker. Up to 1.7.0
// HIGH took rows 1-2 and LOW row height-2: on the 3- and 4-pixel traces of
// the 320 x 170, 160 x 128, 320 x 240 and 240 x 240 panels the LOW pixel lay
// inside HIGH.
void test_the_overview_tells_high_from_low_on_every_panel() {
  uint8_t panels = 0;
  for (uint8_t i = 0; i < Panels::COUNT; i++) {
    const uint16_t plot = plotOn((Panels::Index)i);
    if (!ScopeLayout::hasOverview(plot)) {
      continue;
    }
    panels++;
    const uint8_t height = ScopeLayout::rows(plot, ScopeLayout::SIGNAL_COUNT, true).height;
    const ScopeLayout::LevelRows levels = ScopeLayout::levelRows(height, true);
    const char* name = Panels::ALL[i].name;
    TEST_ASSERT_GREATER_OR_EQUAL_UINT8_MESSAGE(1, levels.highRows, name);
    TEST_ASSERT_TRUE_MESSAGE(
        levels.lowRow < levels.highTop || levels.lowRow >= levels.highTop + levels.highRows, name);
    TEST_ASSERT_LESS_THAN_UINT8_MESSAGE(height - 1, levels.highTop + levels.highRows - 1, name);
    TEST_ASSERT_LESS_THAN_UINT8_MESSAGE(height - 1, levels.lowRow, name);
  }
  TEST_ASSERT_EQUAL_UINT8(6, panels);  // all but the 128 x 64 panels
  // The heights the panels give - 3, 4, 6 (480 x 320) and 11 (320 x 480) -
  // and HIGH two rows high where there is room for it.
  const uint8_t heights[] = {3, 4, 6, 11};
  for (uint8_t i = 0; i < sizeof(heights); i++) {
    const ScopeLayout::LevelRows levels = ScopeLayout::levelRows(heights[i], true);
    TEST_ASSERT_EQUAL_UINT8(0, levels.highTop);
    TEST_ASSERT_EQUAL_UINT8(heights[i] >= 4 ? 2 : 1, levels.highRows);
    TEST_ASSERT_EQUAL_UINT8(heights[i] - 2, levels.lowRow);
  }
  // The pages of fewer traces stay as they were: HIGH rows 1-3, LOW above
  // the last row.
  const ScopeLayout::LevelRows detail = ScopeLayout::levelRows(18, false);
  TEST_ASSERT_EQUAL_UINT8(1, detail.highTop);
  TEST_ASSERT_EQUAL_UINT8(3, detail.highRows);
  TEST_ASSERT_EQUAL_UINT8(16, detail.lowRow);
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_a_240_pixel_panel_is_laid_out_as_it_always_was);
  RUN_TEST(test_the_pages_cover_every_trace_once);
  RUN_TEST(test_an_overview_needs_three_pixels_a_trace);
  RUN_TEST(test_the_low_colour_panels_have_an_overview_of_3_pixel_traces);
  RUN_TEST(test_the_lowest_display_shows_four_traces_to_the_page);
  RUN_TEST(test_the_rows_of_a_page_fit_the_plot_and_hold_a_label);
  RUN_TEST(test_labels_are_large_only_where_rows_and_width_allow);
  RUN_TEST(test_every_page_of_a_display_has_the_same_label_size);
  RUN_TEST(test_the_overview_tells_high_from_low_on_every_panel);
  return UNITY_END();
}
