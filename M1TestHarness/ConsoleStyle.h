#ifndef CONSOLE_STYLE_H
#define CONSOLE_STYLE_H

// How a console's text looks: the colours text is drawn in, by what the text
// is (Ink), and what a console is set to and prints with them - setInk(),
// setAutoClearPaging(), inkOf() for a result, and numbers in hex
// (printHex(), printRange()).
//
// Screens name a role (Ink::FAIL), not a colour value. A role is the one
// place to change how that kind of text looks on every screen.
//
// Colour never carries the meaning by itself: monochrome panels show two
// colours, so a result is always also a word (PASS, FAIL, ERROR:).

#include <ConsoleScreen.h>
#include <M1Shield.h>

#include "./DisplayBasics.h"
#include "./Paging.h"
#include "./TextBuilder.h"
#include "./test_types.h"

namespace Ink {

// ---------------------------------------------------------------------------
// Hues, as RGB565 (DisplayBasics.h).
//
// A hue is used directly only where a colour identifies something rather
// than says what a text is: the oscilloscope's groups of signals, the LED's
// colours on the Help page, the welcome screen's name of the machine, the
// keyboard matrix's numbers. Every other text takes the ink of its role
// below - a prompt Ink::PROMPT, never the green of a PASS or the yellow of
// a warning (docs/conventions.md, 2.5).
// ---------------------------------------------------------------------------

constexpr uint16_t BLACK = DisplayBasics::BLACK;
constexpr uint16_t WHITE = DisplayBasics::WHITE;
constexpr uint16_t RED = DisplayBasics::RED;
constexpr uint16_t GREEN = DisplayBasics::GREEN;
constexpr uint16_t YELLOW = DisplayBasics::YELLOW;
constexpr uint16_t CYAN = DisplayBasics::CYAN;
constexpr uint16_t MAGENTA = DisplayBasics::MAGENTA;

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
constexpr uint16_t PROMPT = CYAN;   // what the operator is asked to do: a start's and a way back's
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
inline void setInk(ConsoleScreen& console, uint16_t ink) {
  console.setTextColor(Ink::legible(ink));
}

// setInk(console, Ink::TEXT): the call made most, in one place.
__attribute__((noinline)) inline void setTextInk(ConsoleScreen& console) {
  setInk(console, Ink::TEXT);
}

// Switches the console to PAGING_AUTO_CLEAR: the one spelling the screens
// use for it (Paging.h; check.sh rule 18).
inline void setAutoClearPaging(ConsoleScreen& console) {
  Paging::autoClear(console, PAGING_AUTO_CLEAR);
}

// The ink a result is printed in.
inline uint16_t inkOf(TestOutcome outcome) {
  if (outcome == TestOutcome::PASS) {
    return Ink::PASS;
  }
  return outcome == TestOutcome::FAIL ? Ink::FAIL : Ink::WARN;
}

// A value in hex: upper case and with leading zeros, `digits` of them. Two
// for a byte, four for an address or a checksum (docs/conventions.md, 2.2).
// Print's own HEX drops leading zeros: 0x0ABC comes out as "ABC".
inline void printHex(Print& out, uint16_t value, uint8_t digits) {
  for (uint8_t shift = (uint8_t)(4 * digits); shift != 0;) {
    shift = (uint8_t)(shift - 4);
    out.print(hexDigit((uint8_t)((value >> shift) & 0x0F)));
  }
}

// An address range, both ends in four digits: "4000-7FFF".
inline void printRange(Print& out, uint16_t first, uint16_t last) {
  printHex(out, first, 4);
  out.print('-');
  printHex(out, last, 4);
}

#endif  // CONSOLE_STYLE_H
