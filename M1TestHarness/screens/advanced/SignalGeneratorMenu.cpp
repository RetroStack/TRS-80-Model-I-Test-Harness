#include "./SignalGeneratorMenu.h"

#include <Arduino.h>

#include "../../Buttons.h"
#include "../../CountOf.h"
#include "../../ScreenFactory.h"
#include "../../Texts.h"
#include "../../globals.h"
#include "./AdvancedMenu.h"
#include "./AdvancedSignalController.h"

using SignalRules::GeneratorSetting;
using SignalRules::SignalHazard;

SignalGeneratorMenu::SignalGeneratorMenu() : MenuScreen() {
  _shownAt = 0;
  _shownAddress = 0;
  _shownWalk = 0;
  _shownData = 0;
  _valueText[0] = '\0';

  setMenuFooter(*this);
  setTitleF(ScreenName::signalGen());

  // A row for each setting, in the controller's order, under the name the
  // log and the other screens use. (The menu copies the list.)
  const __FlashStringHelper* menuItems[SignalRules::GENERATOR_SETTING_COUNT];
  for (uint8_t i = 0; i < SignalRules::GENERATOR_SETTING_COUNT; i++) {
    menuItems[i] = AdvancedSignalController::settingName((GeneratorSetting)i);
  }
  setMenuItemsF(menuItems, countOf(menuItems));
}

void SignalGeneratorMenu::loop() {
  // Call parent loop first
  MenuScreen::loop();
  showMenuPage(*this, ScreenName::signalGen(), SignalRules::GENERATOR_SETTING_COUNT, _titlePage);

  // Let the global signal controller handle timing and signal updates
  AdvancedSignals.loop();

  // An unanswered confirmation lapses, and the row shows its value again.
  if (_pending.lapsed(millis())) {
    refreshMenu();
  }

  // A moving bus shows where it is (_showsLive()): the menu is redrawn when
  // its value has changed, at most every LIVE_VALUE_MS.
  const uint32_t now = millis();
  const uint16_t address = AdvancedSignals.currentAddressValue();
  const uint8_t data = AdvancedSignals.currentDataValue();
  const uint8_t walk = AdvancedSignals.walkAllStep();
  const bool changed = (_showsLive(GeneratorSetting::ADDRESS) && address != _shownAddress) ||
                       (_showsLive(GeneratorSetting::DATA) && data != _shownData) ||
                       (_showsLive(GeneratorSetting::WALK_ALL) && walk != _shownWalk);
  if (changed && !Timing::elapsed(now, _shownAt, LIVE_VALUE_MS)) {
    return;  // shown at the next redraw
  }
  if (changed) {
    refreshMenu();
    _shownAt = now;
  }
  _shownAddress = address;
  _shownData = data;
  _shownWalk = walk;
}

// A moving bus shows its value on its row while it steps once a second or
// slower. The shorter steps are for the oscilloscope, which shows every one:
// a redraw of the menu takes about as long as such a step on a large panel,
// and the bus would step only between redraws. The row says the pattern.
bool SignalGeneratorMenu::_showsLive(GeneratorSetting setting) {
  if (setting == GeneratorSetting::WALK_ALL) {
    return AdvancedSignals.isWalkingAll() &&
           SignalRules::countPeriodMs(AdvancedSignals.option(GeneratorSetting::ADDRESS_STEP)) >=
               1000;
  }
  if (setting == GeneratorSetting::ADDRESS) {
    return SignalRules::isMovingPattern(AdvancedSignals.addressPattern()) &&
           SignalRules::countPeriodMs(AdvancedSignals.option(GeneratorSetting::ADDRESS_STEP)) >=
               1000;
  }
  if (setting == GeneratorSetting::DATA) {
    return SignalRules::isMovingPattern(AdvancedSignals.dataPattern()) &&
           SignalRules::countPeriodMs(AdvancedSignals.option(GeneratorSetting::DATA_STEP)) >= 1000;
  }
  return false;
}

// Asserting a write strobe, or driving the data bus against the Model I, takes
// two presses: the first arms the row, which then reads "Again?", and a second
// one within ConfirmWindow::WINDOW_MS goes ahead. Nothing is blocked. A row
// value is used because the library draws neither its confirm dialog nor its
// notifications on small displays. Returns true when the press may proceed.
bool SignalGeneratorMenu::_confirmPress(GeneratorSetting setting, uint8_t option) {
  const SignalHazard hazard = AdvancedSignals.hazardOf(setting, option);
  const uint8_t row = (uint8_t)setting;

  if (hazard != SignalHazard::NONE && _pending.waitsOn(row) && !pressIsDeliberate()) {
    return false;  // the stick that asked, still held: it does not answer
  }
  const bool answered = _pending.answers(row, option, millis());
  _pending.close();  // any press ends a pending confirmation
  if (hazard == SignalHazard::NONE || answered) {
    return true;
  }

  _pending.arm(row, option, millis());
  refreshMenu();

  const bool isWrite = hazard == SignalHazard::WRITE_STROBE;
  Globals.logger.warnF(isWrite ? F("SigGen: write strobe, press again to assert")
                               : F("SigGen: data bus conflict, press again to drive"));
  notifyIfShown(*this, isWrite ? F("Again: write strobe") : F("Again: bus conflict"),
                ConfirmWindow::WINDOW_MS);
  return false;
}

Screen* SignalGeneratorMenu::_getSelectedMenuItemScreen(int index) {
  if (index == ITEM_BACK) {
    return makeScreen<AdvancedMenu>();
  }
  if (index < 0 || index >= SignalRules::GENERATOR_SETTING_COUNT) {
    return nullptr;  // not a row of this menu
  }

  // A press chooses the next option of the row's setting.
  const GeneratorSetting setting = (GeneratorSetting)index;
  const uint8_t next = SignalRules::nextOption(setting, AdvancedSignals.option(setting));
  if (!_confirmPress(setting, next)) {
    return nullptr;
  }
  const __FlashStringHelper* notice = AdvancedSignals.choose(setting, next);
  refreshMenu();
  if (notice != nullptr) {
    notifyIfShown(*this, notice);
  }
  return nullptr;
}

const __FlashStringHelper* SignalGeneratorMenu::_getMenuItemConfigValueF(uint8_t index) {
  if (index >= SignalRules::GENERATOR_SETTING_COUNT) {
    return nullptr;
  }
  if (_pending.waitsOn(index)) {
    return F("Again?");  // waiting for the second press, see _confirmPress()
  }

  // A row that cannot be set now is greyed out, and its value says why: it
  // needs the bus (its line floats: without TEST* nothing is driven), or
  // Walk all sets it.
  const GeneratorSetting setting = (GeneratorSetting)index;
  if (!AdvancedSignals.available(setting)) {
    return AdvancedSignals.isWalkingAll() ? F("Walk") : F("needs TEST*");
  }

  // A moving bus shows its live value: see _getMenuItemConfigValue().
  if (_showsLive(setting)) {
    return nullptr;
  }
  return AdvancedSignals.valueName(setting);
}

// The rows whose value is not a fixed text: a moving bus shows its pattern
// and where it is, "Count 0x1234", "Sweep1 0x0100", "Walk0 0xFE", and Walk
// all the line it asserts, "A3", "RD*". The menu
// asks here when _getMenuItemConfigValueF() has nothing for a row, and draws
// the text before it asks for the next row.
const char* SignalGeneratorMenu::_getMenuItemConfigValue(uint8_t index) {
  const GeneratorSetting setting = (GeneratorSetting)index;
  if (!_showsLive(setting)) {
    return nullptr;
  }
  if (setting == GeneratorSetting::WALK_ALL) {
    AdvancedSignals.walkAllLineName(_valueText);  // "A3", "RD*"
    return _valueText;
  }
  if (setting == GeneratorSetting::ADDRESS) {
    snprintf_P(_valueText, sizeof(_valueText), PSTR("%S 0x%04X"),
               AdvancedSignals.valueName(setting), AdvancedSignals.currentAddressValue());
    return _valueText;
  }
  snprintf_P(_valueText, sizeof(_valueText), PSTR("%S 0x%02X"), AdvancedSignals.valueName(setting),
             AdvancedSignals.currentDataValue());
  return _valueText;
}

bool SignalGeneratorMenu::_isMenuItemEnabled(uint8_t index) const {
  return index < SignalRules::GENERATOR_SETTING_COUNT &&
         AdvancedSignals.available((GeneratorSetting)index);
}
