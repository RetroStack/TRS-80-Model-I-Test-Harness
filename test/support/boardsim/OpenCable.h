#ifndef BOARDSIM_OPEN_CABLE_H
#define BOARDSIM_OPEN_CABLE_H

// The harness's cable with nothing at its other end, as a board: for the
// simulated bench and for the tests of what the firmware makes of it.

#include "BoardDef.h"

namespace BoardSim {

// The cable with nothing on it: forty wires that end in the air.
namespace OpenCable {
const NetDef NETS[41] = {
    {"", 0},        {"wire 1", 0},  {"wire 2", 0},  {"wire 3", 0},  {"wire 4", 0},  {"wire 5", 0},
    {"wire 6", 0},  {"wire 7", 0},  {"wire 8", 0},  {"wire 9", 0},  {"wire 10", 0}, {"wire 11", 0},
    {"wire 12", 0}, {"wire 13", 0}, {"wire 14", 0}, {"wire 15", 0}, {"wire 16", 0}, {"wire 17", 0},
    {"wire 18", 0}, {"wire 19", 0}, {"wire 20", 0}, {"wire 21", 0}, {"wire 22", 0}, {"wire 23", 0},
    {"wire 24", 0}, {"wire 25", 0}, {"wire 26", 0}, {"wire 27", 0}, {"wire 28", 0}, {"wire 29", 0},
    {"wire 30", 0}, {"wire 31", 0}, {"wire 32", 0}, {"wire 33", 0}, {"wire 34", 0}, {"wire 35", 0},
    {"wire 36", 0}, {"wire 37", 0}, {"wire 38", 0}, {"wire 39", 0}, {"wire 40", 0},
};
const PartDef PARTS[] = {{"J1", "Cable", "Cable", false}};
const PinDef PINS[] = {{0, 0}};
const ElementDef ELEMENTS[] = {{Kind::BUF, 0, 0, 0, 0, 0}};
const LinkDef LINKS[] = {{0, 0, 0, 0, false}};
const uint16_t CONNECTOR_J1[41] = {0,  1,  2,  3,  4,  5,  6,  7,  8,  9,  10, 11, 12, 13,
                                   14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27,
                                   28, 29, 30, 31, 32, 33, 34, 35, 36, 37, 38, 39, 40};
const ConnectorDef CONNECTORS[] = {{"J1", CONNECTOR_J1, 40}};
const BoardDef DEF = {
    "The cable with nothing on it",
    NETS,
    41,
    PARTS,
    1,
    PINS,
    0,
    ELEMENTS,
    0,
    LINKS,
    0,
    CONNECTORS,
    1,
};
}  // namespace OpenCable

}  // namespace BoardSim

#endif  // BOARDSIM_OPEN_CABLE_H
