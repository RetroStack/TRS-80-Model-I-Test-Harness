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
  autoForwardIfDue(_autoForward, *this,
                   BUTTON_SELECT);  // last: the screen it asks for follows loop()
}

// One page on a 320 x 240 panel: a heading and at most 17 lines. On a panel
// 128 pixels high or lower only what the operator has to know to go on, in
// the five lines of 21 characters a page that can wait holds there
// (Paging::pageLines()): a sixth would wait for a button before the timer
// is armed, and MENU would only turn the page.
void WelcomeConsole::_executeOnce() {
  static_assert(BOOT_AUTO_FORWARD_MS == 5000, "the texts below say 5 seconds");

  Paging::newPage(*this);
  // What both layouts show.
  const PackedText harness = TX("Test Harness ");
  const PackedText overwrites = TX("Tests overwrite the Model I's memory.");
  if (isSmallDisplay()) {
    setTextInk(*this);
    printText(*this, harness);
    println(reinterpret_cast<const __FlashStringHelper*>(GlobalsClass::VERSION));
    printWrappedIn(*this, Ink::WARN, overwrites);
    printWrappedIn(*this, Ink::PROMPT, TX("Target, bus check in 5 s. MENU: main menu."));
    _autoForward.arm(millis(), BOOT_AUTO_FORWARD_MS);
    return;
  }

  setInk(*this, Ink::GREEN);
  setTextSize(2);
  printLine(*this, TX("TRS-80 Model I"));

  setTextSize(1);
  setTextInk(*this);
  printText(*this, harness);
  println(reinterpret_cast<const __FlashStringHelper*>(GlobalsClass::VERSION));
  println();
  printWrapped(*this, TX("Tests the Model I through its edge connector, one feature at a time."));
  println();

  printWrappedIn(*this, Ink::WARN, overwrites);
  printWrapped(*this, Text::powerCycleNotice());
  println();

  // What happens next, and that it needs the operator: the RESET step of
  // the bus check is easy to miss when it comes as a surprise.
  printWrappedIn(*this, Ink::TEXT,
                 TX("Next: Target says what is on the cable, then the bus check asks you to "
                    "press RESET on the Model I."));
  println();

  printWrappedIn(*this, Ink::PROMPT, TX("They start in 5 seconds, or on a button."));
  printWrapped(*this, TX("MENU: main menu, without them."));
  println();

  setTextInk(*this);
  printLine(*this, Text::repositoryHost());
  printLine(*this, Text::repositoryName());

  _autoForward.arm(millis(), BOOT_AUTO_FORWARD_MS);
}

// MENU leads past the start-up checks - Target, the bus check, hardware
// detection - straight to the main menu: for a harness that is not plugged
// in, or a Model I whose bus is not to be taken yet. Nothing is detected
// then, and the target stays not set; the screens that need a setting say
// so. Every other button opens Target, as the timer does.
Screen* WelcomeConsole::actionTaken(ActionTaken action, int8_t offsetX, int8_t offsetY) {
  if (action & BUTTON_MENU) {
    logInfo(TX("Boot: start-up checks skipped by the operator, target %S"),
            Globals.getTargetString());
    return makeScreen<MainMenu>();
  }

  if (action & BUTTON_ANY) {
    return makeScreen<TargetConsole>();
  }

  return nullptr;
}
