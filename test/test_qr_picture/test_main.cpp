// Where the Help page puts its QR code and its text on each panel
// (QrPicture.h), and that the code it keeps in flash is the one the encoder
// makes for the guide's link.
#include <stdint.h>
#include <string.h>
#include <unity.h>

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

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_the_help_code_is_what_the_encoder_makes_of_the_link);
  RUN_TEST(test_every_panel_shows_the_code_and_its_text);
  RUN_TEST(test_the_module_is_the_largest_that_fits);
  return UNITY_END();
}
