#ifndef QR_PICTURE_H
#define QR_PICTURE_H

// Where a QR code goes on a panel, and the Help page's own code.
//
// A code is drawn black on a white square with a quiet zone of two modules
// all round - half what the standard asks for, which phones read on a
// screen that is dark beyond it - at the largest whole number of pixels a
// module that fits. The screens draw (screens/common/QrDraw.cpp). Pure
// arithmetic without an Arduino dependency, for the host tests in
// test/test_qr_picture.

#include <stdint.h>

#include "./DisplayBasics.h"
#include "./FlashData.h"

namespace QrPicture {

const uint8_t QUIET = 2;                                // modules of white around the symbol
const uint8_t GLYPH_WIDTH = DisplayBasics::FONT_WIDTH;  // the text beside it is size 1
const uint8_t GLYPH_HEIGHT = DisplayBasics::FONT_HEIGHT;

// The pixels a module takes, the largest that fits a symbol of this many
// modules a side and its quiet zone into the box; 0 if not even one does.
// Not inlined: three callers.
__attribute__((noinline)) inline uint8_t moduleFor(uint16_t width, uint16_t height,
                                                   uint8_t modules) {
  const uint16_t side = (uint16_t)(modules + 2 * QUIET);
  const uint16_t across = width / side;
  const uint16_t down = height / side;
  const uint16_t module = across < down ? across : down;
  return module > 255 ? 255 : (uint8_t)module;
}

// The Help page: the code at the left of its box, vertically centred, and
// the text to the right of it.
struct HelpLayout {
  uint8_t module;  // 0: the box is too small for the page
  int16_t codeX;   // the top left of the white square
  int16_t codeY;
  uint16_t codeSide;  // the white square's side, quiet zone included
  int16_t textX;
  uint8_t columns;  // characters of text a line takes
  bool longText;    // the words written out, not the 11-column short form
};

// The narrowest the text beside the code may be: "retrostack." and
// "github.io/h", the guide's link in two lines.
const uint8_t SHORT_COLUMNS = 11;
// The written-out text: ten lines, the longest "Off:    nothing to report".
const uint8_t LONG_COLUMNS = 25;
const uint8_t LONG_LINES = 10;
const uint8_t GAP = 4;  // pixels between the code and the text

inline HelpLayout helpLayout(int16_t left, int16_t top, uint16_t width, uint16_t height,
                             uint8_t modules) {
  HelpLayout layout;
  const uint16_t textRoom = (uint16_t)(SHORT_COLUMNS * GLYPH_WIDTH + GAP);
  const uint16_t codeWidth = width > textRoom ? (uint16_t)(width - textRoom) : 0;
  layout.module = moduleFor(codeWidth, height, modules);
  layout.codeSide = (uint16_t)((modules + 2 * QUIET) * layout.module);
  layout.codeX = left;
  layout.codeY = (int16_t)(top + (height - layout.codeSide) / 2);
  layout.textX = (int16_t)(left + layout.codeSide + GAP);
  const uint16_t textWidth = (uint16_t)(width - layout.codeSide - GAP);
  const uint16_t columns = textWidth / GLYPH_WIDTH;
  layout.columns = columns > 255 ? 255 : (uint8_t)columns;
  layout.longText = layout.columns >= LONG_COLUMNS && height >= LONG_LINES * GLYPH_HEIGHT;
  return layout;
}

// The board map's link page (BoardMapView.cpp, drawLink()), over the whole
// panel: the code as large as the panel takes it, at the left of a panel
// wider than high and at the top of one higher than wide, and the text in
// the room beside it or under it. Where that leaves no room for the text,
// the code goes to the top and the way back under it; where not even that
// fits, the code is made smaller, as the Help page's is, to leave 11
// columns beside it.
//
// The text, size 1: the board's name, the site and the way back, a line
// each where 22 columns fit; in 11 columns two lines each, the interface's
// name "EI" (BoardMap::boardName()); the way back alone where only a line
// is left.
enum LinkText : uint8_t { NO_TEXT, BACK_ONLY, NARROW, WIDE };
const uint8_t LINK_LINE = 10;  // a line of text with its gap

const char LINK_SITE[] PROGMEM = "retrostack.github.io/h";
const char LINK_SITE_1[] PROGMEM = "retrostack.";
const char LINK_SITE_2[] PROGMEM = "github.io/h";
const char LINK_BACK[] PROGMEM = "Any button: back";
const char LINK_BACK_1[] PROGMEM = "Any button:";
const char LINK_BACK_2[] PROGMEM = "back";
// The lines of the texts: nullptr is the board's name.
const char* const LINK_LINES[] PROGMEM = {
    nullptr, LINK_SITE,   LINK_BACK,                               // WIDE; BACK_ONLY its last
    nullptr, LINK_SITE_1, LINK_SITE_2, LINK_BACK_1, LINK_BACK_2};  // NARROW

// The lines a text takes, and the first of them in LINK_LINES.
inline uint8_t linkLines(uint8_t text, uint8_t& first) {
  first = text == NARROW ? 3 : text == BACK_ONLY ? 2 : 0;
  return text == NARROW ? 5 : text == WIDE ? 3 : text == BACK_ONLY ? 1 : 0;
}

struct LinkLayout {
  uint8_t module;
  int16_t codeX;  // the top left of the white square
  int16_t codeY;
  uint16_t codeSide;  // the white square's side, quiet zone included
  int16_t textX;      // the first line's top left
  int16_t textY;
  uint8_t columns;  // characters a line of text takes
  uint8_t text;     // LinkText
};

// The text that so many columns and lines hold.
inline uint8_t linkTextFor(uint16_t columns, uint16_t lines) {
  return columns >= sizeof(LINK_SITE) - 1 && lines >= 3   ? WIDE
         : columns >= SHORT_COLUMNS && lines >= 5         ? NARROW
         : columns >= sizeof(LINK_BACK) - 1 && lines >= 1 ? BACK_ONLY
                                                          : NO_TEXT;
}

// The code at `module` pixels a module, with the text under it or beside it.
// Not inlined: linkLayout() tries up to three.
__attribute__((noinline)) inline LinkLayout linkAt(uint16_t width, uint16_t height, uint8_t modules,
                                                   uint8_t module, bool under) {
  LinkLayout layout;
  layout.module = module;
  layout.codeSide = (uint16_t)((modules + 2 * QUIET) * module);
  layout.codeX = under ? (int16_t)((width - layout.codeSide) / 2) : 0;
  layout.codeY = under ? 0 : (int16_t)((height - layout.codeSide) / 2);
  layout.textX = under ? 2 : (int16_t)(layout.codeSide + GAP);
  layout.textY = under ? (int16_t)(layout.codeSide + GAP) : 2;
  const uint16_t across = width > (uint16_t)layout.textX ? width - layout.textX : 0;
  const uint16_t down = height > (uint16_t)layout.textY ? height - layout.textY : 0;
  const uint16_t columns = across / GLYPH_WIDTH;
  layout.columns = columns > 255 ? 255 : (uint8_t)columns;
  // The last line needs only its glyphs, not the gap under them.
  layout.text = linkTextFor(columns, (uint16_t)((down + LINK_LINE - GLYPH_HEIGHT) / LINK_LINE));
  return layout;
}

inline LinkLayout linkLayout(uint16_t width, uint16_t height, uint8_t modules) {
  const uint8_t largest = moduleFor(width, height, modules);
  LinkLayout layout = linkAt(width, height, modules, largest, height > width);
  if (layout.text == NO_TEXT) {
    layout = linkAt(width, height, modules, largest, true);
  }
  if (layout.text == NO_TEXT) {
    const uint16_t room = (uint16_t)(SHORT_COLUMNS * GLYPH_WIDTH + GAP);
    const uint8_t smaller = moduleFor(width > room ? (uint16_t)(width - room) : 0, height, modules);
    if (smaller > 0) {
      layout = linkAt(width, height, modules, smaller, false);
    }
  }
  return layout;
}

// The Help page's code: the guide's short link, written out as the
// encoder makes it (test/test_qr_picture holds them to each other) so that
// the images without a board map do not carry the encoder. Version 2, mask
// 2, 25 modules a side, row by row from the top left, 1 dark.
const uint8_t HELP_MODULES = 25;
const char HELP_LINK[] PROGMEM = "https://retrostack.github.io/h/";
const uint8_t HELP_BITS[(HELP_MODULES * HELP_MODULES + 7) / 8] PROGMEM = {
    0xFE, 0x14, 0xBF, 0xC1, 0x62, 0xD0, 0x6E, 0x94, 0x8B, 0xB7, 0x53, 0xA5, 0xDB, 0xA1, 0xCA, 0xEC,
    0x15, 0x3D, 0x07, 0xFA, 0xAA, 0xFE, 0x00, 0xE2, 0x00, 0xFB, 0xDF, 0x55, 0x6A, 0x48, 0x48, 0xB9,
    0xA9, 0xDB, 0x6A, 0x81, 0x7C, 0x11, 0x27, 0xFF, 0xBF, 0xA4, 0xA6, 0xAA, 0x69, 0xA7, 0xF7, 0x40,
    0x24, 0x71, 0xBE, 0xBF, 0xFA, 0x00, 0x4D, 0x46, 0x3F, 0xB2, 0xAA, 0xF0, 0x4F, 0x11, 0xAB, 0xAC,
    0xFF, 0xB5, 0xD6, 0xA7, 0x7E, 0xEA, 0x83, 0x1B, 0x05, 0x83, 0x79, 0xFE, 0xA6, 0x1F, 0x80};

}  // namespace QrPicture

#endif  // QR_PICTURE_H
