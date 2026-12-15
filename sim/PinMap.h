#ifndef SIM_PIN_MAP_H
#define SIM_PIN_MAP_H

// Where the Model I's bus lines are on the Mega and on the 40-pin edge
// connector, and where the shield's buttons are - with the Mega's ports and
// its clock: one table, read by the bench's pins (Bench.h), its monitors and
// rules (Monitors.h, Rules.h) and its "fights" step (bench.cpp). No simavr
// here, so the host tests read it too (test/test_sim_rules), and tie it to
// the board models' own map.

#include <stdint.h>
#include <string.h>

namespace SimBench {

// The Mega's clock, 16 MHz: sixteen cycles are a microsecond. The rules and
// the monitors time by it; Bench.h runs simavr at CPU_HZ and holds the two
// to each other.
const uint32_t CYCLES_PER_US = 16;

// The Mega's ports that the bench joins to the board and hears written:
// each has a pin on the cable, a button, the joystick or the cassette. Not
// B, the display's SPI.
const char MEGA_PORTS[] = {'A', 'C', 'D', 'E', 'F', 'G', 'H', 'J', 'K', 'L'};
const uint8_t MEGA_PORT_COUNT = (uint8_t)sizeof(MEGA_PORTS);

// Ports A to L by their letter, A first: the size of a table of them, a
// slot for each letter (there is no port I).
const uint8_t PORTS_A_TO_L = 'L' - 'A' + 1;

struct BusLinePin {
  const char* name;      // as docs/conventions.md writes the line
  char port;             // the Mega's port
  uint8_t bit;           // and bit
  uint8_t connectorPin;  // the edge connector's pin, 1 to 40
};

// The 36 lines, in the order the "fights" step looks at them.
const BusLinePin BUS_LINES[] = {
    {"RAS*", 'E', 4, 1},   {"CAS*", 'E', 5, 3},   {"MUX", 'H', 1, 16},     {"RD*", 'D', 2, 15},
    {"WR*", 'J', 0, 13},   {"IN*", 'D', 3, 19},   {"OUT*", 'J', 1, 12},    {"INT*", 'L', 1, 21},
    {"TEST*", 'L', 2, 23}, {"WAIT*", 'L', 3, 33}, {"SYS_RES*", 'L', 4, 2}, {"INT_ACK*", 'L', 5, 14},
    {"A0", 'A', 0, 25},    {"A1", 'A', 1, 27},    {"A2", 'A', 2, 40},      {"A3", 'A', 3, 34},
    {"A4", 'A', 4, 31},    {"A5", 'A', 5, 35},    {"A6", 'A', 6, 38},      {"A7", 'A', 7, 36},
    {"A8", 'C', 0, 11},    {"A9", 'C', 1, 17},    {"A10", 'C', 2, 4},      {"A11", 'C', 3, 9},
    {"A12", 'C', 4, 5},    {"A13", 'C', 5, 6},    {"A14", 'C', 6, 10},     {"A15", 'C', 7, 7},
    {"D0", 'F', 0, 30},    {"D1", 'F', 1, 22},    {"D2", 'F', 2, 32},      {"D3", 'F', 3, 26},
    {"D4", 'F', 4, 18},    {"D5", 'F', 5, 28},    {"D6", 'F', 6, 24},      {"D7", 'F', 7, 20},
};
const uint8_t BUS_LINE_COUNT = (uint8_t)(sizeof(BUS_LINES) / sizeof(BUS_LINES[0]));

// A0 to A15 and D0 to D7 stand in the table in bit order from here.
const uint8_t ADDRESS_FIRST = 12;
const uint8_t DATA_FIRST = 28;

inline const BusLinePin& addressLine(uint8_t bit) {
  return BUS_LINES[ADDRESS_FIRST + bit];
}
inline const BusLinePin& dataLine(uint8_t bit) {
  return BUS_LINES[DATA_FIRST + bit];
}

// Edge connector pin 39, a supply pin on Rev A, D and E boards, read by
// Mega pin 17 (docs/constraints.md, section 21).
const BusLinePin EDGE_PIN_39 = {"pin 39", 'H', 0, 39};

// The cassette's two remote relays, which must never both be outputs
// (docs/constraints.md, section 12): CR1 on Mega pin 43, CR2 on pin 42.
const char RELAY_PORT = 'L';
const uint8_t CR1_BIT = 6;
const uint8_t CR2_BIT = 7;
const uint8_t RELAY_BITS = (1 << CR1_BIT) | (1 << CR2_BIT);

// The Model I's cassette input, driven by Mega pin A14 - bit 6 of port K, a
// pin without PWM - and its output, read by A15 on ADC channel 15.
const char CASSETTE_IN_PORT = 'K';
const uint8_t CASSETTE_IN_BIT = 6;

// Mega pins 5 and 6, tied to the Model I's ground on the shield
// (docs/constraints.md, section 6).
struct GroundPin {
  char port;
  uint8_t bit;
};
const GroundPin GROUND_PINS[] = {{'E', 3}, {'H', 3}};

// Mega pin 53, PB0: the SPI's SS, which has to stay an output while the SPI
// is the master (docs/constraints.md, section 6). Port B has no pin on the
// cable: the bench hears its direction register on its own (Monitors.h).
const char SPI_SS_PORT = 'B';
const uint8_t SPI_SS_BIT = 0;

// The shield's buttons, in the order of Button (Bench.h): MENU, SELECT,
// LEFT, RIGHT, DOWN, UP. Each pulls its pin to ground.
struct ButtonPin {
  char port;
  uint8_t bit;
};
const ButtonPin BUTTON_PINS[] = {{'G', 0}, {'G', 1}, {'K', 0}, {'K', 1}, {'K', 2}, {'K', 3}};

// The joystick's button: Mega pin 39.
const ButtonPin JOYSTICK_BUTTON_PIN = {'G', 2};

// The joystick's axes: A12 and A13, bits 4 and 5 of port K, read by the ADC
// on channels 12 and 13. Not busLine("A12"), the Model I's address line.
const char JOYSTICK_AXES_PORT = 'K';
const uint8_t JOYSTICK_X_BIT = 4;
const uint8_t JOYSTICK_Y_BIT = 5;

// A line by its name, or nullptr.
inline const BusLinePin* busLine(const char* name) {
  for (uint8_t i = 0; i < BUS_LINE_COUNT; i++) {
    if (strcmp(BUS_LINES[i].name, name) == 0) {
      return &BUS_LINES[i];
    }
  }
  return nullptr;
}

}  // namespace SimBench

#endif  // SIM_PIN_MAP_H
