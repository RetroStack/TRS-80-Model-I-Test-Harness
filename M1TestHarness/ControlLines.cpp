#include "./ControlLines.h"

#include <Model1LowLevel.h>

namespace {

// One row for each ControlLine, in its order. The longest names, "SYS_RES*"
// and "INT_ACK*", are eight characters.
const char CONTROL_LINE_NAMES[ControlLines::COUNT][9] PROGMEM = {
    "RAS*", "MUX",      "CAS*",     "RD*",  "WR*",   "IN*",
    "OUT*", "SYS_RES*", "INT_ACK*", "INT*", "TEST*", "WAIT*"};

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
      break;  // SYS_RES and INT_ACK are inputs only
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
      break;  // SYS_RES and INT_ACK are inputs only
  }
}

void release(ControlLine line) {
  config(line, INPUT);
  write(line, LOW);
}

void releaseBusControl() {
  for (uint8_t i = 0; i < BUS_CONTROL_COUNT; i++) {
    release((ControlLine)i);
  }
}

const __FlashStringHelper* name(ControlLine line) {
  return (const __FlashStringHelper*)CONTROL_LINE_NAMES[(uint8_t)line];
}

const __FlashStringHelper* shortName(ControlLine line) {
  return (const __FlashStringHelper*)CONTROL_LINE_SHORT_NAMES[(uint8_t)line];
}

}  // namespace ControlLines
