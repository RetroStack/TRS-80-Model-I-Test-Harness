#ifndef TARGET_CONSOLE_H
#define TARGET_CONSOLE_H

#include <ConsoleScreen.h>

#include "../../Buttons.h"
#include "../../Target.h"
#include "../../Timing.h"

// Target: what is at the other end of the cable. The first step of the
// start, before the bus check, and "Target" in the main menu.
//
// It listens first, with every pin an input: do RAS* and RD* move, and is
// pin 39 at ground. Then it takes the bus once, in the usual guarded way,
// and reads three places without writing anything: where the ROM is, the
// keyboard port, and the Expansion Interface's clock at 37E0 (which costs
// that clock a tick). From that it proposes one of: a Model I, a Model I
// with an Expansion Interface, an Expansion Interface alone, nothing - the
// rules are in Target.h. The clock is not asked when WR* reads back LOW
// while the takeover drives it HIGH: with WR* held low a read at 37E0 is a
// write there (docs/constraints.md, section 14).
//
// One case stops it before the bus is taken: RD* moves and RAS* never
// does. That is the outward connector of an Expansion Interface, whose
// buffers drive those lines. Nothing takes the bus while that is the
// target.
//
// It proposes; the operator decides. UP and DOWN change the proposal, any
// other button takes it. At the start it moves on by itself after five
// seconds - except where the proposal changes what the harness does to the
// bus: an Expansion Interface alone, and the outward connector, wait for a
// button. No screen is closed because of what is set here.
//
// Taken at the start, it leads on to the bus check - to the main menu on
// the outward connector. Opened from the main menu, it leads back there:
// MENU with the target as it was, any other button but UP and DOWN with the
// proposal taken. A target that changes forgets what the tests recorded,
// which was found about something else (Globals.setTarget()).
class TargetConsole : public ConsoleScreen {
 public:
  explicit TargetConsole(bool onRequest = false);
  void loop() override;
  Screen* actionTaken(ActionTaken action, int8_t offsetX, int8_t offsetY) override;
  void close() override;

 protected:
  void _executeOnce() override;

 private:
  struct Io;  // the bus through the library; defined in the .cpp

  void _printPrompt();
  void _printChoice(bool proposed);
  Screen* _take();
  void _ask();

  JoystickRepeat _joystickRepeat;  // a stick held to one side steps once per interval
  bool _onRequest;                 // opened from the main menu, not by the boot chain
  bool _ready;                     // it has asked and proposed: buttons count
  bool _scanHeard;                 // the ROM's keyboard scan, heard before the bus was taken
  Target::Kind _choice;
  Target::Kind _proposal;  // what it looked like, shown again after UP and DOWN
  OneShotTimer _autoForward;
};

#endif  // TARGET_CONSOLE_H
