#ifndef GLOBALS_H
#define GLOBALS_H

#include <Arduino.h>
#include <Cassette.h>
#include <Keyboard.h>
#include <M1Shield.h>
#include <Model1.h>
#include <ROM.h>
#include <SerialLogger.h>
#include <Video.h>

#include "./config.h"

// The main board the harness is plugged into. The operator chooses it (Board
// Revision in the main menu); nothing on the expansion connector tells the
// boards apart, so it cannot be detected.
//
// REV_A to REV_G are the US boards. The REV_TEC entries are the boards of the
// Japanese Model I, which carry the name TEC; the number is that series'
// revision counter. They use different IC designators from the US boards and
// store all eight bits of video RAM (docs/constraints.md).
//
// The numeric values are also the positions in the Board Revision menu.
enum class BoardRevision : uint8_t {
  UNKNOWN = 0,

  REV_A = 1,
  REV_D = 2,
  REV_E = 3,
  REV_G = 4,
  REV_TEC_10 = 5,
  REV_TEC_20 = 6,
  REV_TEC_30 = 7,
  REV_TEC_40 = 8,
  REV_TEC_50 = 9,
};

class GlobalsClass {
 private:
  BoardRevision boardRevision;
  bool hasLowerCaseMod;
  uint16_t dramSizeKB;
  uint16_t detectedDRAMSizeKB;  // Store originally detected DRAM size

 public:
  Cassette cassette;
  Keyboard keyboard;
  ROM rom;
  SerialLogger logger;
  Video video;

  static const char VERSION[];

  GlobalsClass();

  // Connects the logger to the library's objects. Called first thing in
  // setup(), after Serial.begin(). Not done in the constructor: Globals,
  // Model1 and M1Shield are static objects in different source files, the
  // order in which their constructors run is unspecified, and the library's
  // constructors clear their logger - so wiring from this constructor works
  // only if it happens to run last.
  void begin();

  BoardRevision getBoardRevision() const;
  void setBoardRevision(BoardRevision rev);
  const __FlashStringHelper* getBoardRevisionString(BoardRevision rev) const;

  bool getHasLowerCaseMod() const;
  void setHasLowerCaseMod(bool hasLowerCase);

  uint16_t getDRAMSizeKB() const;
  void setDRAMSizeKB(uint16_t sizeKB);

  uint16_t getDetectedDRAMSizeKB() const;
  void setDetectedDRAMSizeKB(uint16_t sizeKB);
};

extern GlobalsClass Globals;

// A debug-level line in the serial log, for detail that is only wanted when
// something is being investigated:
//
//   LOG_DEBUG(F("Detect: probing %04X"), address);
//
// With HARNESS_DEBUG 0 (the default, config.h) the line is not compiled in:
// no flash for its text, and its arguments are not evaluated.
#if HARNESS_DEBUG
#define LOG_DEBUG(...) Globals.logger.debugF(__VA_ARGS__)
#else
#define LOG_DEBUG(...) \
  do {                 \
  } while (0)
#endif

// The one sentence every destructive feature shows: the harness does not
// preserve the Model I's memory or its running program (docs/constraints.md,
// section 18). Kept in one place so the wording cannot drift.
const __FlashStringHelper* powerCycleNotice();

#endif  // GLOBALS_H
