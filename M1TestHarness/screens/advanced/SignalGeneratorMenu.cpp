#include "./SignalGeneratorMenu.h"

#include <Arduino.h>

#include "../../Buttons.h"
#include "../../ControlLines.h"
#include "../../CountOf.h"
#include "../../ScreenFactory.h"
#include "../../Texts.h"
#include "../../globals.h"
#include "./AdvancedMenu.h"
#include "./AdvancedSignalController.h"

namespace {

// A hazardous press has to be repeated within this time to take effect.
const unsigned long SIGGEN_CONFIRM_WINDOW_MS = 3000;

// The refresh notice (on taking the bus) and the power-cycle notice (on
// giving it back) are each shown once per power-up.
bool siggenRefreshNoticeShown = false;
bool siggenPowerCycleNoticeShown = false;

}  // namespace

SignalGeneratorMenu::SignalGeneratorMenu() : MenuScreen() {
  _pendingIndex = -1;
  _pendingSince = 0;
  _shownAddress = 0;
  _shownData = 0;
  _valueText[0] = '\0';

  setMenuFooter(*this);
  setTitleF(ScreenName::signalGen());

  // A row that sets a line carries the line's name, the one the log and the
  // other screens use. The rows from ITEM_RAS on are the controller's lines,
  // in its order. (The menu copies the list.)
  static_assert(ITEM_COUNT - ITEM_RAS == GENERATOR_LINE_COUNT,
                "one menu row for each line of the generator");
  const __FlashStringHelper* menuItems[ITEM_COUNT];
  menuItems[ITEM_TEST_SIGNAL] = ControlLines::name(ControlLine::TEST);
  menuItems[ITEM_ADDRESS] = F("Addr");
  menuItems[ITEM_ADDRESS_COUNT] = F("Addr Step");
  menuItems[ITEM_DATA] = F("Data");
  menuItems[ITEM_DATA_COUNT] = F("Data Step");
  for (uint8_t i = ITEM_RAS; i < ITEM_COUNT; i++) {
    menuItems[i] = AdvancedSignalController::lineName(_lineOfItem(i));
  }
  setMenuItemsF(menuItems, countOf(menuItems));
}

// The line a menu row sets. For the rows from ITEM_RAS on only.
GeneratorLine SignalGeneratorMenu::_lineOfItem(int index) {
  return (GeneratorLine)(index - ITEM_RAS);
}

bool SignalGeneratorMenu::open() {
  // Start the Advanced Signal Controller. It is deliberately not stopped when
  // this screen closes: the signal configuration persists across the screens
  // of the Advanced menu, and leaving that menu ends it (AdvancedMenu).
  AdvancedSignals.begin();

  // Call parent implementation
  return MenuScreen::open();
}

void SignalGeneratorMenu::loop() {
  // Call parent loop first
  MenuScreen::loop();
  showMenuPage(*this, ScreenName::signalGen(), ITEM_COUNT, _titlePage);

  // Let the global signal controller handle timing and signal updates
  AdvancedSignals.loop();

  // An unanswered confirmation lapses, and the row shows its value again.
  if (_pendingIndex >= 0 && millis() - _pendingSince >= SIGGEN_CONFIRM_WINDOW_MS) {
    _pendingIndex = -1;
    refreshMenu();
  }

  // A counting bus shows where it is. Its value changes once per step - a
  // second at the fastest - and the menu is redrawn only then.
  const bool addressCounts = AdvancedSignals.addressPattern() == SignalRules::BusPattern::COUNT_UP;
  const bool dataCounts = AdvancedSignals.dataPattern() == SignalRules::BusPattern::COUNT_UP;
  const uint16_t address = AdvancedSignals.currentAddressValue();
  const uint8_t data = AdvancedSignals.currentDataValue();
  if ((addressCounts && address != _shownAddress) || (dataCounts && data != _shownData)) {
    refreshMenu();
  }
  _shownAddress = address;
  _shownData = data;
}

// Asserting a write strobe, or driving the data bus against the Model I, takes
// two presses: the first arms the row, which then reads "Again?", and a second
// one within SIGGEN_CONFIRM_WINDOW_MS goes ahead. Nothing is blocked. A row
// value is used because the library draws neither its confirm dialog nor its
// notifications on small displays. Returns true when the press may proceed.
bool SignalGeneratorMenu::_confirmPress(int index) {
  using SignalRules::SignalHazard;

  SignalHazard hazard = SignalHazard::None;
  if (index == ITEM_DATA) {
    hazard = AdvancedSignals.hazardOfNextDataPress();
  } else if (index >= ITEM_RAS && index < ITEM_COUNT) {
    hazard = AdvancedSignals.hazardOfNextPress(_lineOfItem(index));
  }

  if (hazard != SignalHazard::None && _pendingIndex == index && !pressIsDeliberate()) {
    return false;  // the stick that asked, still held: it does not answer
  }
  const bool armed = _pendingIndex == index && millis() - _pendingSince < SIGGEN_CONFIRM_WINDOW_MS;
  _pendingIndex = -1;  // any press ends a pending confirmation
  if (hazard == SignalHazard::None || armed) {
    return true;
  }

  _pendingIndex = (int8_t)index;
  _pendingSince = millis();
  refreshMenu();

  const bool isWrite = hazard == SignalHazard::WriteStrobe;
  Globals.logger.warnF(isWrite ? F("SigGen: write strobe, press again to assert")
                               : F("SigGen: data bus conflict, press again to drive"));
  if (!isSmallDisplay()) {
    notifyF(isWrite ? F("Again: write strobe") : F("Again: bus conflict"),
            SIGGEN_CONFIRM_WINDOW_MS);
  }
  return false;
}

Screen* SignalGeneratorMenu::_getSelectedMenuItemScreen(int index) {
  if (index >= 0 && !_confirmPress(index)) {
    return nullptr;
  }

  switch (index) {
    case ITEM_BACK:
      return makeScreen<AdvancedMenu>();
    case ITEM_TEST_SIGNAL:
      _toggleTestSignal();
      return nullptr;
    case ITEM_ADDRESS:
      AdvancedSignals.toggleAddressPattern();
      break;
    case ITEM_ADDRESS_COUNT:
      AdvancedSignals.toggleAddressCountDuration();
      break;
    case ITEM_DATA:
      AdvancedSignals.toggleDataPattern();
      break;
    case ITEM_DATA_COUNT:
      AdvancedSignals.toggleDataCountDuration();
      break;
    default:
      if (index < ITEM_RAS || index >= ITEM_COUNT) {
        return nullptr;  // not a row of this menu
      }
      AdvancedSignals.toggleLineDrive(_lineOfItem(index));
      break;
  }
  refreshMenu();
  return nullptr;
}

const __FlashStringHelper* SignalGeneratorMenu::_getMenuItemConfigValueF(uint8_t index) {
  if (_pendingIndex == (int8_t)index) {
    return F("Again?");  // waiting for the second press, see _confirmPress()
  }

  // A row that needs the bus cannot be set without it. It is greyed out, and
  // its value says why. (Its line floats: without TEST* nothing is driven.)
  // The two step rows keep their value: they are also greyed out while their
  // bus does not count.
  if (index != ITEM_ADDRESS_COUNT && index != ITEM_DATA_COUNT && !_isMenuItemEnabled(index)) {
    return F("needs TEST*");
  }

  switch (index) {
    case ITEM_TEST_SIGNAL:
      // LOW: the harness holds the Model I's bus.
      return AdvancedSignals.isTestSignalActive() ? F("LOW") : F("HIGH");
    case ITEM_ADDRESS:
      if (AdvancedSignals.addressPattern() == SignalRules::BusPattern::COUNT_UP) {
        return nullptr;  // the live value: see _getMenuItemConfigValue()
      }
      return AdvancedSignals.getAddressPatternString();
    case ITEM_ADDRESS_COUNT:
      return AdvancedSignals.getAddressCountDurationString();
    case ITEM_DATA:
      if (AdvancedSignals.dataPattern() == SignalRules::BusPattern::COUNT_UP) {
        return nullptr;
      }
      return AdvancedSignals.getDataPatternString();
    case ITEM_DATA_COUNT:
      return AdvancedSignals.getDataCountDurationString();
    default:
      if (index < ITEM_RAS || index >= ITEM_COUNT) {
        return nullptr;
      }
      return AdvancedSignals.getLineDriveString(_lineOfItem(index));
  }
}

// The rows whose value is not a fixed text: a counting bus shows its counter,
// "Count 0x1234". The menu asks here when _getMenuItemConfigValueF() has
// nothing for a row, and draws the text before it asks for the next row.
const char* SignalGeneratorMenu::_getMenuItemConfigValue(uint8_t index) {
  if (index == ITEM_ADDRESS &&
      AdvancedSignals.addressPattern() == SignalRules::BusPattern::COUNT_UP) {
    snprintf_P(_valueText, sizeof(_valueText), PSTR("Count 0x%04X"),
               AdvancedSignals.currentAddressValue());
    return _valueText;
  }
  if (index == ITEM_DATA && AdvancedSignals.dataPattern() == SignalRules::BusPattern::COUNT_UP) {
    snprintf_P(_valueText, sizeof(_valueText), PSTR("Count 0x%02X"),
               AdvancedSignals.currentDataValue());
    return _valueText;
  }
  return nullptr;
}

bool SignalGeneratorMenu::_isMenuItemEnabled(uint8_t index) const {
  switch (index) {
    case ITEM_TEST_SIGNAL:  // always
    case ITEM_WAIT:         // requests to the Z80: they do not need the bus
    case ITEM_INTERRUPT:
      return true;
    case ITEM_ADDRESS_COUNT:  // a count period only while that bus counts
      return AdvancedSignals.isTestSignalActive() &&
             AdvancedSignals.addressPattern() == SignalRules::BusPattern::COUNT_UP;
    case ITEM_DATA_COUNT:
      return AdvancedSignals.isTestSignalActive() &&
             AdvancedSignals.dataPattern() == SignalRules::BusPattern::COUNT_UP;
    default:
      // Everything else drives the bus, which needs the test signal.
      return AdvancedSignals.isTestSignalActive();
  }
}

// Taking and giving back the bus comes with a notice, each once per power-up.
void SignalGeneratorMenu::_toggleTestSignal() {
  const bool taking = !AdvancedSignals.isTestSignalActive();
  AdvancedSignals.toggleTestSignal();
  refreshMenu();

  // TEST* did not go LOW: the bus is not taken, the row still says HIGH, and
  // the log says why.
  if (taking && !AdvancedSignals.isTestSignalActive()) {
    if (!isSmallDisplay()) {
      notifyF(F("TEST* stays HIGH"));
    }
    return;
  }

  // The harness holds the bus here without refreshing DRAM (docs/constraints.md,
  // section 5). Say so the first time.
  if (AdvancedSignals.isTestSignalActive() && !siggenRefreshNoticeShown) {
    siggenRefreshNoticeShown = true;
    Globals.logger.warnF(F("SigGen: DRAM is not refreshed while TEST* is LOW"));
    if (!isSmallDisplay()) {
      notifyF(F("DRAM not refreshed"));
    }
  } else if (!AdvancedSignals.isTestSignalActive() && !siggenPowerCycleNoticeShown) {
    // The bus is back with the Z80, and the Model I's memory is not what it
    // was. Say what to do about it the first time.
    siggenPowerCycleNoticeShown = true;
    Globals.logger.warnF(F("SigGen: %S"), powerCycleNotice());
    if (!isSmallDisplay()) {
      notifyF(powerCycleShort());
    }
  }
}
