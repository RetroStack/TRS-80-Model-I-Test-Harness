#ifndef ROM_DETECTION_CONSOLE_H
#define ROM_DETECTION_CONSOLE_H

#include <ConsoleScreen.h>

#include "../../PageWaitCue.h"

// ROM detection: the checksum of each of the four ROM areas, with the
// addresses it covers, and the ROM set those checksums belong to in the
// library's table.
//
// Three results. A set that is recognised is a PASS. One value at every
// address is a FAIL - nothing drives the bus there, which is not about the
// ROMs. ROMs that answer and are not in the table are INCONCLUSIVE: a
// version the table lacks reads no differently from a set with a bad chip.
//
// What it does to the Model I. One takeover of the bus with DRAM refresh
// running; it reads 13 KB and writes nothing. It starts when it is opened.
class ROMDetectionConsole : public ConsoleScreen {
 public:
  PAGE_WAIT_CUE

  ROMDetectionConsole();
  void close() override;
  Screen* actionTaken(ActionTaken action, int8_t offsetX, int8_t offsetY) override;

 protected:
  void _executeOnce() override;
};

#endif  // ROM_DETECTION_CONSOLE_H
