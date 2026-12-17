#ifndef CONSOLE_ACCESS_H
#define CONSOLE_ACCESS_H

// What several consoles do alike, written once.
//
// Each console of the harness is a class of its own, and a function they
// share as members would be copied into each of them (and a base class
// between ConsoleScreen and them would take a table of virtual functions in
// static RAM, which the OLED images do not have). So these are free
// functions, and ConsoleAccess lends them the protected members they need.

#include <ConsoleScreen.h>
#include <M1Shield.h>

#include "./StatusLed.h"

// What the library keeps protected in ConsoleScreen, for the functions
// below: ConsoleAccess::drawFooter(console). Never constructed - so it has no
// table of virtual functions to take static RAM - and named only to take the
// addresses of the console's protected members, the way C++ allows from
// outside.
//
// This is the one way the sketch reaches a protected member of the library:
// a struct derived from the library's class, never made, with a static
// function for each member it lends, so that no caller spells a member
// pointer. MenuAccess (Texts.cpp), LoggerAccess (Log.cpp) and ScreenKind
// (M1TestHarness.ino) are the others, each kept where it is used.
struct ConsoleAccess : ConsoleScreen {
  static void drawFooter(ConsoleScreen& console) {
    (console.*&ConsoleAccess::_drawFooter)();
  }
};

// close() of a console that lights the status LED while it tests: the LED
// off, then the console closed.
__attribute__((noinline)) inline void closeLedOff(ConsoleScreen& console) {
  StatusLed::off();
  console.ConsoleScreen::close();
}

// A footer of `count` hints, drawn at once.
__attribute__((noinline)) inline void showHints(ConsoleScreen& console,
                                                const __FlashStringHelper* const* hints,
                                                uint8_t count) {
  console.setButtonItemsF(hints, count);
  ConsoleAccess::drawFooter(console);
  M1Shield.display();
}

// A footer of one hint, for what MENU does now, drawn at once.
__attribute__((noinline)) inline void showOneHint(ConsoleScreen& console,
                                                  const __FlashStringHelper* hint) {
  showHints(console, &hint, 1);
}

#endif  // CONSOLE_ACCESS_H
