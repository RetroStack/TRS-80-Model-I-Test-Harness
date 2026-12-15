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

// Never constructed - so it has no table of virtual functions - and named
// only to take the addresses of the console's protected members:
// (console.*&ConsoleAccess::_drawFooter)().
struct ConsoleAccess : ConsoleScreen {
  using ConsoleScreen::_drawFooter;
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
  (console.*&ConsoleAccess::_drawFooter)();
  M1Shield.display();
}

// A footer of one hint, for what MENU does now, drawn at once.
__attribute__((noinline)) inline void showOneHint(ConsoleScreen& console,
                                                  const __FlashStringHelper* hint) {
  showHints(console, &hint, 1);
}

#endif  // CONSOLE_ACCESS_H
