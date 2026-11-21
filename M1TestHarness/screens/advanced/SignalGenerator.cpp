#include "./SignalGenerator.h"

#include <Arduino.h>
#include <Model1.h>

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
  setMenuItemsF(menuItems, 14);

}

bool SignalGenerator::open() {
  // Start the Advanced Signal Controller
  AdvancedSignals.begin();

  // Call parent implementation
  return MenuScreen::open();
}

void SignalGenerator::close() {
  // Call parent implementation
  MenuScreen::close();

  // Note: We don't stop the AdvancedSignalController here because we want
  // the signal configuration to persist across screens in the Advanced menu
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
    case 3:  // Data
      hazard = AdvancedSignals.hazardOfNextPress(SignalLine::Data);
      break;
    case 8:  // Read Signal
      hazard = AdvancedSignals.hazardOfNextPress(SignalLine::Read);
      break;
    case 9:  // Write Signal
      hazard = AdvancedSignals.hazardOfNextPress(SignalLine::Write);
      break;
    case 10:  // In Signal
      hazard = AdvancedSignals.hazardOfNextPress(SignalLine::In);
      break;
    case 11:  // Out Signal
      hazard = AdvancedSignals.hazardOfNextPress(SignalLine::Out);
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
    case 0:  // Test Signal
      _toggleTestSignal();
      return nullptr;
    case 1:  // Address
      _toggleAddressMode();
      return nullptr;
    case 2:  // Address Count
      _toggleAddressCountDuration();
      return nullptr;
    case 3:  // Data
      _toggleDataMode();
      return nullptr;
    case 4:  // Data Count
      _toggleDataCountDuration();
      return nullptr;
    case 5:  // RAS Signal
      _toggleRasSignal();
      return nullptr;
    case 6:  // CAS Signal
      _toggleCasSignal();
      return nullptr;
    case 7:  // MUX Signal
      _toggleMuxSignal();
      return nullptr;
    case 8:  // Read Signal
      _toggleReadSignal();
      return nullptr;
    case 9:  // Write Signal
      _toggleWriteSignal();
      return nullptr;
    case 10:  // In Signal
      _toggleInSignal();
      return nullptr;
    case 11:  // Out Signal
      _toggleOutSignal();
      return nullptr;
    case 12:  // Wait Signal
      _toggleWaitSignal();
      return nullptr;
    case 13:  // Interrupt Signal
      _toggleInterruptSignal();
      return nullptr;

    case -1:  // Back to menu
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
    case 0:  // Test Signal
      return AdvancedSignals.isTestSignalActive() ? F("Active") : F("Inactive");
    case 1:  // Address
      return AdvancedSignals.getAddressModeString();
    case 2:  // Address Count
      return AdvancedSignals.getAddressCountDurationString();
    case 3:  // Data
      return AdvancedSignals.getDataModeString();
    case 4:  // Data Count
      return AdvancedSignals.getDataCountDurationString();
    case 5:  // RAS Signal
      return AdvancedSignals.getRasSignalModeString();
    case 6:  // CAS Signal
      return AdvancedSignals.getCasSignalModeString();
    case 7:  // MUX Signal
      return AdvancedSignals.getMuxSignalModeString();
    case 8:  // Read Signal
      return AdvancedSignals.getReadSignalModeString();
    case 9:  // Write Signal
      return AdvancedSignals.getWriteSignalModeString();
    case 10:  // In Signal
      return AdvancedSignals.getInSignalModeString();
    case 11:  // Out Signal
      return AdvancedSignals.getOutSignalModeString();
    case 12:  // Wait Signal
      return AdvancedSignals.getWaitSignalModeString();
    case 13:  // Interrupt Signal
      return AdvancedSignals.getInterruptSignalModeString();
    default:
      return nullptr;
  }
}

bool SignalGenerator::_isMenuItemEnabled(uint8_t index) const {
  switch (index) {
    case 0:   // Test Signal - always enabled
    case 12:  // Wait Signal - always enabled
    case 13:  // Interrupt Signal - always enabled
      return true;
    case 2:
      if (!AdvancedSignals.isTestSignalActive())
        return false;
      return AdvancedSignals.getAddressMode() == 5;  // Count mode is now 5
    case 4:
      if (!AdvancedSignals.isTestSignalActive())
        return false;
      return AdvancedSignals.getDataMode() == 5;  // Count mode is now 5
    default:
      // All other items require test signal to be active
      return AdvancedSignals.isTestSignalActive();
  }
}

// Toggle methods implementation
void SignalGenerator::_toggleAddressMode() {
  AdvancedSignals.toggleAddressMode();
  refreshMenu();
}

void SignalGenerator::_toggleAddressCountDuration() {
  AdvancedSignals.toggleAddressCountDuration();
  refreshMenu();
}

void SignalGenerator::_toggleDataMode() {
  AdvancedSignals.toggleDataMode();
  refreshMenu();
}

void SignalGenerator::_toggleDataCountDuration() {
  AdvancedSignals.toggleDataCountDuration();
  refreshMenu();
}

void SignalGenerator::_toggleRasSignal() {
  AdvancedSignals.toggleRasSignalMode();
  refreshMenu();
}

void SignalGenerator::_toggleCasSignal() {
  AdvancedSignals.toggleCasSignalMode();
  refreshMenu();
}

void SignalGenerator::_toggleMuxSignal() {
  AdvancedSignals.toggleMuxSignalMode();
  refreshMenu();
}

void SignalGenerator::_toggleReadSignal() {
  AdvancedSignals.toggleReadSignalMode();
  refreshMenu();
}

void SignalGenerator::_toggleWriteSignal() {
  AdvancedSignals.toggleWriteSignalMode();
  refreshMenu();
}

void SignalGenerator::_toggleInSignal() {
  AdvancedSignals.toggleInSignalMode();
  refreshMenu();
}

void SignalGenerator::_toggleOutSignal() {
  AdvancedSignals.toggleOutSignalMode();
  refreshMenu();
}

void SignalGenerator::_toggleWaitSignal() {
  AdvancedSignals.toggleWaitSignalMode();
  refreshMenu();
}

void SignalGenerator::_toggleInterruptSignal() {
  AdvancedSignals.toggleInterruptSignalMode();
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
