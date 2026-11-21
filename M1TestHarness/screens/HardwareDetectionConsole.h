#ifndef HARDWARE_DETECTION_CONSOLE_H
#define HARDWARE_DETECTION_CONSOLE_H

#include <ConsoleScreen.h>

#include "../Timing.h"

class HardwareDetectionConsole : public ConsoleScreen {
 public:
  HardwareDetectionConsole();
  void loop() override;
  Screen *actionTaken(ActionTaken action, int8_t offsetX, int8_t offsetY) override;

 protected:
  void _executeOnce() override;

 private:
  void detectBoardRevision();
  void detectLowerCaseMod();
  void detectDRAMSize();
  void displayResults();

  OneShotTimer _autoForward;  // see AutoForward.h
};

#endif  // HARDWARE_DETECTION_CONSOLE_H
