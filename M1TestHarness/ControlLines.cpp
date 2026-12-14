#include "./ControlLines.h"

#include <Model1LowLevel.h>

#include "./FlashList.h"

// The library's pin map (port_config.h) as docs/constraints.md, section 8, and
// sim/PinMap.h have it. A library that moves a pin, or whose OFF mask is not
// the complement of its ON mask, fails to build here instead of driving the
// wrong line: commit 3249842, also called 1.4.0, has PIN_WR_OFF = 0b00000001,
// so WR* is never asserted and OUT* is pulled low instead. A library update
// that moves a pin on purpose changes these lines, section 8 and the pin
// table of the simulated bench together.
#define CONTROL_LINES_TEXT_(x) #x
#define CONTROL_LINES_PORT_(x) CONTROL_LINES_TEXT_(x)[0]
#define CONTROL_LINES_ASSERT_PIN_(name, port, bit)                                     \
  static_assert(CONTROL_LINES_PORT_(PIN_##name##_PORT) == port &&                      \
                    PIN_##name##_ON == (uint8_t)(1u << bit) &&                         \
                    PIN_##name##_OFF == (uint8_t)~(1u << bit),                         \
                "the library's pin map: " #name " is not on port " #port ", bit " #bit \
                ", with OFF the complement of ON")
CONTROL_LINES_ASSERT_PIN_(RAS, 'E', 4);
CONTROL_LINES_ASSERT_PIN_(CAS, 'E', 5);
CONTROL_LINES_ASSERT_PIN_(MUX, 'H', 1);
CONTROL_LINES_ASSERT_PIN_(RD, 'D', 2);
CONTROL_LINES_ASSERT_PIN_(WR, 'J', 0);
CONTROL_LINES_ASSERT_PIN_(IN, 'D', 3);
CONTROL_LINES_ASSERT_PIN_(OUT, 'J', 1);
CONTROL_LINES_ASSERT_PIN_(INT, 'L', 1);
CONTROL_LINES_ASSERT_PIN_(TEST, 'L', 2);
CONTROL_LINES_ASSERT_PIN_(WAIT, 'L', 3);
CONTROL_LINES_ASSERT_PIN_(SYS_RES, 'L', 4);
CONTROL_LINES_ASSERT_PIN_(INT_ACK, 'L', 5);
static_assert(CONTROL_LINES_PORT_(BUS_ADDR_LOW_PORT) == 'A' &&
                  CONTROL_LINES_PORT_(BUS_ADDR_HIGH_PORT) == 'C' &&
                  CONTROL_LINES_PORT_(BUS_DATA_PORT) == 'F',
              "the library's pin map: the address bus is not on ports A and C, or the data bus "
              "not on port F");
#undef CONTROL_LINES_ASSERT_PIN_
#undef CONTROL_LINES_PORT_
#undef CONTROL_LINES_TEXT_

namespace {

// One row for each ControlLine, in its order. The longest names, "SYS_RES*"
// and "INT_ACK*", are eight characters.
constexpr char CONTROL_LINE_NAMES[] PROGMEM =
    "RAS*\0"
    "MUX\0"
    "CAS*\0"
    "RD*\0"
    "WR*\0"
    "IN*\0"
    "OUT*\0"
    "SYS_RES*\0"
    "INT_ACK*\0"
    "INT*\0"
    "TEST*\0"
    "WAIT*\0";
static_assert(FlashList::entries(CONTROL_LINE_NAMES) == ControlLines::COUNT,
              "a name for every control line");

// The same lines in three characters.
const char CONTROL_LINE_SHORT_NAMES[ControlLines::COUNT][4] PROGMEM = {
    "RAS", "MUX", "CAS", "RD", "WR", "IN", "OUT", "RST", "IAK", "INT", "TST", "WAI"};

}  // namespace

namespace ControlLines {

uint8_t read(ControlLine line) {
  switch (line) {
    case ControlLine::RAS:
      return Model1LowLevel::readRAS();
    case ControlLine::MUX:
      return Model1LowLevel::readMUX();
    case ControlLine::CAS:
      return Model1LowLevel::readCAS();
    case ControlLine::RD:
      return Model1LowLevel::readRD();
    case ControlLine::WR:
      return Model1LowLevel::readWR();
    case ControlLine::IN:
      return Model1LowLevel::readIN();
    case ControlLine::OUT:
      return Model1LowLevel::readOUT();
    case ControlLine::SYS_RES:
      return Model1LowLevel::readSYS_RES();
    case ControlLine::INT_ACK:
      return Model1LowLevel::readINT_ACK();
    case ControlLine::INT:
      return Model1LowLevel::readINT();
    case ControlLine::TEST:
      return Model1LowLevel::readTEST();
    default:
      return Model1LowLevel::readWAIT();
  }
}

void config(ControlLine line, uint8_t mode) {
  switch (line) {
    case ControlLine::RAS:
      Model1LowLevel::configWriteRAS(mode);
      break;
    case ControlLine::MUX:
      Model1LowLevel::configWriteMUX(mode);
      break;
    case ControlLine::CAS:
      Model1LowLevel::configWriteCAS(mode);
      break;
    case ControlLine::RD:
      Model1LowLevel::configWriteRD(mode);
      break;
    case ControlLine::WR:
      Model1LowLevel::configWriteWR(mode);
      break;
    case ControlLine::IN:
      Model1LowLevel::configWriteIN(mode);
      break;
    case ControlLine::OUT:
      Model1LowLevel::configWriteOUT(mode);
      break;
    case ControlLine::INT:
      Model1LowLevel::configWriteINT(mode);
      break;
    case ControlLine::TEST:
      Model1LowLevel::configWriteTEST(mode);
      break;
    case ControlLine::WAIT:
      Model1LowLevel::configWriteWAIT(mode);
      break;
    default:
      break;  // SYS_RES* and INT_ACK* are inputs only
  }
}

void write(ControlLine line, uint8_t level) {
  switch (line) {
    case ControlLine::RAS:
      Model1LowLevel::writeRAS(level);
      break;
    case ControlLine::MUX:
      Model1LowLevel::writeMUX(level);
      break;
    case ControlLine::CAS:
      Model1LowLevel::writeCAS(level);
      break;
    case ControlLine::RD:
      Model1LowLevel::writeRD(level);
      break;
    case ControlLine::WR:
      Model1LowLevel::writeWR(level);
      break;
    case ControlLine::IN:
      Model1LowLevel::writeIN(level);
      break;
    case ControlLine::OUT:
      Model1LowLevel::writeOUT(level);
      break;
    case ControlLine::INT:
      Model1LowLevel::writeINT(level);
      break;
    case ControlLine::TEST:
      Model1LowLevel::writeTEST(level);
      break;
    case ControlLine::WAIT:
      Model1LowLevel::writeWAIT(level);
      break;
    default:
      break;  // SYS_RES* and INT_ACK* are inputs only
  }
}

void release(ControlLine line) {
  config(line, INPUT);
  write(line, LOW);
}

void releaseWithPullUp(ControlLine line, bool on) {
  release(line);
  if (on) {
    write(line, HIGH);  // the pin is an input: this is its pull-up
  }
}

void pullUp(ControlLine line) {
  config(line, INPUT);
  write(line, HIGH);
}

void drive(ControlLine line, uint8_t level) {
  write(line, level);
  config(line, OUTPUT);
}

void floatDataBus() {
  Model1LowLevel::configWriteDataBus(0x00);
  Model1LowLevel::writeDataBus(0x00);
}

void floatAddressBus() {
  Model1LowLevel::configWriteAddressBus(0x0000);
  Model1LowLevel::writeAddressBus(0x0000);
}

void releaseBusControl() {
  for (uint8_t i = 0; i < BUS_CONTROL_COUNT; i++) {
    release((ControlLine)i);
  }
}

const __FlashStringHelper* name(ControlLine line) {
  return (const __FlashStringHelper*)FlashList::nth(CONTROL_LINE_NAMES, (uint8_t)line);
}

const __FlashStringHelper* shortName(ControlLine line) {
  return (const __FlashStringHelper*)CONTROL_LINE_SHORT_NAMES[(uint8_t)line];
}

}  // namespace ControlLines
