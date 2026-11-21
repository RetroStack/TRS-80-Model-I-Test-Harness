#include "./SignalGenerator.h"

#include <Arduino.h>

#include "../../CountOf.h"
#include "../../ScreenFactory.h"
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

SignalGenerator::SignalGenerator() : MenuScreen() {
  _pendingIndex = -1;
  _pendingSince = 0;

  setTitleF(F("Signal Generator"));

  // Create menu items dynamically - they'll be copied by _setMenuItems and these will be freed
  // automatically
  const __FlashStringHelper *menuItems[] = {
      F("Test Signal"), F("Address"),         F("Address Count"), F("Data"),
      F("Data Count"),  F("RAS Signal"),      F("CAS Signal"),    F("MUX Signal"),
      F("Read Signal"), F("Write Signal"),    F("In Signal"),     F("Out Signal"),
      F("Wait Signal"), F("Interrupt Signal")};
  static_assert(countOf(menuItems) == ITEM_COUNT, "menu items and Item enum differ");
  setMenuItemsF(menuItems, countOf(menuItems));

  // The rows from "RAS Signal" on are the controller's lines, in its order.
  static_assert(ITEM_COUNT - ITEM_RAS == GENERATOR_LINE_COUNT,
                "one menu row for each line of the generator");
}

// The line a menu row sets. For the rows from ITEM_RAS on only.
GeneratorLine SignalGenerator::_lineOfItem(int index) {
  return (GeneratorLine)(index - ITEM_RAS);
}

bool SignalGenerator::open() {
  // Start the Advanced Signal Controller. It is deliberately not stopped when
  // this screen closes: the signal configuration persists across the screens
  // of the Advanced menu, and leaving that menu ends it (AdvancedMenu).
  AdvancedSignals.begin();

  // Call parent implementation
  return MenuScreen::open();
}

void SignalGenerator::loop() {
  // Call parent loop first
  MenuScreen::loop();

  // Let the global signal controller handle timing and signal updates
  AdvancedSignals.loop();

  // An unanswered confirmation lapses, and the row shows its value again.
  if (_pendingIndex >= 0 && millis() - _pendingSince >= SIGGEN_CONFIRM_WINDOW_MS) {
    _pendingIndex = -1;
    refreshMenu();
  }
}

// Asserting a write strobe, or driving the data bus against the Model I, takes
// two presses: the first arms the row, which then reads "Again?", and a second
// one within SIGGEN_CONFIRM_WINDOW_MS goes ahead. Nothing is blocked. A row
// value is used because the library draws neither its confirm dialog nor its
// notifications on small displays. Returns true when the press may proceed.
bool SignalGenerator::_confirmPress(int index) {
  using SignalRules::SignalHazard;

  SignalHazard hazard = SignalHazard::None;
  if (index == ITEM_DATA) {
    hazard = AdvancedSignals.hazardOfNextDataPress();
  } else if (index >= ITEM_RAS && index < ITEM_COUNT) {
    hazard = AdvancedSignals.hazardOfNextPress(_lineOfItem(index));
  }

  const bool armed =
      _pendingIndex == index && millis() - _pendingSince < SIGGEN_CONFIRM_WINDOW_MS;
  _pendingIndex = -1;  // any press ends a pending confirmation
  if (hazard == SignalHazard::None || armed) {
    return true;
  }

  _pendingIndex = (int8_t)index;
  _pendingSince = millis();
  refreshMenu();

  const bool isWrite = hazard == SignalHazard::WriteStrobe;
  Globals.logger.warnF(isWrite ? F("Signal Generator: write strobe, press again to assert")
                               : F("Signal Generator: data bus conflict, press again to drive"));
  if (!isSmallDisplay()) {
    notifyF(isWrite ? F("Again: write strobe") : F("Again: bus conflict"),
            SIGGEN_CONFIRM_WINDOW_MS);
  }
  return false;
}

Screen *SignalGenerator::_getSelectedMenuItemScreen(int index) {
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

const __FlashStringHelper *SignalGenerator::_getMenuItemConfigValueF(uint8_t index) {
  if (_pendingIndex == (int8_t)index) {
    return F("Again?");  // waiting for the second press, see _confirmPress()
  }

  switch (index) {
    case ITEM_TEST_SIGNAL:
      return AdvancedSignals.isTestSignalActive() ? F("Active") : F("Inactive");
    case ITEM_ADDRESS:
      return AdvancedSignals.getAddressPatternString();
    case ITEM_ADDRESS_COUNT:
      return AdvancedSignals.getAddressCountDurationString();
    case ITEM_DATA:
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

bool SignalGenerator::_isMenuItemEnabled(uint8_t index) const {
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
void SignalGenerator::_toggleTestSignal() {
  AdvancedSignals.toggleTestSignal();
  refreshMenu();

  // The harness holds the bus here without refreshing DRAM (docs/constraints.md,
  // section 5). Say so the first time.
  if (AdvancedSignals.isTestSignalActive() && !siggenRefreshNoticeShown) {
    siggenRefreshNoticeShown = true;
    Globals.logger.warnF(F("Signal Generator: DRAM is not refreshed while Test Signal is active"));
    if (!isSmallDisplay()) {
      notifyF(F("DRAM not refreshed"));
    }
  } else if (!AdvancedSignals.isTestSignalActive() && !siggenPowerCycleNoticeShown) {
    // The bus is back with the Z80, and the Model I's memory is not what it
    // was. Say what to do about it the first time.
    siggenPowerCycleNoticeShown = true;
    Globals.logger.warnF(F("Signal Generator: %S"), powerCycleNotice());
    if (!isSmallDisplay()) {
      notifyF(powerCycleNotice());
    }
  }
}
