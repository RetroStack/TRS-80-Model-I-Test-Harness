#ifndef KEYBOARD_TESTER_H
#define KEYBOARD_TESTER_H

#include <ContentScreen.h>

#include "../../BusScope.h"
#include "../../Buttons.h"
#include "../../KeyTestState.h"
#include "../../KeyWatch.h"
#include "../../KeyboardEvidence.h"
#include "../../PackedText.h"
#include "../../Timing.h"

// The keyboard test: every key of the Model I's keyboard, marked while it is
// down and once it has been pressed, in the layout of the keyboard or as its
// matrix of eight rows and eight columns (UP/DOWN switch between the two).
//
// The keyboard is memory to the Model I: row r is read at 0x3800 | (1 << r),
// and a key that is down sets its column's bit. The test only reads.
//
// What it does to the Model I. It holds the bus from open() to close(), with
// DRAM refresh running, and reads the eight rows ten times a second.
// The machine's program is stopped for as long as the screen is open. Where
// the bus is refused nothing is read, and the title says "Keys: No bus".
//
// What it shows beyond presses. Keys that are down when the screen opens are
// marked as stuck: nobody is holding them yet. On leaving, the log lists the
// keys that were never pressed and, when they share one, their row or
// column (KeyTestState.h).
//
// The LED shows key activity here, not a result. RIGHT clears the progress,
// and asks for a second press first.
//
// SELECT opens the Done page: the rows and columns of the matrix none of
// whose keys went down. UP and DOWN move over them, SELECT ticks one whose
// every key was pressed; RIGHT records - each row or column a key of which
// went down passes, each one ticked fails, so that a whole dead row or
// column names its driver or buffer (KeyboardEvidence.h). The keys are still
// read there: a line a key of which goes down leaves the list, its tick with
// it. MENU there goes back to the keys. Once a session.
//
// LEFT starts a hands-off watch (KeyWatch.h): for 60 s, or until LEFT
// again, nobody touches the keyboard, and each key that goes down has closed
// by itself - logged as it closes, listed at the end, in the title after it.
// Those keys are not counted as pressed: the Done page and the ledger never
// hear of them. Only MENU and LEFT act during it. The bus is held as it is
// for the keys, with the refresh running; on a bus the ROM canary did not
// trust there is no watch.
//
// The ROM canary is asked as the bus is taken (acquireTrusted()). Where no
// takeover agrees with it, the keys are still read and shown, but what the
// Done page records is INCONCLUSIVE and the ledger takes nothing: garbage
// read from the keyboard's addresses would pass rows and columns.
//
// MENU leads back to Diagnosis where the test was opened from there
// (backToDiagnosis()), and otherwise to the main menu; close() gives the bus
// back.
class KeyboardTester : public ContentScreen {
 public:
  KeyboardTester();
  bool open() override;
  void close() override;
  void loop() override;
  Screen* actionTaken(ActionTaken action, int8_t offsetX, int8_t offsetY) override;

 protected:
  void _drawContent() override;

 private:
  // The view: the keyboard as it looks, or the 8x8 matrix.
  enum class Mode : uint8_t { GRAPHICAL, MATRIX };
  static const uint8_t MODE_COUNT = 2;  // the number of Mode values
  // A count not drawn yet, and a display with no room for the status line.
  static const uint8_t NOTHING_SHOWN = 0xFF;
  static const int16_t NO_STATUS_LINE = -1;

  const __FlashStringHelper* _viewTitle() const;
  const __FlashStringHelper* _modeTitle() const;
  void _updateModeTitle();
  void _switchMode(uint8_t step);
  void _askOrReset();
  uint8_t _footerNow() const;
  void _setFooter();
  void _readKeysAtEntry();
  void _pollKeys(uint32_t now);
  void _logRow(PackedText text, uint8_t row, uint8_t mask);
  void _logSummary();
  void _openDone();
  void _seenOnDone();
  void _record();
  bool _drawDone();
  void _startWatch();
  void _endWatch();

  // Drawing. Both views are made of the same cells.
  bool _drawKeys(bool fullDraw);
  bool _drawKeyboard(bool fullDraw);
  bool _drawMatrix(bool fullDraw);
  void _drawKeyCell(int x, int y, int width, int height, const char* label, KeyTest::Look look,
                    uint16_t border);
  void _drawStatusLines(int x, int y, uint8_t lines);
  bool _drawRefusedInPlaceOf(uint16_t viewHeight);
  bool _drawTestedCount();
  void _centerBox(int boxWidth, int boxHeight, int& x, int& y) const;

  // What is known about each key: down, pressed before, closed since the
  // test began.
  KeyTest::State _keys;
  KeyWatch::Watch _watch;  // LEFT's hands-off watch, and what closed in it

  unsigned long _lastUpdate;
  Mode _currentMode;
  bool _needsFullRedraw;  // Flag to indicate full redraw is needed
  bool _headerStale;      // the title changed and has not been drawn

  // The reset button asks first: see _askOrReset().
  ConfirmWindow _resetAsk;  // "press again to reset"

  bool _allPressedLogged;       // "all keys pressed" is logged once
  uint8_t _shownClosedAtEntry;  // the count the note under the keys was drawn with

  // The line "37 of 52 keys" under the keys: where it is - or that this
  // display has no room for it - and the count it shows.
  int16_t _statusX;
  int16_t _statusY;
  uint8_t _shownTested;

  JoystickRepeat _joystickRepeat;

  // The Done page: shown instead of the view while `_done`.
  KeyboardEvidence::DonePage _page;
  bool _done;
  bool _recorded;        // once a session
  uint8_t _shownFooter;  // the KeyGeometry::footerHints() the footer was set for

  // A notice loop() sends once it has drawn what the press or the keys
  // asked for: on a panel without a footer the notification's band lies
  // over the keys, which a full redraw paints over. nullptr when none waits.
  const __FlashStringHelper* _notice;

  // The keyboard is read through the bus for as long as the screen is open:
  // taken in open(), given back in close(). When the bus could not be taken
  // the screen stays up but does not poll the keyboard.
  BusScope _bus;
  bool _busTrusted;  // the ROM canary agreed as the bus was taken
};

#endif  // KEYBOARD_TESTER_H
