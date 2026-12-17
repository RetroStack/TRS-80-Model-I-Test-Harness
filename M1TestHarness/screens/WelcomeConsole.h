#ifndef WELCOME_CONSOLE_H
#define WELCOME_CONSOLE_H

#include <ConsoleScreen.h>

#include "../SettingsStore.h"
#include "../Timing.h"

// The first screen after the logo: what the harness is, that its tests
// overwrite the Model I's memory, and what comes next. It does not touch the
// Model I.
//
// It moves on to Target - and from there to the bus check - after five
// seconds or on a button. MENU leads past Target, the bus check and hardware
// detection, straight to the main menu.
//
// The settings kept in EEPROM (loadStoredSettings(), globals.h), as the
// start found them: where they were applied, the colour panels say what
// they are, in the line under the version; where they were invalid, every
// panel says so there, and the page waits for a button - the operator sets
// them again before a test runs. Where none were stored, nothing changes.
class WelcomeConsole : public ConsoleScreen {
 public:
  explicit WelcomeConsole(SettingsStore::Status stored);
  void loop() override;
  Screen* actionTaken(ActionTaken action, int8_t offsetX, int8_t offsetY) override;

 protected:
  void _executeOnce() override;

 private:
  OneShotTimer _autoForward;      // see AutoForward.h
  SettingsStore::Status _stored;  // what loadStoredSettings() found
};

#endif  // WELCOME_CONSOLE_H
