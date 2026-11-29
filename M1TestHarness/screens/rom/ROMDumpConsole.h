#ifndef ROM_DUMP_CONSOLE_H
#define ROM_DUMP_CONSOLE_H

#include <ConsoleScreen.h>

#include "../../PageWaitCue.h"

// Sends the four ROM areas of the Model I to the serial port as text
// (MemoryDump.h), for comparison with a known image or for a report about a
// ROM set that ROM Detection does not recognise.
//
// It starts when the screen opens: it only reads. It takes the bus once, for
// about five seconds, with DRAM refresh running. Holding MENU stops it.
//
// The screen shows the range and the checksum of each area. The checksum is
// the sum of the bytes that were sent, the same sum that ROM Detection shows:
// two readings of the ROMs that can be compared.
class ROMDumpConsole : public ConsoleScreen {
 public:
  PAGE_WAIT_CUE

  ROMDumpConsole();

  // MENU: back to the ROM menu.
  Screen* actionTaken(ActionTaken action, int8_t offsetX, int8_t offsetY) override;

 protected:
  void _executeOnce() override;

 private:
  void _showFooter(const __FlashStringHelper* hint);
};

#endif  // ROM_DUMP_CONSOLE_H
