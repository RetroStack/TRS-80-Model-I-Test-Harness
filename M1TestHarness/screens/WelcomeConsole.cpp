#include "./WelcomeConsole.h"

#include <Arduino.h>

#include "../AutoForward.h"
#include "../ConsoleStyle.h"
#include "../ScreenFactory.h"
#include "../Texts.h"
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
  println(F("TRS-80 Model I"));
  println();

  setTextSize(1);
  setInk(*this, Ink::TEXT);
  println(F("This test harness verifies individual"));
  println(F("features of the TRS-80 Model I."));
  println();

  println(F("The Arduino must be attached to"));
  println(F("the Model I through the edge connector"));
  println();

  setInk(*this, Ink::WARN);
  println(F("Tests overwrite the Model I's memory."));
  println(powerCycleNotice());
  println();

  setInk(*this, Ink::TEXT);
  println(F("More info available at:"));
  setInk(*this, Ink::YELLOW);
  println(Text::repositoryHost());
  println(Text::repositoryName());
  println();

  setInk(*this, Ink::TEXT);
  println(F("In the next screen, basic"));
  println(F("functionality will be tested to"));
  println(F("ensure communication with the"));
  println(F("Model I is possible."));
  println();

  println(F("Should there be an issue, the"));
  println(F("result names the lines to check."));
  println();

  setInk(*this, Ink::PROMPT);
  println(F("Press any button to start the"));
  println(F("bus check."));
  println();

  _autoForward.arm(millis(), BOOT_AUTO_FORWARD_MS);
}

Screen* WelcomeConsole::actionTaken(ActionTaken action, int8_t offsetX, int8_t offsetY) {
  if (action & BUTTON_ANY) {
    return makeScreen<DiagnosticConsole>();
  }

  return nullptr;
}
