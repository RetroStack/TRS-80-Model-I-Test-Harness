#ifndef PANELS_H
#define PANELS_H

// The panels the firmware is built for, and the areas the TRS-80 Model I
// library lays out on them: one table for every host test of a layout - the
// keyboard tester, the oscilloscope and its bar, the video mirror, the Help
// page, the board map and the boot logo - so that each of them tests the
// panels there are, not a copy of their sizes that drifts from the library.
//
// The panels are the HARNESS_DISPLAY options of M1TestHarness/config.h, two
// pairs of which share a size. The areas are the library's, copied from
// commit 75512219b9c167e1e0170a01bd9b33a315f189f4, 2.2.1, which
// platformio.ini pins (scripts/check.sh rule 5 holds the two together):
//   isSmallSize()      RenderTarget.h:39
//   uiChrome()         UITheme.h:40-51
//   the content area   ContentScreen.cpp:769-796
//   the footer         ContentScreen.cpp:825-838
//   the overlay band   ContentScreen.cpp:1628-1652 (TEXT_SIZE_1_HALF_HEIGHT, :15)
//   a notification     ContentScreen.cpp:1655-1659, 1754-1772 (_drawFittedText(), :1709)
//   the header line    ContentScreen.cpp:20, 645-668 (HEADER_MARGIN, _drawHeaderParts())
//   a menu's page      MenuScreen.cpp:16-17, 42-49 (ROW_HEIGHT, _getItemsPerPage())
//   a lit 1-bit pixel  utils.cpp:1361-1382 (rgb565Luminance(), rgb565IsMonoForeground())
//   the footer's hints ContentScreen.cpp:852-923, utils.cpp:1480-1530 (footerLabelSlot())
// A new library commit is checked against these lines, and the layout tests
// run, before the commit above changes. No screen of the firmware has a
// secondary content area, which would take its height and a padding from the
// content area; one that adds it does not get these areas.

#include <stdint.h>

namespace Panels {

struct Panel {
  const char* name;  // the HARNESS_DISPLAY options of this size
  uint16_t width;    // turned as the harness uses it
  uint16_t height;
  bool colour;  // false: the 1-bit OLEDs, which have no board map (config.h)
};

// Indexes into ALL, largest panel first.
enum Index : uint8_t {
  ST7796,          // 480 x 320
  HX8357,          // 320 x 480
  ST7789_320x240,  // and the ILI9341
  ST7789_240x240,
  ST7789_320x170,
  ST7735,  // 160 x 128
  OLED,    // SSD1306 and SH1106, 128 x 64
  COUNT
};

const Panel ALL[COUNT] = {
    {"ST7796 480x320", 480, 320, true},          {"HX8357 320x480", 320, 480, true},
    {"ST7789 320x240, ILI9341", 320, 240, true}, {"ST7789 240x240", 240, 240, true},
    {"ST7789 320x170", 320, 170, true},          {"ST7735 160x128", 160, 128, true},
    {"SSD1306, SH1106 128x64", 128, 64, false},
};

// ---------------------------------------------------------------------------
// The library's chrome (UITheme.h, RenderTarget.h)
// ---------------------------------------------------------------------------

// A display is small when either of its dimensions is 128 pixels or less.
inline bool isSmallSize(uint16_t width, uint16_t height) {
  return height <= 128 || width <= 128;
}

// A display that is not small is short below this height.
const uint16_t UI_SHORT_DISPLAY_HEIGHT = 200;

struct UIChrome {
  uint8_t headerHeight;
  uint8_t headerTextSize;
  uint8_t footerHeight;  // 0 where there is none
  uint8_t progressBarHeight;
  uint8_t padding;  // rows left free after the header, the content areas and the footer
};

inline UIChrome uiChrome(bool small, uint16_t height) {
  const bool isShort = !small && height < UI_SHORT_DISPLAY_HEIGHT;

  UIChrome chrome;
  chrome.headerHeight = small ? 10 : (isShort ? 20 : 34);
  chrome.headerTextSize = small ? 1 : (isShort ? 2 : 3);
  chrome.footerHeight = small ? 0 : 20;
  chrome.progressBarHeight = small ? 2 : 10;
  chrome.padding = small ? 0 : 2;
  return chrome;
}

inline bool isSmall(const Panel& panel) {
  return isSmallSize(panel.width, panel.height);
}

inline UIChrome chromeOf(const Panel& panel) {
  return uiChrome(isSmall(panel), panel.height);
}

// ---------------------------------------------------------------------------
// The areas of a ContentScreen (ContentScreen.cpp)
// ---------------------------------------------------------------------------

struct Area {
  uint16_t left;
  uint16_t top;
  uint16_t width;
  uint16_t height;
};

// The content area: a pixel in from each side, between the header and the
// footer, the progress bar and three paddings.
inline Area content(const Panel& panel) {
  const UIChrome chrome = chromeOf(panel);
  Area area;
  area.left = 1;
  area.top = (uint16_t)(chrome.headerHeight + chrome.padding);
  area.width = (uint16_t)(panel.width - 2);
  area.height =
      (uint16_t)(panel.height - chrome.headerHeight - chrome.padding - chrome.footerHeight -
                 chrome.padding - chrome.progressBarHeight - chrome.padding);
  return area;
}

inline uint16_t footerTop(const Panel& panel) {
  const UIChrome chrome = chromeOf(panel);
  return (uint16_t)(panel.height - chrome.progressBarHeight - chrome.padding - chrome.footerHeight);
}

// The band the notifications, the confirmations and the paging prompt draw
// in: the footer, or on a panel without one a line of size-1 text borrowed
// from the bottom of the content area.
const uint16_t OVERLAY_BAND = 3 * 2 + 4;  // TEXT_SIZE_1_HALF_HEIGHT * 2 + 4

inline uint16_t overlayHeight(const Panel& panel) {
  const UIChrome chrome = chromeOf(panel);
  if (chrome.footerHeight > 0) {
    return chrome.footerHeight;
  }
  const uint16_t height = content(panel).height;
  return OVERLAY_BAND > height ? height : OVERLAY_BAND;
}

inline uint16_t overlayTop(const Panel& panel) {
  if (chromeOf(panel).footerHeight > 0) {
    return footerTop(panel);
  }
  const Area area = content(panel);
  return (uint16_t)(area.top + area.height - overlayHeight(panel));
}

// The characters a notification shows whole: its text is size 1 on a small
// panel and 2 on the others, 6 pixels to the character at size 1, across the
// panel's width less 2 pixels at either end. A longer one is cut.
inline uint16_t notificationChars(const Panel& panel) {
  const uint16_t charWidth = isSmall(panel) ? 6 : 12;
  return (uint16_t)((panel.width - 4) / charWidth);
}

// The characters each of `count` hints of a footer has, its text size 1 and
// 6 pixels to the character: the library centres hint i at width / (count +
// 1) * (i + 1), and where two would run into each other it gives each an
// equal share of the width and cuts what is longer. Spread evenly, each holds
// what lies between two centres.
inline uint16_t footerHintChars(const Panel& panel, uint8_t count) {
  return (uint16_t)(panel.width / (uint16_t)(count + 1u) / 6u);
}

// The characters of size-1 text the header line holds: the panel's width
// less 2 pixels at either end, 6 pixels to the character. A small panel's
// title is size 1, and a longer one is cut to "...".
inline uint16_t headerChars(const Panel& panel) {
  return (uint16_t)((panel.width - 4) / 6);
}

// The rows of a menu a page holds: one of 10 pixels on a small panel, of 26
// on the others, in the content area; at least one.
inline uint16_t menuRowsPerPage(const Panel& panel) {
  const uint16_t rows = (uint16_t)(content(panel).height / (isSmall(panel) ? 10 : 26));
  return rows == 0 ? 1 : rows;
}

// ---------------------------------------------------------------------------
// The 1-bit panels (utils.cpp, DisplayProviderMono.h)
// ---------------------------------------------------------------------------

// Whether a 1-bit panel - the two 128x64 OLEDs - lights the pixel of an
// RGB565 colour: from a luminance of 32 of 255 up, the channels weighted
// with the ITU-R BT.709 factors. Low on purpose, so that pure red (54) shows
// on black; dark green (72) and dark gray (64) are lit too, dark red (27) is
// not.
inline bool monoLit(uint16_t color) {
  const uint32_t r = (uint16_t)(((color >> 11) & 0x1Fu) * 255u) / 31u;
  const uint32_t g = (uint16_t)(((color >> 5) & 0x3Fu) * 255u) / 63u;
  const uint32_t b = (uint16_t)((color & 0x1Fu) * 255u) / 31u;
  return (2126u * r + 7152u * g + 722u * b) / 10000u >= 32;
}

// A colour as a 1-bit panel shows it: white where it is lit, black where not.
inline uint16_t onMono(uint16_t color) {
  return monoLit(color) ? 0xFFFF : 0x0000;
}

}  // namespace Panels

#endif  // PANELS_H
