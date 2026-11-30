#ifndef BOARDSIM_BARE_CABLE_H
#define BOARDSIM_BARE_CABLE_H

// The harness's cable with nothing at its other end (OpenCable.h), powered,
// with the harness holding its bus: what Target asks when nothing is there.
// Test code: no table is computed from it.

#include <stdint.h>

#include "BoardSim.h"
#include "OpenCable.h"
#include "SimBus.h"

namespace BoardSim {

struct BareCableMachine {
  // floatingHigh: a wire with nothing on it reads high, whatever the Mega's
  // pull-up does.
  explicit BareCableMachine(bool floatingHigh = false)
      : cable(board.add(OpenCable::DEF)), bus(board, cable, "J1") {
    board.powerUp();
    bus.setFloatingReadsHigh(floatingHigh);
    bus.begin();
    bus.releaseSharedLines();
    taken = bus.takeBus();
  }
  Board board;
  uint8_t cable;
  SimBus bus;
  bool taken;
};

}  // namespace BoardSim

#endif  // BOARDSIM_BARE_CABLE_H
