#ifndef CONSOLE_STYLE_H
#define CONSOLE_STYLE_H

// The colours text is drawn in, by what the text is.
//
// Screens name a role (Ink::FAIL), not a colour value. A role is the one
// place to change how that kind of text looks on every screen.
//
// Colour never carries the meaning by itself: monochrome panels show two
// colours, so a result is always also a word (PASS, FAIL, ERROR:).

#include <ConsoleScreen.h>
#include <M1Shield.h>

namespace Ink {

// ---------------------------------------------------------------------------
// Hues, as RGB565.
//
// A hue is used directly in two cases. Where a colour identifies something:
// the oscilloscope gives each group of signals its own. And where a text's
// colour does not fit a role yet: those texts are the open questions of the
// colour scheme, and searching the console screens for "Ink::RED",
// "Ink::GREEN", "Ink::YELLOW" or "Ink::MAGENTA" lists them.
// ---------------------------------------------------------------------------

constexpr uint16_t BLACK = 0x0000;
constexpr uint16_t WHITE = 0xFFFF;
constexpr uint16_t RED = 0xF800;
constexpr uint16_t GREEN = 0x07E0;
constexpr uint16_t YELLOW = 0xFFE0;
constexpr uint16_t CYAN = 0x07FF;
constexpr uint16_t MAGENTA = 0xF81F;

// ---------------------------------------------------------------------------
// Roles.
// ---------------------------------------------------------------------------

constexpr uint16_t BACKGROUND = BLACK;

constexpr uint16_t TEXT = WHITE;    // body text, and the label in front of a value
constexpr uint16_t PASS = GREEN;    // a good result; a step that succeeded
constexpr uint16_t FAIL = RED;      // a fault, an error, a run that was aborted
constexpr uint16_t WARN = YELLOW;   // a warning or notice; an inconclusive result
constexpr uint16_t VALUE = YELLOW;  // a measured or configured value; the address column of a dump
constexpr uint16_t STEP = CYAN;     // what the harness is doing right now; the heading of a test
constexpr uint16_t PROMPT = CYAN;   // what the operator is asked to do
constexpr uint16_t DATA = CYAN;     // bytes read from the Model I: checksums, the hex of a dump

// The ink to use on this display: the one asked for, or white where the
// display would draw it in the background colour. The monochrome panels turn
// every dark colour into black - red and magenta among them - which made each
// ERROR and FAIL line invisible there.
inline uint16_t legible(uint16_t ink) {
  return M1Shield.convertColor(ink) == M1Shield.convertColor(BACKGROUND) ? WHITE : ink;
}

// A legible ink in the display's own colour format, for drawing with
// Adafruit_GFX. Not for backgrounds: a background is meant to be the
// background colour.
inline uint16_t device(uint16_t ink) {
  return M1Shield.convertColor(legible(ink));
}

}  // namespace Ink

// Sets the colour of the text a console prints next.
inline void setInk(ConsoleScreen &console, uint16_t ink) {
  console.setTextColor(Ink::legible(ink));
}

#endif  // CONSOLE_STYLE_H
