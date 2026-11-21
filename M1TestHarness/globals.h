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
#include "./test_types.h"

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
const uint8_t BOARD_REVISION_COUNT = 10;

// Two settings of the Model I's video circuit that the harness can write: the
// character generator and the number of characters per line. These are the
// values the harness wrote last, not measurements. The character generator
// cannot be read back at all, a program on the Model I can change either,
// and a power cycle of the Model I resets both.
enum class CharGen : uint8_t { UNKNOWN, A, B };
enum class CharMode : uint8_t { UNKNOWN, CHARS_32, CHARS_64 };

// The menus that other screens return to. Each remembers the row it was left
// from, so that coming back does not start at the top again.
enum class MenuId : uint8_t { MAIN, DRAM, ROM, CASSETTE, VIDEO, ADVANCED, RAM_SINGLE };
const uint8_t MENU_ID_COUNT = 7;

class GlobalsClass {
 public:
  Cassette cassette;
  Keyboard keyboard;
  ROM rom;
  SerialLogger logger;
  Video video;

  static const char VERSION[];
  static const char BUILD_ID[];  // which source this was built from, see config.h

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
  const __FlashStringHelper* getBoardRevisionString() const;  // of the current setting

  bool getHasLowerCaseMod() const;
  void setHasLowerCaseMod(bool hasLowerCase);

  // What the harness wrote last; UNKNOWN until it has written.
  CharGen getCharGenWritten() const;
  void setCharGenWritten(CharGen charGen);
  CharMode getCharModeWritten() const;
  void setCharModeWritten(CharMode charMode);

  uint16_t getDRAMSizeKB() const;
  void setDRAMSizeKB(uint16_t sizeKB);

  uint16_t getDetectedDRAMSizeKB() const;
  void setDetectedDRAMSizeKB(uint16_t sizeKB);

  // The row a menu was left from; 0 until it has been left.
  uint8_t getMenuItem(MenuId menu) const;
  void setMenuItem(MenuId menu, uint8_t index);

  // What a test said when it last ran. A run without a verdict - stopped,
  // or not started - clears it: the earlier result no longer describes the
  // machine as the run left it.
  void setLastOutcome(TestArea area, TestOutcome outcome);
  void clearLastOutcome(TestArea area);
  // For the value column of a menu row: "PASS", "FAIL", "INC." for
  // INCONCLUSIVE - four characters are what a row has left - or null when
  // there is no result.
  const __FlashStringHelper* getLastOutcomeMark(TestArea area) const;

 private:
  BoardRevision _boardRevision;
  bool _hasLowerCaseMod;
  CharGen _charGenWritten;
  CharMode _charModeWritten;
  uint16_t _dramSizeKB;
  uint16_t _detectedDRAMSizeKB;  // Store originally detected DRAM size
  uint8_t _menuItem[MENU_ID_COUNT];
  uint8_t _lastOutcome[TEST_AREA_COUNT];  // 0: none, otherwise 1 + TestOutcome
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

// The RAM that is free right now: the gap between the top of the heap and the
// stack. Memory that was freed below the top of the heap is not in it, so
// this is the least that is free, and the figure that matters: it is what a
// deeper call or a larger screen has left.
uint16_t freeRamBytes();

// The one sentence every destructive feature shows: the harness does not
// preserve the Model I's memory or its running program (docs/constraints.md,
// section 18). Kept in one place so the wording cannot drift.
const __FlashStringHelper* powerCycleNotice();

#endif  // GLOBALS_H
