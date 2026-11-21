#include "./WelcomeConsole.h"

#include <Arduino.h>

#include "../AutoForward.h"
#include "../ConsoleStyle.h"
#include "../ScreenFactory.h"
#include "../globals.h"
#include "./DiagnosticConsole.h"

WelcomeConsole::WelcomeConsole() : ConsoleScreen() {
  setTitleF(F("Test Harness"));

  clearButtonItems();
}

void WelcomeConsole::loop() {
  ConsoleScreen::loop();
  autoForwardIfDue(_autoForward, *this);  // may delete this screen: keep it last
}

void WelcomeConsole::_executeOnce() {
  cls();
  setInk(*this, Ink::GREEN);
  setTextSize(2);
  println(F("TRS-80 MODEL 1"));
  println();

  setTextSize(1);
  setInk(*this, Ink::TEXT);
  println(F("This test harness verifies individual"));
  println(F("features of the TRS-80 Model 1."));
  println();

  println(F("The Arduino must be attached to"));
  println(F("the Model 1 through the edge connector"));
  println();

  setInk(*this, Ink::WARN);
  println(F("Tests overwrite the Model I's memory."));
  println(powerCycleNotice());
  println();

  setInk(*this, Ink::TEXT);
  println(F("More info available at:"));
  setInk(*this, Ink::YELLOW);
  println(F("www.github.com/RetroStack/"));
  println(F("TRS-80-Model-I-Test-Harness"));
  println();

  setInk(*this, Ink::TEXT);
  println(F("In the next screen, basic"));
  println(F("functionality will be tested to"));
  println(F("ensure communication with the"));
  println(F("Model 1 is possible."));
  println();

  println(F("Should there be an issue, a"));
  println(F("revision selector will help"));
  println(F("identify potential offending"));
  println(F("components or traces."));
  println();

  setInk(*this, Ink::PROMPT);
  println(F("Press any key to start the"));
  println(F("high-level diagnostics."));
  println();

  _autoForward.arm(millis(), BOOT_AUTO_FORWARD_MS);
}

Screen* WelcomeConsole::actionTaken(ActionTaken action, int8_t offsetX, int8_t offsetY) {
  if (action & BUTTON_ANY) {
    return makeScreen<DiagnosticConsole>();
  }

  return nullptr;
}
