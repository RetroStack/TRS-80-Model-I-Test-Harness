#include "./ShieldTestConsole.h"

#include <Arduino.h>
#include <M1Shield.h>

#include "../../ConsoleAccess.h"
#include "../../ConsoleStyle.h"
#include "../../CountOf.h"
#include "../../ScreenFactory.h"
#include "../../ShieldButtons.h"
#include "../../StatusLed.h"
#include "../../Texts.h"
#include "../../globals.h"
#include "../MainMenu.h"

namespace {

// How long the LED shows each of its colours.
constexpr unsigned long SHIELD_LED_COLOR_MS = 1000;
static_assert(SHIELD_LED_COLOR_MS == 1000, "the LED's line says 'a second each'");

// The joystick button, beside the direction in ShieldTestConsole::_joystick.
constexpr uint8_t SHIELD_JOYSTICK_PRESSED = 0x80;

// The shield's buttons among the inputs of an action.
uint8_t shieldButtonsOf(ActionTaken action) {
  uint8_t buttons = 0;
  buttons |= (action & BUTTON_MENU) ? (uint8_t)(1 << ShieldButtons::MENU) : 0;
  buttons |= (action & BUTTON_SELECT) ? (uint8_t)(1 << ShieldButtons::SELECT) : 0;
  buttons |= (action & BUTTON_UP) ? (uint8_t)(1 << ShieldButtons::UP) : 0;
  buttons |= (action & BUTTON_DOWN) ? (uint8_t)(1 << ShieldButtons::DOWN) : 0;
  buttons |= (action & BUTTON_LEFT) ? (uint8_t)(1 << ShieldButtons::LEFT) : 0;
  buttons |= (action & BUTTON_RIGHT) ? (uint8_t)(1 << ShieldButtons::RIGHT) : 0;
  return buttons;
}

// The ink of each look of a line of the small form, in the order of
// ShieldButtons::Look: a table in flash, where a switch would be one in RAM.
const uint16_t SHIELD_SMALL_FORM_INKS[] PROGMEM = {Ink::TEXT, Ink::WARN, Ink::PASS, Ink::PROMPT};
static_assert((uint8_t)ShieldButtons::Look::PROMPT == 3, "an ink for every look");

}  // namespace

ShieldTestConsole::ShieldTestConsole() : ConsoleScreen() {
  setTitleF(ScreenName::shieldTest());
  _taken = 0;
  _joystick = 0;
  _color = 0;
  _colorAt = 0;

  const __FlashStringHelper* buttons[] = {F("M twice:Back")};
  setButtonItemsF(buttons, countOf(buttons));
}

void ShieldTestConsole::_executeOnce() {
  // A live readout, drawn again on every change: it never waits for a page.
  setAutoClearPaging(*this);
  _colorAt = millis();
  StatusLed::showTestColor(_color);
  _show();
}

void ShieldTestConsole::loop() {
  ConsoleScreen::loop();

  // The levels of the buttons, as they are now. One that went down after
  // the library's poll shows once the library has handed its press over
  // (ShieldButtons::update()).
  uint8_t down = 0;
  down |= M1Shield.isMenuPressed() ? (uint8_t)(1 << ShieldButtons::MENU) : 0;
  down |= M1Shield.isSelectPressed() ? (uint8_t)(1 << ShieldButtons::SELECT) : 0;
  down |= M1Shield.isUpPressed() ? (uint8_t)(1 << ShieldButtons::UP) : 0;
  down |= M1Shield.isDownPressed() ? (uint8_t)(1 << ShieldButtons::DOWN) : 0;
  down |= M1Shield.isLeftPressed() ? (uint8_t)(1 << ShieldButtons::LEFT) : 0;
  down |= M1Shield.isRightPressed() ? (uint8_t)(1 << ShieldButtons::RIGHT) : 0;
  bool changed = ShieldButtons::update(_buttons, down, _taken);
  _taken = 0;

  // Without a joystick its inputs float: they are read only where one was
  // found at power-on.
  if (M1Shield.isJoystickActive()) {
    const uint8_t joystick =
        (uint8_t)((uint8_t)M1Shield.getJoystickDirection() |
                  (M1Shield.isJoystickPressed() ? SHIELD_JOYSTICK_PRESSED : 0));
    changed = changed || joystick != _joystick;
    _joystick = joystick;
  }

  // The screen is drawn again only when what it shows has changed.
  if (changed) {
    _show();
  }

  const unsigned long now = millis();
  if (now - _colorAt >= SHIELD_LED_COLOR_MS) {
    _colorAt = now;
    _color = (uint8_t)((_color + 1) % StatusLed::TEST_COLOR_COUNT);
    StatusLed::showTestColor(_color);
  }
}

void ShieldTestConsole::_show() {
  Paging::newPage(*this);

  // The small panels have room for the readings only, in a form of their
  // own (ShieldButtons.h).
  if (isSmallDisplay()) {
    const ShieldButtons::Stick stick = {M1Shield.isJoystickActive(),
                                        (uint8_t)(_joystick & (uint8_t)~SHIELD_JOYSTICK_PRESSED),
                                        (_joystick & SHIELD_JOYSTICK_PRESSED) != 0};
    char line[ShieldButtons::SMALL_LINE_SIZE];
    const uint8_t lines = ShieldButtons::smallLineCount(_buttons);
    for (uint8_t i = 0; i < lines; i++) {
      const ShieldButtons::Look look = ShieldButtons::smallLine(_buttons, stick, i, line);
      setInk(*this, pgm_read_word(&SHIELD_SMALL_FORM_INKS[(uint8_t)look]));
      println(line);
    }
    setTextInk(*this);
    return;
  }

  char names[ShieldButtons::NAMES_SIZE];
  setTextInk(*this);
  printWrapped(*this, TX("Press every button. Each is shown while it is down."));
  println();

  printText(*this, TX("Down: "));
  ShieldButtons::formatNames(_buttons.down, names);
  setInk(*this, Ink::VALUE);
  println(names);

  setTextInk(*this);
  printText(*this, TX("Seen: "));
  print(ShieldButtons::count(_buttons.seen));
  printText(*this, TX(" of "));
  println(ShieldButtons::COUNT);

  if (ShieldButtons::allSeen(_buttons)) {
    printLineIn(*this, Ink::PASS, TX("All six buttons seen."));
  } else {
    setInk(*this, Ink::WARN);
    printText(*this, TX("Not yet: "));
    ShieldButtons::formatNames(ShieldButtons::missing(_buttons), names);
    println(names);
  }

  setTextInk(*this);
  printText(*this, TX("Joystick: "));
  if (M1Shield.isJoystickActive()) {
    print((const __FlashStringHelper*)ShieldButtons::directionName(
        (uint8_t)(_joystick & (uint8_t)~SHIELD_JOYSTICK_PRESSED)));
    println((_joystick & SHIELD_JOYSTICK_PRESSED) != 0 ? F(", pressed") : F(""));
  } else {
    printLine(*this, TX("none found at power-on"));
  }
  println();
  printWrapped(*this, TX("LED: red, green, blue, yellow, magenta, cyan, white - a second each."));

  printLineIn(*this, Ink::PROMPT, TX("MENU twice: back."));
  setTextInk(*this);
}

Screen* ShieldTestConsole::actionTaken(ActionTaken action, int8_t offsetX, int8_t offsetY) {
  // Counted in loop(), which follows at once in the same pass.
  _taken = (uint8_t)(_taken | shieldButtonsOf(action));

  // The first press of MENU is the test of that button.
  if ((action & BUTTON_MENU) && ShieldButtons::menuLeaves(_buttons)) {
    return makeScreen<MainMenu>();
  }
  return nullptr;
}

void ShieldTestConsole::close() {
  // The press that leaves is one of them.
  ShieldButtons::update(_buttons, 0, _taken);

  // What a report about a button that does not work needs.
  if (ShieldButtons::allSeen(_buttons)) {
    logInfo(TX("Shield: buttons seen=%u of %u"), ShieldButtons::COUNT, ShieldButtons::COUNT);
  } else {
    char names[ShieldButtons::NAMES_SIZE];
    ShieldButtons::formatNames(ShieldButtons::missing(_buttons), names);
    logWarn(TX("Shield: buttons seen=%u of %u, not seen: %s"), ShieldButtons::count(_buttons.seen),
            ShieldButtons::COUNT, names);
  }

  closeLedOff(*this);
}
