#ifndef EI_CHECK_CONSOLE_H
#define EI_CHECK_CONSOLE_H

#include <ConsoleScreen.h>

#include "../../RamIcNames.h"
#include "../../Rs232Check.h"
#include "../../Timing.h"

// EI Check: the Expansion Interface's clock, its interrupt line and its
// RAM, with or without a Model I on the cable. Exp Interface > EI Check.
//
// What it does to the interface: it holds the bus for about two seconds
// and reads 37E0-37FF; nothing is written there, so no drive is selected,
// no byte goes to a printer and the floppy controller gets no command. The
// reads answer the clock's interrupt, which nobody else is counting while
// the bus is held. In each bank of RAM where memory answers, fifteen cells
// are written and put back.
//
// With WR* held LOW a read at 37E0-37FF is a write there: EI Check and EI
// Writes do not run then, at any press, whether the last Bus Check found the
// line held or it reads back LOW once the bus is held (HeldLines.h).
//
// What is judged is what a bus with nothing on it cannot do: the clock's
// bit comes and goes with time, INT* moves with it, forty times a second,
// and memory keeps two different bytes. A bank where nothing answers is
// not judged: an interface may have 32K, 16K or none. The printer's and
// the floppy controller's status are shown, not judged, and so are the
// clock's aliases at 37E1-37E3 (EiAliases.h) and the RS-232 card, asked
// with IN cycles at E8-EF (Rs232Check.h). The rules are in EiChecks.h.
//
// What it finds goes to the parts ledger - unless the target that is set
// has no Expansion Interface: then it is shown and not kept.
//
// EI Writes is this screen too, in two modes (Exp Interface > EI Writes):
// ASK says what will be written - the floppy controller's registers, each
// drive's select, with the loopback plug the printer port - and what to do
// first, and writes nothing; SELECT says whether the plug is fitted - in
// place, a line under the page - and RIGHT twice starts. WRITES runs the
// read checks as a gate and then EiWrites.h, which writes only what
// EiWriteList.h lists (docs/constraints.md, section 14). A class of its own
// would take some 62 bytes of static RAM for its table of virtual
// functions.
class EiCheckConsole : public ConsoleScreen {
 public:
  enum class Mode : uint8_t { CHECK, ASK, WRITES };

  explicit EiCheckConsole(Mode mode = Mode::CHECK, bool plug = false);
  Screen* actionTaken(ActionTaken action, int8_t offsetX, int8_t offsetY) override;
  // ASK: the plug's answer, once SELECT has changed it.
  void loop() override;
  void close() override;

 protected:
  void _executeOnce() override;

 private:
  // What one run of EI Check read while it held the bus. Defined in the .cpp.
  struct CheckResults;

  // EI Check: it reads with the bus held, then, the bus back, the log, the
  // ledger and the screen take what it read, in this order.
  void _runCheck();
  static void _logCheck(const CheckResults& results, RamIcNames::RamBanks names,
                        Rs232Check::Verdict card);
  static bool _recordCheck(const CheckResults& results);
  static bool _nothingAnswers(const CheckResults& results);
  void _printClock(const CheckResults& results);
  void _printRam(const CheckResults& results, RamIcNames::RamBanks names);
  void _printShown(const CheckResults& results, Rs232Check::Verdict card);
  void _showAsk();
  void _printPlug();
  void _runWrites();

  Mode _mode;
  bool _plug;            // EI Writes: the operator says the loopback plug is fitted
  bool _plugToShow;      // ASK: SELECT has changed it, loop() says so
  ConfirmWindow _start;  // EI Writes: RIGHT asks, RIGHT again within it starts
};

#endif  // EI_CHECK_CONSOLE_H
