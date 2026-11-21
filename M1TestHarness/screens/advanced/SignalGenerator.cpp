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
  switch (index) {
    case ITEM_DATA:  // Data
      hazard = AdvancedSignals.hazardOfNextDataPress();
      break;
    case ITEM_READ:  // Read Signal
      hazard = AdvancedSignals.hazardOfNextPress(GeneratorLine::RD);
      break;
    case ITEM_WRITE:  // Write Signal
      hazard = AdvancedSignals.hazardOfNextPress(GeneratorLine::WR);
      break;
    case ITEM_IN:  // In Signal
      hazard = AdvancedSignals.hazardOfNextPress(GeneratorLine::IN);
      break;
    case ITEM_OUT:  // Out Signal
      hazard = AdvancedSignals.hazardOfNextPress(GeneratorLine::OUT);
      break;
    default:
      break;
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
    case ITEM_TEST_SIGNAL:  // Test Signal
      _toggleTestSignal();
      return nullptr;
    case ITEM_ADDRESS:  // Address
      _toggleAddressMode();
      return nullptr;
    case ITEM_ADDRESS_COUNT:  // Address Count
      _toggleAddressCountDuration();
      return nullptr;
    case ITEM_DATA:  // Data
      _toggleDataMode();
      return nullptr;
    case ITEM_DATA_COUNT:  // Data Count
      _toggleDataCountDuration();
      return nullptr;
    case ITEM_RAS:  // RAS Signal
      _toggleRasSignal();
      return nullptr;
    case ITEM_CAS:  // CAS Signal
      _toggleCasSignal();
      return nullptr;
    case ITEM_MUX:  // MUX Signal
      _toggleMuxSignal();
      return nullptr;
    case ITEM_READ:  // Read Signal
      _toggleReadSignal();
      return nullptr;
    case ITEM_WRITE:  // Write Signal
      _toggleWriteSignal();
      return nullptr;
    case ITEM_IN:  // In Signal
      _toggleInSignal();
      return nullptr;
    case ITEM_OUT:  // Out Signal
      _toggleOutSignal();
      return nullptr;
    case ITEM_WAIT:  // Wait Signal
      _toggleWaitSignal();
      return nullptr;
    case ITEM_INTERRUPT:  // Interrupt Signal
      _toggleInterruptSignal();
      return nullptr;

    case ITEM_BACK:  // Back to menu
      return makeScreen<AdvancedMenu>();

    default:
      return nullptr;
  }
}

const __FlashStringHelper *SignalGenerator::_getMenuItemConfigValueF(uint8_t index) {
  if (_pendingIndex == (int8_t)index) {
    return F("Again?");  // waiting for the second press, see _confirmPress()
  }

  switch (index) {
    case ITEM_TEST_SIGNAL:  // Test Signal
      return AdvancedSignals.isTestSignalActive() ? F("Active") : F("Inactive");
    case ITEM_ADDRESS:  // Address
      return AdvancedSignals.getAddressPatternString();
    case ITEM_ADDRESS_COUNT:  // Address Count
      return AdvancedSignals.getAddressCountDurationString();
    case ITEM_DATA:  // Data
      return AdvancedSignals.getDataPatternString();
    case ITEM_DATA_COUNT:  // Data Count
      return AdvancedSignals.getDataCountDurationString();
    case ITEM_RAS:  // RAS Signal
      return AdvancedSignals.getLineDriveString(GeneratorLine::RAS);
    case ITEM_CAS:  // CAS Signal
      return AdvancedSignals.getLineDriveString(GeneratorLine::CAS);
    case ITEM_MUX:  // MUX Signal
      return AdvancedSignals.getLineDriveString(GeneratorLine::MUX);
    case ITEM_READ:  // Read Signal
      return AdvancedSignals.getLineDriveString(GeneratorLine::RD);
    case ITEM_WRITE:  // Write Signal
      return AdvancedSignals.getLineDriveString(GeneratorLine::WR);
    case ITEM_IN:  // In Signal
      return AdvancedSignals.getLineDriveString(GeneratorLine::IN);
    case ITEM_OUT:  // Out Signal
      return AdvancedSignals.getLineDriveString(GeneratorLine::OUT);
    case ITEM_WAIT:  // Wait Signal
      return AdvancedSignals.getLineDriveString(GeneratorLine::WAIT);
    case ITEM_INTERRUPT:  // Interrupt Signal
      return AdvancedSignals.getLineDriveString(GeneratorLine::INT);
    default:
      return nullptr;
  }
}

bool SignalGenerator::_isMenuItemEnabled(uint8_t index) const {
  switch (index) {
    case ITEM_TEST_SIGNAL:   // Test Signal - always enabled
    case ITEM_WAIT:  // Wait Signal - always enabled
    case ITEM_INTERRUPT:  // Interrupt Signal - always enabled
      return true;
    case ITEM_ADDRESS_COUNT:
      if (!AdvancedSignals.isTestSignalActive())
        return false;
      return AdvancedSignals.addressPattern() == SignalRules::BusPattern::COUNT_UP;
    case ITEM_DATA_COUNT:
      if (!AdvancedSignals.isTestSignalActive())
        return false;
      return AdvancedSignals.dataPattern() == SignalRules::BusPattern::COUNT_UP;
    default:
      // All other items require test signal to be active
      return AdvancedSignals.isTestSignalActive();
  }
}

// Toggle methods implementation
void SignalGenerator::_toggleAddressMode() {
  AdvancedSignals.toggleAddressPattern();
  refreshMenu();
}

void SignalGenerator::_toggleAddressCountDuration() {
  AdvancedSignals.toggleAddressCountDuration();
  refreshMenu();
}

void SignalGenerator::_toggleDataMode() {
  AdvancedSignals.toggleDataPattern();
  refreshMenu();
}

void SignalGenerator::_toggleDataCountDuration() {
  AdvancedSignals.toggleDataCountDuration();
  refreshMenu();
}

void SignalGenerator::_toggleRasSignal() {
  AdvancedSignals.toggleLineDrive(GeneratorLine::RAS);
  refreshMenu();
}

void SignalGenerator::_toggleCasSignal() {
  AdvancedSignals.toggleLineDrive(GeneratorLine::CAS);
  refreshMenu();
}

void SignalGenerator::_toggleMuxSignal() {
  AdvancedSignals.toggleLineDrive(GeneratorLine::MUX);
  refreshMenu();
}

void SignalGenerator::_toggleReadSignal() {
  AdvancedSignals.toggleLineDrive(GeneratorLine::RD);
  refreshMenu();
}

void SignalGenerator::_toggleWriteSignal() {
  AdvancedSignals.toggleLineDrive(GeneratorLine::WR);
  refreshMenu();
}

void SignalGenerator::_toggleInSignal() {
  AdvancedSignals.toggleLineDrive(GeneratorLine::IN);
  refreshMenu();
}

void SignalGenerator::_toggleOutSignal() {
  AdvancedSignals.toggleLineDrive(GeneratorLine::OUT);
  refreshMenu();
}

void SignalGenerator::_toggleWaitSignal() {
  AdvancedSignals.toggleLineDrive(GeneratorLine::WAIT);
  refreshMenu();
}

void SignalGenerator::_toggleInterruptSignal() {
  AdvancedSignals.toggleLineDrive(GeneratorLine::INT);
  refreshMenu();
}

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
