#ifndef EI_CHECK_CONSOLE_H
#define EI_CHECK_CONSOLE_H

#include <ConsoleScreen.h>

#include "../../PageWaitCue.h"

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
// What is judged is what a bus with nothing on it cannot do: the clock's
// bit comes and goes with time, INT* moves with it, forty times a second,
// and memory keeps two different bytes. A bank where nothing answers is
// not judged: an interface may have 32K, 16K or none. The printer's and
// the floppy controller's status are shown, not judged. The rules are in
// EiChecks.h.
//
// What it finds goes to the parts ledger - unless the target that is set
// has no Expansion Interface: then it is shown and not kept.
class EiCheckConsole : public ConsoleScreen {
 public:
  PAGE_WAIT_CUE

  EiCheckConsole();
  Screen* actionTaken(ActionTaken action, int8_t offsetX, int8_t offsetY) override;
  void close() override;

 protected:
  void _executeOnce() override;

 private:
  struct Io;  // the bus through the library; defined in the .cpp
};

#endif  // EI_CHECK_CONSOLE_H
