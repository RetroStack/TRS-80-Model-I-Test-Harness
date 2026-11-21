#ifndef ROM_DETECTION_CONSOLE_H
#define ROM_DETECTION_CONSOLE_H

#include <ConsoleScreen.h>

class ROMDetectionConsole : public ConsoleScreen {
 public:
  ROMDetectionConsole();
  void close() override;
  Screen *actionTaken(ActionTaken action, int8_t offsetX, int8_t offsetY) override;

 protected:
  void _executeOnce() override;

};

#endif  // ROM_DETECTION_CONSOLE_H
