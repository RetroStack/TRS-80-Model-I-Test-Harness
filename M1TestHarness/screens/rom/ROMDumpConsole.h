#ifndef ROM_DUMP_CONSOLE_H
#define ROM_DUMP_CONSOLE_H

#include <ConsoleScreen.h>

// Sends the four ROM areas of the Model I to the serial port as text
// (MemoryDump.h), for comparison with a known image or for a report about a
// ROM set that ROM Detection does not recognise.
//
// It starts when the screen opens: it only reads. It takes the bus once, for
// about five seconds, with DRAM refresh running and the LED blue. Holding
// MENU stops it: the footer says so, or on a panel without one the title.
// Once the bus is back, MENU leads back to the ROM menu.
//
// The screen shows the range and the checksum of each area - on a 128x64
// panel the area's letter and its checksum, one line each. The checksum is
// the sum of the bytes that were sent, the same sum that ROM Detection shows
// (printRomSum(), ROMMenu.h): two readings of the ROMs that can be compared.
class ROMDumpConsole : public ConsoleScreen {
 public:
  ROMDumpConsole();

  // MENU: back to the ROM menu.
  Screen* actionTaken(ActionTaken action, int8_t offsetX, int8_t offsetY) override;
  // The LED off (StatusLed.h).
  void close() override;

 protected:
  void _executeOnce() override;
};

#endif  // ROM_DUMP_CONSOLE_H
