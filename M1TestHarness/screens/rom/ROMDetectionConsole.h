#ifndef ROM_DETECTION_CONSOLE_H
#define ROM_DETECTION_CONSOLE_H

#include <ConsoleScreen.h>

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
// running; it reads 13 KB and writes nothing. It starts when it is opened,
// says "Reading ROMs..." while the bus is held, and once it is back the
// verdict, the set and the four sums (docs/conventions.md, 2.1).
//
// SELECT afterwards, and only after a run that took the bus, asks whether
// the ROM ignores writes: one byte written at 0000, 1000 and 2000, each the
// inverse of what is read there, and read back - where memory answers
// instead, what it held is put back. Shown, not judged, and nothing for the
// ledger: a refused bus writes no second RESULT. The board models show no
// fight on the bus for such a write on any revision: the ROMs' selects are
// qualified by a read.
//
// MENU leads back to Diagnosis where the test was opened from there
// (backToDiagnosis(); in a run of all tests by itself, after a countdown),
// and otherwise to the ROM menu.
class ROMDetectionConsole : public ConsoleScreen {
 public:
  ROMDetectionConsole();
  void close() override;
  Screen* actionTaken(ActionTaken action, int8_t offsetX, int8_t offsetY) override;

 protected:
  void _executeOnce() override;

 private:
  void _checkWrites();

  bool _ran;  // the run took the bus: SELECT asks about writes
};

#endif  // ROM_DETECTION_CONSOLE_H
