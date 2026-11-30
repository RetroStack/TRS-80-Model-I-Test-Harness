#include "./WelcomeConsole.h"

#include <Arduino.h>

#include "../AutoForward.h"
#include "../ConsoleStyle.h"
#include "../CountOf.h"
#include "../ScreenFactory.h"
#include "../Texts.h"
#include "../globals.h"
#include "./MainMenu.h"
#include "./target/TargetConsole.h"

WelcomeConsole::WelcomeConsole() : ConsoleScreen() {
  setTitleF(F("Test Harness"));

  const __FlashStringHelper* buttons[] = {F("M:Main menu"), F("Any:Start")};
  setButtonItemsF(buttons, countOf(buttons));
}

void WelcomeConsole::loop() {
  ConsoleScreen::loop();
  // By itself the screen continues the way every button but MENU does: to
  // Target, and from there to the bus check.
  autoForwardIfDue(_autoForward, *this, BUTTON_SELECT);  // may delete this screen: keep it last
}

// One page on a 320 x 240 panel: a heading and at most 17 lines. On a panel
// 128 pixels high or lower - six lines of 21 characters - only what the
// operator has to know to go on.
void WelcomeConsole::_executeOnce() {
  static_assert(BOOT_AUTO_FORWARD_MS == 5000, "the texts below say 5 seconds");

  cls();
  // What both layouts show.
  const __FlashStringHelper* harness = F("Test Harness ");
  const __FlashStringHelper* overwrites = F("Tests overwrite the Model I's memory.");
  if (isSmallDisplay()) {
    setInk(*this, Ink::TEXT);
    print(harness);
    println(reinterpret_cast<const __FlashStringHelper*>(GlobalsClass::VERSION));
    setInk(*this, Ink::WARN);
    printWrapped(*this, overwrites);
    setInk(*this, Ink::PROMPT);
    printWrapped(*this, F("Target, then bus check, in 5 s. MENU: main menu."));
    _autoForward.arm(millis(), BOOT_AUTO_FORWARD_MS);
    return;
  }

  setInk(*this, Ink::GREEN);
  setTextSize(2);
  println(F("TRS-80 Model I"));

  setTextSize(1);
  setInk(*this, Ink::TEXT);
  print(harness);
  println(reinterpret_cast<const __FlashStringHelper*>(GlobalsClass::VERSION));
  println();
  printWrapped(*this, F("Tests the Model I through its edge connector, one feature at a time."));
  println();

  setInk(*this, Ink::WARN);
  printWrapped(*this, overwrites);
  printWrapped(*this, powerCycleNotice());
  println();

  // What happens next, and that it needs the operator: the RESET step of
  // the bus check is easy to miss when it comes as a surprise.
  setInk(*this, Ink::TEXT);
  printWrapped(*this, F("Next: Target says what is on the cable, then the bus check asks you to "
                        "press RESET on the Model I."));
  println();

  setInk(*this, Ink::PROMPT);
  printWrapped(*this, F("They start in 5 seconds, or on a button."));
  printWrapped(*this, F("MENU: main menu, without them."));
  println();

  setInk(*this, Ink::TEXT);
  println(Text::repositoryHost());
  println(Text::repositoryName());

  _autoForward.arm(millis(), BOOT_AUTO_FORWARD_MS);
}

// MENU leads past the start-up checks - Target, the bus check, hardware
// detection - straight to the main menu: for a harness that is not plugged
// in, or a Model I whose bus is not to be taken yet. Nothing is detected
// then, and the target stays not set; the screens that need a setting say
// so. Every other button opens Target, as the timer does.
Screen* WelcomeConsole::actionTaken(ActionTaken action, int8_t offsetX, int8_t offsetY) {
  if (action & BUTTON_MENU) {
    Globals.logger.infoF(F("Boot: start-up checks skipped by the operator, target %S"),
                         Globals.getTargetString());
    return makeScreen<MainMenu>();
  }

  if (action & BUTTON_ANY) {
    return makeScreen<TargetConsole>();
  }

  return nullptr;
}
