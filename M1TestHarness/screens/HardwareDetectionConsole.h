#ifndef HARDWARE_DETECTION_CONSOLE_H
#define HARDWARE_DETECTION_CONSOLE_H

#include <ConsoleScreen.h>

#include "../Detection.h"
#include "../Timing.h"

class HardwareDetectionConsole : public ConsoleScreen {
 public:
  HardwareDetectionConsole();
  void loop() override;
  void close() override;
  Screen* actionTaken(ActionTaken action, int8_t offsetX, int8_t offsetY) override;

 protected:
  void _executeOnce() override;

 private:
  struct Io;  // the Model I through the library; defined in the .cpp

  void _detectLowerCaseMod();
  void _detectDRAMSize();
  void _displayResults();

  // What this run found, for _displayResults().
  bool _probed;       // the bus was available and the probes ran
  bool _dramAssumed;  // no DRAM answered; the configured size is an assumption
  Detection::DramSize _dram;
  Detection::LowerCaseProbe _lowerCase;

  OneShotTimer _autoForward;  // see AutoForward.h
};

#endif  // HARDWARE_DETECTION_CONSOLE_H
