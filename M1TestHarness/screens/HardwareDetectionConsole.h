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
  bool _busTrusted;   // the takeover read the ROM as earlier ones did (BusCanary.h)
  bool _dramAssumed;  // no DRAM answered; the configured size is an assumption
  Detection::DramSize _dram;
  Detection::LowerCaseProbe _lowerCase;
  const __FlashStringHelper* _romType;  // the ROM set, or null when it is not recognised
  bool _is64Characters;                 // the video mode port 0xFF reports

  OneShotTimer _autoForward;  // see AutoForward.h
};

#endif  // HARDWARE_DETECTION_CONSOLE_H
