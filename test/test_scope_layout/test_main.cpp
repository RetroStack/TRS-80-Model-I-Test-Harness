// How the oscilloscope divides its plot among the traces
// (M1TestHarness/ScopeLayout.h).
//
// It has 37 traces. It showed all of them on a first page, whatever the
// height of the display, and eight per page after that with a label column
// of 70 pixels - more than half of a 128-pixel panel. What is shown now
// follows from the size of the plot.
#include <stdint.h>
#include <unity.h>

#include "ScopeLayout.h"

void setUp() {}
void tearDown() {}

void test_a_240_pixel_panel_is_laid_out_as_it_always_was() {
  // Content 318 x 173, of which the plot is 171 high.
  TEST_ASSERT_TRUE(ScopeLayout::hasOverview(171));
  TEST_ASSERT_EQUAL_UINT8(8, ScopeLayout::signalsPerPage(171));
  TEST_ASSERT_EQUAL_UINT8(6, ScopeLayout::pageCount(171));  // the overview and five pages of eight

  // The overview: every trace 4 pixels, none between them.
  TEST_ASSERT_TRUE(ScopeLayout::isOverview(0, 171));
  TEST_ASSERT_EQUAL_UINT8(37, ScopeLayout::signalsOn(0, 171));
  const ScopeLayout::Rows overview = ScopeLayout::rows(171, 37, true);
  TEST_ASSERT_EQUAL_UINT8(4, overview.height);
  TEST_ASSERT_EQUAL_UINT8(4, overview.pitch);

  // A page of eight: 18 pixels each, 20 from one to the next, large labels.
  TEST_ASSERT_FALSE(ScopeLayout::isOverview(1, 171));
  const ScopeLayout::Rows detail = ScopeLayout::rows(171, 8, false);
  TEST_ASSERT_EQUAL_UINT8(18, detail.height);
  TEST_ASSERT_EQUAL_UINT8(20, detail.pitch);
  TEST_ASSERT_EQUAL_UINT8(2, ScopeLayout::labelSize(detail.pitch, 318));
  TEST_ASSERT_EQUAL_UINT8(70, ScopeLayout::labelWidth(false, 2));
  TEST_ASSERT_EQUAL_UINT8(70, ScopeLayout::labelWidth(true, 1));
}

void test_the_pages_cover_every_trace_once() {
  const uint16_t heights[] = {251, 171, 101, 91, 47};
  for (uint8_t h = 0; h < sizeof(heights) / sizeof(heights[0]); h++) {
    const uint16_t height = heights[h];
    uint8_t next = 0;
    for (uint8_t page = 0; page < ScopeLayout::pageCount(height); page++) {
      if (ScopeLayout::isOverview(page, height)) {
        TEST_ASSERT_EQUAL_UINT8(0, ScopeLayout::firstSignal(page, height));
        TEST_ASSERT_EQUAL_UINT8(ScopeLayout::SIGNAL_COUNT, ScopeLayout::signalsOn(page, height));
        continue;
      }
      TEST_ASSERT_EQUAL_UINT8(next, ScopeLayout::firstSignal(page, height));
      TEST_ASSERT_GREATER_THAN_UINT8(0, ScopeLayout::signalsOn(page, height));
      next = (uint8_t)(next + ScopeLayout::signalsOn(page, height));
    }
    TEST_ASSERT_EQUAL_UINT8(ScopeLayout::SIGNAL_COUNT, next);
  }
}

void test_a_low_display_has_no_overview() {
  // 37 traces need 3 pixels each to be told apart: 111.
  TEST_ASSERT_TRUE(ScopeLayout::hasOverview(111));
  TEST_ASSERT_FALSE(ScopeLayout::hasOverview(110));
  // 320 x 170: the first page is the first eight traces.
  TEST_ASSERT_FALSE(ScopeLayout::isOverview(0, 101));
  TEST_ASSERT_EQUAL_UINT8(5, ScopeLayout::pageCount(101));
  TEST_ASSERT_EQUAL_UINT8(8, ScopeLayout::signalsOn(0, 101));
  TEST_ASSERT_EQUAL_UINT8(5, ScopeLayout::signalsOn(4, 101));  // 37 = 4 x 8 + 5
}

void test_the_lowest_display_shows_four_traces_to_the_page() {
  // 128 x 64: a plot of 47 pixels. Eight labels of 8 pixels do not fit.
  TEST_ASSERT_EQUAL_UINT8(4, ScopeLayout::signalsPerPage(47));
  TEST_ASSERT_EQUAL_UINT8(10, ScopeLayout::pageCount(47));  // 37 = 9 x 4 + 1
  TEST_ASSERT_EQUAL_UINT8(1, ScopeLayout::signalsOn(9, 47));
  TEST_ASSERT_EQUAL_UINT8(8, ScopeLayout::firstSignal(2, 47));
}

void test_the_rows_of_a_page_fit_the_plot_and_hold_a_label() {
  const uint16_t heights[] = {251, 171, 101, 91, 47};
  for (uint8_t h = 0; h < sizeof(heights) / sizeof(heights[0]); h++) {
    const uint16_t height = heights[h];
    const uint8_t signals = ScopeLayout::signalsPerPage(height);
    const ScopeLayout::Rows rows = ScopeLayout::rows(height, signals, false);
    // From the top of the first row to the bottom of the last.
    TEST_ASSERT_LESS_OR_EQUAL_UINT16(height, (signals - 1) * rows.pitch + rows.height);
    // A label of the small font is 8 pixels high.
    TEST_ASSERT_GREATER_OR_EQUAL_UINT8(8, rows.pitch);
    TEST_ASSERT_GREATER_OR_EQUAL_UINT8(4, rows.height);  // room for a level above a level
  }
}

void test_labels_are_large_only_where_rows_and_width_allow() {
  TEST_ASSERT_EQUAL_UINT8(2, ScopeLayout::labelSize(20, 318));
  TEST_ASSERT_EQUAL_UINT8(1, ScopeLayout::labelSize(12, 318));  // 320 x 170
  TEST_ASSERT_EQUAL_UINT8(1, ScopeLayout::labelSize(20, 126));  // a narrow panel keeps its plot
  // Small labels need 28 pixels - four characters and a margin - and leave a
  // 128-pixel panel 96 for the plot.
  TEST_ASSERT_EQUAL_UINT8(28, ScopeLayout::labelWidth(false, 1));
}

void test_every_page_of_a_display_has_the_same_label_size() {
  TEST_ASSERT_EQUAL_UINT8(2, ScopeLayout::detailLabelSize(251, 478));  // 480 x 320
  TEST_ASSERT_EQUAL_UINT8(2, ScopeLayout::detailLabelSize(171, 318));  // 320 x 240
  TEST_ASSERT_EQUAL_UINT8(2, ScopeLayout::detailLabelSize(171, 238));  // 240 x 240
  // 320 x 170: the last page has five traces in rows 18 pixels apart, which
  // would hold a large label. The pages of eight do not, and it follows them.
  TEST_ASSERT_EQUAL_UINT8(18, ScopeLayout::rows(101, 5, false).pitch);
  TEST_ASSERT_EQUAL_UINT8(1, ScopeLayout::detailLabelSize(101, 318));
  TEST_ASSERT_EQUAL_UINT8(1, ScopeLayout::detailLabelSize(91, 126));  // 128 x 160
  TEST_ASSERT_EQUAL_UINT8(1, ScopeLayout::detailLabelSize(47, 126));  // 128 x 64
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_a_240_pixel_panel_is_laid_out_as_it_always_was);
  RUN_TEST(test_the_pages_cover_every_trace_once);
  RUN_TEST(test_a_low_display_has_no_overview);
  RUN_TEST(test_the_lowest_display_shows_four_traces_to_the_page);
  RUN_TEST(test_the_rows_of_a_page_fit_the_plot_and_hold_a_label);
  RUN_TEST(test_labels_are_large_only_where_rows_and_width_allow);
  RUN_TEST(test_every_page_of_a_display_has_the_same_label_size);
  return UNITY_END();
}
