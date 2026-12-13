// Where the Help page puts its QR code and its text on each panel
// (QrPicture.h), and that the code it keeps in flash is the one the encoder
// makes for the guide's link.
#include <stdint.h>
#include <string.h>
#include <unity.h>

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

// The box the page is drawn in: the content area as the library lays it
// out (UITheme.h), or for the 128x64 panels, whose content area is too low
// for the code at two pixels a module, the whole panel.
struct Panel {
  const char* name;
  uint16_t width;
  uint16_t height;
  uint8_t module;  // pixels a module
  uint8_t columns;
  bool longText;
};

const Panel PANELS[] = {
    {"128x64 whole panel", 128, 64, 2, 11, false},      {"ST7735 160x128", 158, 116, 3, 11, false},
    {"ST7789 240x240", 238, 170, 5, 14, false},         {"ST7789 320x170", 318, 114, 3, 37, true},
    {"ILI9341, ST7789 320x240", 318, 170, 5, 28, true}, {"ST7796 480x320", 478, 250, 8, 40, true},
    {"HX8357 320x480", 318, 410, 8, 13, false},
};

}  // namespace

// On every panel the code is at least two pixels a module, its square and
// the text fit the box, and the text has room for the form it takes.
void test_every_panel_shows_the_code_and_its_text() {
  for (uint8_t i = 0; i < sizeof(PANELS) / sizeof(PANELS[0]); i++) {
    const Panel& panel = PANELS[i];
    const QrPicture::HelpLayout layout =
        QrPicture::helpLayout(1, 10, panel.width, panel.height, QrPicture::HELP_MODULES);
    TEST_ASSERT_EQUAL_UINT8_MESSAGE(panel.module, layout.module, panel.name);
    TEST_ASSERT_EQUAL_UINT8_MESSAGE(panel.columns, layout.columns, panel.name);
    TEST_ASSERT_EQUAL_MESSAGE(panel.longText, layout.longText, panel.name);
    TEST_ASSERT_TRUE_MESSAGE(layout.module >= 2, panel.name);
    TEST_ASSERT_TRUE_MESSAGE(layout.codeSide <= panel.height, panel.name);
    TEST_ASSERT_TRUE_MESSAGE(layout.codeY >= 10, panel.name);
    TEST_ASSERT_TRUE_MESSAGE(layout.codeY + layout.codeSide <= 10 + panel.height, panel.name);
    TEST_ASSERT_EQUAL_INT16_MESSAGE(1 + layout.codeSide + QrPicture::GAP, layout.textX, panel.name);
    TEST_ASSERT_TRUE_MESSAGE(
        layout.textX + layout.columns * QrPicture::GLYPH_WIDTH <= 1 + panel.width, panel.name);
    TEST_ASSERT_TRUE_MESSAGE(layout.columns >= QrPicture::SHORT_COLUMNS, panel.name);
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

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_the_help_code_is_what_the_encoder_makes_of_the_link);
  RUN_TEST(test_every_panel_shows_the_code_and_its_text);
  RUN_TEST(test_the_module_is_the_largest_that_fits);
  return UNITY_END();
}
