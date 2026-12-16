// Where the Help page and the board map's link page put their QR codes and
// their text on each panel (QrPicture.h), and that the code the Help page
// keeps in flash is the one the encoder makes for the guide's link.
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <unity.h>

#include "BoardMap.h"
#include "Panels.h"
#include "QrCode.h"
#include "QrPicture.h"

void setUp() {}
void tearDown() {}

// The code kept in flash is the encoder's, module for module.
void test_the_help_code_is_what_the_encoder_makes_of_the_link() {
  QrCode::Matrix matrix;
  TEST_ASSERT_TRUE(
      QrCode::encode(QrPicture::HELP_LINK, (uint16_t)strlen(QrPicture::HELP_LINK), matrix));
  TEST_ASSERT_EQUAL_UINT8(2, matrix.version);
  TEST_ASSERT_EQUAL_UINT8(QrPicture::HELP_MODULES, matrix.size);
  TEST_ASSERT_EQUAL_HEX8_ARRAY(QrPicture::HELP_BITS, matrix.bits, sizeof(QrPicture::HELP_BITS));
  TEST_ASSERT_EQUAL_STRING("https://retrostack.github.io/h/", QrPicture::HELP_LINK);
}

namespace {

// The box the page is drawn in (AboutConsole::_showHelp()): the content area
// the pinned library lays out (test/support/Panels.h), or the whole panel
// where that is too low for the code at two pixels a module - on the 128x64
// panels.
Panels::Area helpBox(const Panels::Panel& panel) {
  Panels::Area box = Panels::content(panel);
  const uint8_t side = QrPicture::HELP_MODULES + 2 * QrPicture::QUIET;
  if (box.height < (uint16_t)side * 2) {
    box.left = 0;
    box.top = 0;
    box.width = panel.width;
    box.height = panel.height;
  }
  return box;
}

// What the page looks like on each panel, by Panels::Index.
struct Expected {
  uint8_t module;  // pixels a module
  uint8_t columns;
  bool longText;
  bool wholePanel;
};

const Expected EXPECTED[Panels::COUNT] = {
    {8, 40, true, false},   // ST7796 480x320: 478 x 250
    {8, 13, false, false},  // HX8357 320x480: 318 x 410
    {5, 28, true, false},   // ST7789 320x240, ILI9341: 318 x 170
    {5, 14, false, false},  // ST7789 240x240: 238 x 170
    {3, 37, true, false},   // ST7789 320x170: 318 x 114
    {3, 11, false, false},  // ST7735 160x128: 158 x 116
    {2, 11, false, true},   // SSD1306, SH1106: the whole 128 x 64
};

}  // namespace

// On every panel the code is at least two pixels a module, its square and
// the text fit the box, and the text has room for the form it takes.
void test_every_panel_shows_the_code_and_its_text() {
  for (uint8_t i = 0; i < Panels::COUNT; i++) {
    const Panels::Panel& panel = Panels::ALL[i];
    const char* name = panel.name;
    const Panels::Area box = helpBox(panel);
    const QrPicture::HelpLayout layout = QrPicture::helpLayout(
        (int16_t)box.left, (int16_t)box.top, box.width, box.height, QrPicture::HELP_MODULES);
    TEST_ASSERT_EQUAL_MESSAGE(EXPECTED[i].wholePanel, box.top == 0, name);
    TEST_ASSERT_EQUAL_UINT8_MESSAGE(EXPECTED[i].module, layout.module, name);
    TEST_ASSERT_EQUAL_UINT8_MESSAGE(EXPECTED[i].columns, layout.columns, name);
    TEST_ASSERT_EQUAL_MESSAGE(EXPECTED[i].longText, layout.longText, name);
    TEST_ASSERT_TRUE_MESSAGE(layout.module >= 2, name);
    TEST_ASSERT_TRUE_MESSAGE(layout.codeSide <= box.height, name);
    TEST_ASSERT_TRUE_MESSAGE(layout.codeY >= (int16_t)box.top, name);
    TEST_ASSERT_TRUE_MESSAGE(layout.codeY + layout.codeSide <= box.top + box.height, name);
    TEST_ASSERT_EQUAL_INT16_MESSAGE(box.left + layout.codeSide + QrPicture::GAP, layout.textX,
                                    name);
    TEST_ASSERT_TRUE_MESSAGE(
        layout.textX + layout.columns * QrPicture::GLYPH_WIDTH <= box.left + box.width, name);
    TEST_ASSERT_TRUE_MESSAGE(layout.columns >= QrPicture::SHORT_COLUMNS, name);
  }
}

// The largest whole module that fits, quiet zone included, and none when
// not even one pixel does.
void test_the_module_is_the_largest_that_fits() {
  TEST_ASSERT_EQUAL_UINT8(2, QrPicture::moduleFor(58, 64, 25));
  TEST_ASSERT_EQUAL_UINT8(1, QrPicture::moduleFor(57, 64, 25));
  TEST_ASSERT_EQUAL_UINT8(7, QrPicture::moduleFor(480, 320, 41));
  TEST_ASSERT_EQUAL_UINT8(0, QrPicture::moduleFor(28, 100, 25));
}

namespace {

// The board map's link page on each colour panel, by Panels::Index: the
// text and the module for the main board's link (version 6, 41 modules)
// and the keyboard's and the interface's (version 5, 37).
struct LinkExpected {
  uint8_t text5;
  uint8_t module5;
  uint8_t text6;
  uint8_t module6;
};

const LinkExpected LINK_EXPECTED[Panels::COUNT] = {
    {QrPicture::WIDE, 7, QrPicture::WIDE, 7},        // ST7796 480x320
    {QrPicture::WIDE, 7, QrPicture::WIDE, 7},        // HX8357 320x480: under the code
    {QrPicture::NARROW, 5, QrPicture::NARROW, 5},    // 320x240
    {QrPicture::WIDE, 5, QrPicture::BACK_ONLY, 5},   // 240x240: under the code
    {QrPicture::WIDE, 4, QrPicture::WIDE, 3},        // 320x170
    {QrPicture::NARROW, 2, QrPicture::NARROW, 2},    // ST7735 160x128: v5 made smaller
    {QrPicture::NO_TEXT, 0, QrPicture::NO_TEXT, 0},  // 128x64: no map
};

void assertLinkPage(const Panels::Panel& panel, uint8_t version, const char* name) {
  const uint8_t modules = QrCode::sizeOf(version);
  const QrPicture::LinkLayout layout = QrPicture::linkLayout(panel.width, panel.height, modules);
  // The code: whole, at two pixels a module or more.
  TEST_ASSERT_TRUE_MESSAGE(layout.module >= 2, name);
  TEST_ASSERT_EQUAL_UINT16_MESSAGE((modules + 2 * QrPicture::QUIET) * layout.module,
                                   layout.codeSide, name);
  TEST_ASSERT_TRUE_MESSAGE(layout.codeX >= 0 && layout.codeX + layout.codeSide <= panel.width,
                           name);
  TEST_ASSERT_TRUE_MESSAGE(layout.codeY >= 0 && layout.codeY + layout.codeSide <= panel.height,
                           name);
  // A way back is always shown, beside the code or under it, and every line
  // ends within the panel.
  TEST_ASSERT_TRUE_MESSAGE(layout.text != QrPicture::NO_TEXT, name);
  TEST_ASSERT_TRUE_MESSAGE(layout.textX >= layout.codeX + (int16_t)layout.codeSide ||
                               layout.textY >= layout.codeY + (int16_t)layout.codeSide,
                           name);
  uint8_t first = 0;
  const uint8_t count = QrPicture::linkLines(layout.text, first);
  const char* last = QrPicture::LINK_LINES[first + count - 1];
  TEST_ASSERT_TRUE_MESSAGE(last == QrPicture::LINK_BACK || last == QrPicture::LINK_BACK_2, name);
  for (uint8_t b = 0; b < (uint8_t)BoardMap::Board::COUNT; b++) {
    for (uint8_t i = 0; i < count; i++) {
      const char* text = QrPicture::LINK_LINES[first + i];
      const char* line =
          text != nullptr ? text : BoardMap::boardName((BoardMap::Board)b, layout.columns);
      TEST_ASSERT_TRUE_MESSAGE(strlen(line) <= layout.columns, name);
      TEST_ASSERT_TRUE_MESSAGE(layout.textX + QrPicture::GLYPH_WIDTH * strlen(line) <= panel.width,
                               name);
      TEST_ASSERT_TRUE_MESSAGE(
          layout.textY + i * QrPicture::LINK_LINE + QrPicture::GLYPH_HEIGHT <= panel.height, name);
    }
  }
}

}  // namespace

// The map's link page on every colour panel, for every version of code a
// link can take: the code whole, the text that fits beside or under it, and
// always the way back.
void test_every_colour_panel_shows_a_link_page_with_its_way_back() {
  for (uint8_t i = 0; i < Panels::COUNT; i++) {
    const Panels::Panel& panel = Panels::ALL[i];
    if (!panel.colour) {
      continue;  // no board map on the 128x64 panels
    }
    for (uint8_t version = 1; version <= QrCode::MAX_VERSION; version++) {
      char name[64];
      snprintf(name, sizeof(name), "%s, version %u", panel.name, (unsigned)version);
      assertLinkPage(panel, version, name);
    }
    const QrPicture::LinkLayout v5 = QrPicture::linkLayout(panel.width, panel.height, 37);
    const QrPicture::LinkLayout v6 = QrPicture::linkLayout(panel.width, panel.height, 41);
    TEST_ASSERT_EQUAL_UINT8_MESSAGE(LINK_EXPECTED[i].text5, v5.text, panel.name);
    TEST_ASSERT_EQUAL_UINT8_MESSAGE(LINK_EXPECTED[i].module5, v5.module, panel.name);
    TEST_ASSERT_EQUAL_UINT8_MESSAGE(LINK_EXPECTED[i].text6, v6.text, panel.name);
    TEST_ASSERT_EQUAL_UINT8_MESSAGE(LINK_EXPECTED[i].module6, v6.module, panel.name);
  }
  // The board maps' links take versions 5 and 6 (QrCode.h: 91 to 116 bytes).
  TEST_ASSERT_EQUAL_UINT8(5, QrCode::versionFor(91));
  TEST_ASSERT_EQUAL_UINT8(6, QrCode::versionFor(116));
}

// The short forms are the long ones in two lines.
void test_the_link_pages_short_lines_are_the_long_ones_parted() {
  char joined[32];
  snprintf(joined, sizeof(joined), "%s%s", QrPicture::LINK_SITE_1, QrPicture::LINK_SITE_2);
  TEST_ASSERT_EQUAL_STRING(QrPicture::LINK_SITE, joined);
  snprintf(joined, sizeof(joined), "%s %s", QrPicture::LINK_BACK_1, QrPicture::LINK_BACK_2);
  TEST_ASSERT_EQUAL_STRING(QrPicture::LINK_BACK, joined);
  TEST_ASSERT_EQUAL_UINT(QrPicture::SHORT_COLUMNS, strlen(QrPicture::LINK_SITE_1));
  TEST_ASSERT_EQUAL_UINT(QrPicture::SHORT_COLUMNS, strlen(QrPicture::LINK_SITE_2));
  TEST_ASSERT_EQUAL_UINT(QrPicture::SHORT_COLUMNS, strlen(QrPicture::LINK_BACK_1));
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_the_help_code_is_what_the_encoder_makes_of_the_link);
  RUN_TEST(test_every_panel_shows_the_code_and_its_text);
  RUN_TEST(test_the_module_is_the_largest_that_fits);
  RUN_TEST(test_every_colour_panel_shows_a_link_page_with_its_way_back);
  RUN_TEST(test_the_link_pages_short_lines_are_the_long_ones_parted);
  return UNITY_END();
}
