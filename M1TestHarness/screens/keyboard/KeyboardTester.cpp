#include "./KeyboardTester.h"

#include <Adafruit_GFX.h>
#include <Arduino.h>
#include <Keyboard.h>
#include <M1Shield.h>
#include <Model1.h>

#include "../../Buttons.h"
#include "../../ConsoleStyle.h"
#include "../../KeyGeometry.h"
#include "../../KeyboardLayout.h"
#include "../../ScreenFactory.h"
#include "../../StatusLed.h"
#include "../../Texts.h"
#include "../../globals.h"
#include "../MainMenu.h"
#include "../diagnosis/DiagnosisConsole.h"

constexpr uint16_t KEY_POLL_MS = 100;  // how often the key matrix is read

// Notifications (Notices.h); the log lines say them in full.
const char KEYS_CLOSED_NOTICE[] PROGMEM = "Keys read closed";
const char KEY_RESET_AGAIN_NOTICE[] PROGMEM = "RT again: reset";
static_assert(fitsNotification(sizeof(KEYS_CLOSED_NOTICE)) &&
                  fitsNotification(sizeof(KEY_RESET_AGAIN_NOTICE)),
              "a notification fits every panel");

// The first status line during the watch (KeyGeometry::WATCH_LINE_CHARS).
const char KEY_WATCH_LINE[] PROGMEM = "Hands off: watching 60 s";
static_assert(sizeof(KEY_WATCH_LINE) - 1 == KeyGeometry::WATCH_LINE_CHARS &&
                  KeyWatch::SECONDS == 60,
              "the watch's line, its width and its time");

// What a key's cell looks like is KeyGeometry::faceOf()'s.
constexpr uint16_t KEY_INK_BORDER = 0x5AEB;  // light gray, around the keys of the drawing
// "No frame", for a key too small to have one. Not a colour that is used:
// pure blue.
constexpr uint16_t KEY_NO_BORDER = 0x001F;

// How large the two views are drawn depends on the display, and so do the
// lines under them: KeyGeometry.h.

namespace {

// The GFX, its next text in `ink` (as Ink::device() gives it on this
// display) from (x, y): where each line of the test's own text begins. Not
// inlined: a copy at every line.
__attribute__((noinline)) Adafruit_GFX& textAt(int16_t x, int16_t y, uint16_t ink) {
  Adafruit_GFX& gfx = M1Shield.getGFX();
  gfx.setTextColor(Ink::device(ink));
  gfx.setCursor(x, y);
  return gfx;
}

// A packed text where the GFX's cursor is (PackedText.h).
__attribute__((noinline)) void printOn(Print& out, PackedText text) {
  TextReader reader(text);
  for (char c = reader.next(); c != '\0'; c = reader.next()) {
    out.write(c);
  }
}

}  // namespace

KeyboardTester::KeyboardTester() : ContentScreen() {
  _lastUpdate = 0;
  _currentMode = Mode::GRAPHICAL;
  _needsFullRedraw = true;
  _headerStale = false;
  _allPressedLogged = false;
  _shownClosedAtEntry = 0;
  _statusX = 0;
  _statusY = NO_STATUS_LINE;
  _shownTested = NOTHING_SHOWN;
  _done = false;
  _recorded = false;
  _shownFooter = NOTHING_SHOWN;  // set in open(), once the bus is asked for
  _notice = nullptr;
  _busTrusted = false;

  // The view's name: the log names the screen by it as it opens, before the
  // bus is asked for (open()).
  setTitleF(_viewTitle());
}

// What the footer has to say now: KeyGeometry::footerHints().
uint8_t KeyboardTester::_footerNow() const {
  return KeyGeometry::footerHints(_bus.held(), _done, _done ? _page.count() : 0, _recorded,
                                  _watch.on(), _busTrusted);
}

// The footer of what is shown: the keys', the watch's, the Done page's, or
// without the bus the views'. LT:Watch is a fifth hint, where the panel
// shows one; LEFT starts the watch on every panel. Not drawn: loop() and
// open() draw it.
void KeyboardTester::_setFooter() {
  const uint8_t hints = _footerNow();
  const __FlashStringHelper* items[5];
  uint8_t count = 0;
  items[count++] = Hint::back();
  if (hints & KeyGeometry::HINT_STOP) {
    items[count++] = F("LT:Stop");
  }
  if (hints & KeyGeometry::HINT_RESET) {
    items[count++] = F("RT:Reset");
  }
  if (hints & KeyGeometry::HINT_VIEW) {
    items[count++] = F("DN:View");
  }
  if (hints & KeyGeometry::HINT_VIEWS) {
    items[count++] = F("UP/DN:View");
  }
  if (hints & KeyGeometry::HINT_DONE) {
    items[count++] = F("SEL:Done");
  }
  if (hints & KeyGeometry::HINT_TICK) {
    items[count++] = F("SEL:Tick");
  }
  if (hints & KeyGeometry::HINT_RECORD) {
    items[count++] = F("RT:Record");
  }
  if (hints & KeyGeometry::HINT_WATCH) {
    items[count++] = F("LT:Watch");
  }
  setButtonItemsF(items, Notices::hintsShown(count, M1Shield.getScreenWidth(), false));
  _shownFooter = hints;
}

// The name of the view that is shown: what the log calls it.
const __FlashStringHelper* KeyboardTester::_viewTitle() const {
  return _currentMode == Mode::MATRIX ? F("Key Matrix") : ScreenName::keyboard();
}

// The title: the Done page's, without the bus "Keys: No bus" in either view,
// the watch's while it runs, or the view's name. A watch's end sets its own
// (_endWatch()).
const __FlashStringHelper* KeyboardTester::_modeTitle() const {
  if (_done) {
    return F("Keys: Done");
  }
  if (!_bus.held()) {
    return F("Keys: No bus");
  }
  if (_watch.on()) {
    return F("Keys: Watch");
  }
  return _viewTitle();
}

void KeyboardTester::_updateModeTitle() {
  setTitleF(_modeTitle());
}

bool KeyboardTester::open() {
  // The bus is taken, and the keys read, before the screen is drawn: drawn
  // first, it showed "Bus not available" for a frame each time it opened,
  // the bus not being held yet. A takeover needs no active screen. The ROM
  // canary is asked before a key is read, and where it does not agree the
  // bus is taken again, up to twice (acquireTrusted()): the keys are read
  // either way, and what is recorded is kept for the ledger only where it
  // agreed (_record()).
  if (acquireTrusted(_bus, F("keyboard test"), _busTrusted)) {
    // The library reports changes from here on, so a key that is already
    // closed never shows up as one. What is closed now is read separately.
    Globals.keyboard.update();
    logInfo(TX("Keyboard: START keys=%u"), KeyTest::State::keyCount());
    _readKeysAtEntry();
  } else {
    // No key is read: there is no progress to reset (_setFooter()).
    _updateModeTitle();  // "Keys: No bus"
  }
  _setFooter();

  // Draws all of it: the title, the view and the footer. Its notice can
  // follow at once: no redraw waits to paint over it (_notice).
  const bool result = ContentScreen::open();

  if (!_bus.held()) {
    notifyOnEveryPanel(*this, busRefusedText());
  } else if (_keys.closedAtEntryCount() != 0) {
    notifyOnEveryPanel(*this, (const __FlashStringHelper*)KEYS_CLOSED_NOTICE);
  }
  return result;
}

// The keys that are closed as the test begins: held by the operator, or stuck.
void KeyboardTester::_readKeysAtEntry() {
  uint8_t rows[KeyboardLayout::ROWS];
  for (uint8_t row = 0; row < KeyboardLayout::ROWS; row++) {
    rows[row] = Model1.readMemory(KeyboardLayout::rowAddress(row));
  }
  _keys.begin(rows);
  _allPressedLogged = false;

  if (_keys.closedAtEntryCount() == 0) {
    return;
  }
  for (uint8_t row = 0; row < KeyboardLayout::ROWS; row++) {
    _logRow(TX("Keyboard: closed at entry, row %u (%04X): %s"), row, _keys.closedAtEntry(row));
  }
  if (_keys.everyPositionClosedAtEntry()) {
    logWarn(TX("Keyboard: every position reads closed - Model I off, or a bus or decode fault"));
  }
}

// One warning for the keys in `mask` of a row; nothing for an empty mask.
// The text takes the row, its address and the keys' labels.
void KeyboardTester::_logRow(PackedText text, uint8_t row, uint8_t mask) {
  if (mask == 0) {
    return;
  }
  char labels[KeyTest::ROW_LABELS_SIZE];
  KeyTest::formatLabels(row, mask, labels);
  logWarn(text, row, KeyboardLayout::rowAddress(row), labels);
}

// What the test found, for the serial log: the keys nobody pressed are the
// result, and they are gone once the screen is.
void KeyboardTester::_logSummary() {
  const uint8_t tested = _keys.testedCount();
  if (tested == 0 && _keys.closedAtEntryCount() == 0) {
    logInfo(TX("Keyboard: no key pressed"));
    return;
  }
  logInfo(TX("Keyboard: %u of %u keys pressed"), tested, KeyTest::State::keyCount());

  for (uint8_t row = 0; row < KeyboardLayout::ROWS; row++) {
    _logRow(TX("Keyboard: still closed since entry, row %u (%04X): %s"), row,
            _keys.closedAtEntry(row));
  }
  if (tested == 0) {
    return;  // nobody tried: a list of all keys says nothing
  }
  for (uint8_t row = 0; row < KeyboardLayout::ROWS; row++) {
    _logRow(TX("Keyboard: not pressed, row %u (%04X): %s"), row, _keys.notPressed(row));
  }

  // Keys that fail together usually share what selects or reads them.
  uint8_t index = 0;
  switch (_keys.notPressedShare(index)) {
    case KeyTest::SharedLine::ROW:
      logWarn(TX("Keyboard: all of them are in row %u - check address line A%u"), index, index);
      break;
    case KeyTest::SharedLine::COLUMN:
      logWarn(TX("Keyboard: all of them are in column %u - check data line D%u"), index, index);
      break;
    case KeyTest::SharedLine::NONE:
      break;
  }
}

void KeyboardTester::close() {
  // The bus back to the Z80, where this screen held it.
  const bool tested = _bus.held();
  _bus.release();
  // A watch that MENU ends has its last line too.
  if (_watch.on()) {
    _endWatch();
  }
  if (tested) {
    _logSummary();
  }

  // The LED follows the keys while this screen is open; it does not carry
  // over into the menu.
  StatusLed::off();

  ContentScreen::close();
}

// Everything is drawn from here. A button only sets _needsFullRedraw, and a
// pass that drew something ends with one M1Shield.display(), which a buffered
// display needs.
void KeyboardTester::loop() {
  ContentScreen::loop();  // a notification times out there

  bool drawn = false;
  unsigned long currentTime = millis();

  // Update keyboard status every KEY_POLL_MS ms for responsive key detection
  if (_bus.held() && currentTime - _lastUpdate > KEY_POLL_MS) {
    _lastUpdate = currentTime;
    _pollKeys(currentTime);
    if (_watch.over(currentTime)) {
      _endWatch();
    }

    // The keys whose state changed. Not when everything is redrawn anyway.
    if (!_needsFullRedraw && isActive()) {
      Adafruit_GFX& gfx = M1Shield.getGFX();
      gfx.startWrite();
      drawn = _drawKeys(false);
      gfx.endWrite();
    }
  }

  // The view was switched or the progress reset.
  if (_needsFullRedraw) {
    _drawContent();
    drawn = true;
  }

  // A new view has a new title, and setting a title does not draw it.
  if (_headerStale) {
    _drawHeader();
    _headerStale = false;
    drawn = true;
  }

  // The footer follows the page: the keys', the Done page's - where it
  // changes as lines go and once the result is recorded. A notice showing
  // in its place ("Recorded") keeps it until it goes.
  if (isActive() && _footerNow() != _shownFooter) {
    _setFooter();
    _refreshFooter();
    drawn = true;
  }

  if (drawn) {
    M1Shield.display();
  }

  // A notice once what came with it is drawn (_notice).
  if (_notice != nullptr) {
    notifyOnEveryPanel(*this, _notice);
    _notice = nullptr;
  }
}

// Takes in what the keys did since the last call, at `now`, and sets the LED
// and the progress bar. Draws nothing.
void KeyboardTester::_pollKeys(uint32_t now) {
  bool anyNewKeyTested = false;

  KeyboardChangeIterator it = Globals.keyboard.changes();
  while (it.hasNext()) {
    const uint8_t row = it.row();
    const uint8_t col = it.column();

    if (row < KeyboardLayout::ROWS && col < KeyboardLayout::COLUMNS) {
      // The log names a key as the screen does.
      char label[KeyboardLayout::LABEL_SIZE];
      KeyboardLayout::copyLabel(row, col, label);

      if (it.wasJustPressed()) {
        // During the watch the key closed by itself: the watch's, not the
        // tally's (KeyWatch::keyDown()).
        const bool watched = _watch.on();
        if (KeyWatch::keyDown(_watch, _keys, row, col)) {
          anyNewKeyTested = true;
        }
        if (watched) {
          logWarn(TX("Keyboard: WATCH key %s closed at %u s"), label, _watch.second(now));
        } else {
          logInfo(TX("Keyboard: key %s down (row %u, col %u)"), label, row, col);
        }
      } else if (it.wasReleased()) {
        if (_keys.look(row, col) == KeyTest::Look::CLOSED_AT_ENTRY) {
          logInfo(TX("Keyboard: key %s opened, it was closed at entry"), label);
        } else {
          LOG_DEBUG(F("Keyboard: key %s up (row %u, col %u)"), label, row, col);
        }
        _keys.release(row, col);
      }
    }

    it.next();
  }

  if (anyNewKeyTested && _done) {
    _seenOnDone();
  }

  // The LED follows the keys: green for the moment a key is pressed for the
  // first time, white while any key is down, blue while none is.
  if (anyNewKeyTested) {
    M1Shield.setLEDColor(COLOR_GREEN);
  } else if (_keys.anyDown()) {
    M1Shield.setLEDColor(COLOR_WHITE);
  } else {
    M1Shield.setLEDColor(COLOR_BLUE);
  }

  // Progress: the keys pressed, of the keys there are. Matrix positions
  // without a key do not count, or 100% could never be reached. During the
  // watch, its time.
  const uint8_t total = KeyTest::State::keyCount();
  const uint8_t tested = _keys.testedCount();
  setProgressValue(_watch.on() ? _watch.percent(now) : (uint8_t)((tested * 100UL) / total));
  if (tested == total && !_allPressedLogged) {
    _allPressedLogged = true;
    logInfo(TX("Keyboard: all %u keys pressed"), total);
    _notice = F("All keys pressed");  // once: the progress bar alone is easy to miss
  }

  // The note under the keys counts those closed at entry.
  if (_keys.closedAtEntryCount() != _shownClosedAtEntry) {
    _needsFullRedraw = true;
  }
}

// The whole view, on a cleared content area. Called by the framework when
// the screen opens, and by loop().
void KeyboardTester::_drawContent() {
  // Only draw when screen is active
  if (!isActive())
    return;

  Adafruit_GFX& gfx = M1Shield.getGFX();
  gfx.startWrite();

  gfx.fillRect(_getContentLeft(), _getContentTop(), _getContentWidth(), _getContentHeight(),
               M1Shield.convertColor(Ink::BACKGROUND));
  _drawKeys(true);

  gfx.endWrite();
  _needsFullRedraw = false;
}

// Draws the current view: all of it, or only the keys whose look has changed.
// Returns whether anything was drawn.
bool KeyboardTester::_drawKeys(bool fullDraw) {
  if (_done) {
    _keys.clearDirty();
    return fullDraw && _drawDone();
  }
  bool drawn = false;
  switch (_currentMode) {
    case Mode::GRAPHICAL:
      drawn = _drawKeyboard(fullDraw);
      break;
    case Mode::MATRIX:
      drawn = _drawMatrix(fullDraw);
      break;
  }
  // Only now: two keys of the drawing can be the same matrix position.
  _keys.clearDirty();
  return drawn;
}

// The top left corner at which a box of the given size is centred in the
// content area, and never left of or above it.
void KeyboardTester::_centerBox(int boxWidth, int boxHeight, int& x, int& y) const {
  const int left = (int)_getContentLeft();
  const int top = (int)_getContentTop();
  const int spareX = (int)_getContentWidth() - boxWidth;
  const int spareY = (int)_getContentHeight() - boxHeight;
  x = left + (spareX > 0 ? spareX / 2 : 0);
  y = top + (spareY > 0 ? spareY / 2 : 0);
}

// Under the keys, as many of the lines as fit (KeyGeometry::statusLineCount()):
// how many keys have been pressed, and while any are closed since the test
// began, what the yellow ones are. On a display without room the progress
// bar, the notification at entry and the log say it.
void KeyboardTester::_drawStatusLines(int x, int y, uint8_t lines) {
  _statusX = (int16_t)x;
  _statusY = lines >= 1 ? (int16_t)y : NO_STATUS_LINE;
  _shownTested = NOTHING_SHOWN;
  if (!_bus.held()) {
    // Without the bus no key is read, and "0 of 52 keys" would look like a
    // keyboard on which no key works. Where the two lines do not fit, they
    // are drawn in place of the view (_drawRefusedInPlaceOf()).
    if (lines < 2) {
      return;
    }
    Adafruit_GFX& gfx = M1Shield.getGFX();
    gfx.setTextSize(1);
    textAt(x, y, Ink::FAIL).print(busRefusedText());
    gfx.setCursor(x, y + KeyGeometry::STATUS_LINE);
    printOn(gfx, TX("Keys are not read."));
    return;
  }
  _drawTestedCount();

  _shownClosedAtEntry = _keys.closedAtEntryCount();
  y += KeyGeometry::STATUS_LINE;
  if (_shownClosedAtEntry == 0 || lines < 3) {
    return;
  }

  Adafruit_GFX& gfx = M1Shield.getGFX();
  gfx.setTextSize(1);
  textAt(x, y, Ink::WARN);
  if (_keys.everyPositionClosedAtEntry()) {
    printOn(gfx, TX("Every key reads closed."));
    gfx.setCursor(x, y + KeyGeometry::STATUS_LINE);
    printOn(gfx, TX("Is the Model I on?"));
    return;
  }
  gfx.print(_shownClosedAtEntry);
  printOn(gfx,
          _shownClosedAtEntry == 1 ? TX(" key closed at entry.") : TX(" keys closed at entry."));
  gfx.setCursor(x, y + KeyGeometry::STATUS_LINE);
  printOn(gfx, TX("Not held by you? Stuck."));
}

// Without the bus, where the two lines that say so do not fit under a view
// `viewHeight` high (the keys on a 128x64 panel, the grid on 160 x 128 and
// 320 x 170): they are drawn in its place, with the way back, and true. A
// view of keys that never react looked like a dead keyboard.
bool KeyboardTester::_drawRefusedInPlaceOf(uint16_t viewHeight) {
  if (_bus.held() || KeyGeometry::refusalFitsUnder(viewHeight, _getContentHeight())) {
    return false;
  }
  _statusY = NO_STATUS_LINE;
  _shownTested = NOTHING_SHOWN;
  Adafruit_GFX& gfx = M1Shield.getGFX();
  const int16_t left = (int16_t)(_getContentLeft() + 2);
  const int16_t top = (int16_t)(_getContentTop() + 1);
  gfx.setTextSize(1);
  textAt(left, top, Ink::FAIL).print(busRefusedText());
  printOn(textAt(left, (int16_t)(top + KeyGeometry::STATUS_LINE), Ink::TEXT),
          TX("Keys are not read."));
  // In footer notation: a panel this small has no footer to say it.
  textAt(left, (int16_t)(top + 2 * KeyGeometry::STATUS_LINE), Ink::PROMPT).print(Hint::back());
  return true;
}

// "37 of 52 keys", where the status lines begin - during the watch "Hands
// off: watching 60 s" in its place: the count cannot change then, and the
// full redraw at the watch's end draws it again. Drawn again when the count
// has changed; true when it drew.
bool KeyboardTester::_drawTestedCount() {
  const uint8_t tested = _keys.testedCount();
  if (tested == _shownTested || _statusY == NO_STATUS_LINE) {
    return false;
  }
  _shownTested = tested;

  Adafruit_GFX& gfx = M1Shield.getGFX();
  gfx.fillRect(_statusX, _statusY, 14 * 6, 8, M1Shield.convertColor(Ink::BACKGROUND));
  gfx.setTextSize(1);
  textAt(_statusX, _statusY, tested == KeyTest::State::keyCount() ? Ink::PASS : Ink::TEXT);
  if (_watch.on()) {
    gfx.print((const __FlashStringHelper*)KEY_WATCH_LINE);
    return true;
  }
  gfx.print(tested);
  printOn(gfx, TX(" of "));
  gfx.print(KeyTest::State::keyCount());
  printOn(gfx, TX(" keys"));
  return true;
}

// The keyboard as it is laid out on the machine (KeyboardLayout.h), as large
// as this display allows (KeyGeometry.h).
bool KeyboardTester::_drawKeyboard(bool fullDraw) {
  const KeyGeometry::Drawing drawing =
      KeyGeometry::drawingFor(_getContentWidth(), _getContentHeight());
  if (fullDraw && _drawRefusedInPlaceOf(drawing.height)) {
    return true;
  }
  int startX, startY;
  _centerBox(drawing.width, drawing.height + KeyGeometry::STATUS_HEIGHT, startX, startY);

  bool drawn = false;

  for (uint8_t r = 0; r < KeyboardLayout::DRAWN_ROW_COUNT; r++) {
    const KeyboardLayout::DrawnRow row = KeyboardLayout::drawnRow(r);
    const int rowX = startX + (int)KeyGeometry::rowOffset(drawing, row.offsetEighths);
    for (uint8_t i = 0; i < row.count; i++) {
      const uint8_t key = KeyboardLayout::drawnKey((uint8_t)(row.first + i));
      const uint8_t matrixRow = KeyboardLayout::rowOf(key);
      const uint8_t matrixCol = KeyboardLayout::columnOf(key);

      if (!fullDraw && !_keys.isDirty(matrixRow, matrixCol)) {
        continue;
      }

      // The space bar is wide enough for its name wherever a key holds more
      // than one character.
      char label[KeyboardLayout::DRAWN_LABEL_SIZE];
      KeyboardLayout::copyDrawnLabel(key, label);
      int width = drawing.keyWidth;
      uint8_t labelChars = drawing.labelChars;
      if (key == KeyboardLayout::SPACE_KEY) {
        width = (int)KeyGeometry::spaceBarWidth(drawing);
        labelChars = KeyboardLayout::DRAWN_LABEL_SIZE - 1;
      }
      label[labelChars] = '\0';
      _drawKeyCell(rowX + i * drawing.pitchX, startY + r * drawing.pitchY, width, drawing.keyHeight,
                   label, _keys.look(matrixRow, matrixCol),
                   drawing.border ? KEY_INK_BORDER : KEY_NO_BORDER);
      drawn = true;
    }
  }

  if (fullDraw) {
    _drawStatusLines(startX, startY + (int)drawing.height + KeyGeometry::STATUS_GAP,
                     KeyGeometry::statusLineCount(drawing.height, _getContentHeight()));
  } else if (_drawTestedCount()) {
    drawn = true;
  }
  return drawn;
}

// The key matrix as a grid: eight rows of eight positions, named by their
// lines.
bool KeyboardTester::_drawMatrix(bool fullDraw) {
  const KeyGeometry::Grid grid = KeyGeometry::gridFor(_getContentWidth(), _getContentHeight());
  if (fullDraw && _drawRefusedInPlaceOf(grid.height)) {
    return true;
  }
  int startX, startY;
  _centerBox(grid.width, grid.height + KeyGeometry::STATUS_HEIGHT, startX, startY);
  // The cells begin right of and below the numbers.
  const int cellsX = startX + grid.header;
  const int cellsY = startY + grid.header;

  Adafruit_GFX& gfx = M1Shield.getGFX();

  if (fullDraw) {
    // The columns above the grid and the rows left of it: by the data and
    // address lines they are read on, "D5" and "A3", as the Done page names
    // them, where the header has room; else their numbers.
    const bool named = KeyGeometry::namesLines(grid);
    const int labelWidth = named ? 2 * KeyGeometry::GLYPH_WIDTH : KeyGeometry::GLYPH_WIDTH;
    gfx.setTextColor(Ink::device(Ink::CYAN));
    gfx.setTextSize(1);
    for (int i = 0; i < 8; i++) {
      gfx.setCursor(cellsX + i * grid.cellWidth + (grid.cellWidth - labelWidth) / 2, startY);
      if (named) {
        gfx.print('D');
      }
      gfx.print(i);
      gfx.setCursor(startX, cellsY + i * grid.cellHeight + (grid.cellHeight - 8) / 2);
      if (named) {
        gfx.print('A');
      }
      gfx.print(i);
    }
  }

  bool drawn = false;

  for (uint8_t row = 0; row < 8; row++) {
    for (uint8_t col = 0; col < 8; col++) {
      if (!fullDraw && !_keys.isDirty(row, col)) {
        continue;
      }

      char label[KeyboardLayout::LABEL_SIZE];
      KeyboardLayout::copyLabel(row, col, label);
      label[grid.labelChars] = '\0';
      _drawKeyCell(cellsX + col * grid.cellWidth, cellsY + row * grid.cellHeight,
                   grid.cellWidth - 1, grid.cellHeight - 1, label, _keys.look(row, col),
                   grid.cellHeight > KeyGeometry::GLYPH_HEIGHT + 2 ? Ink::WHITE : KEY_NO_BORDER);
      drawn = true;
    }
  }

  if (fullDraw) {
    _drawStatusLines(startX, startY + (int)grid.height + KeyGeometry::STATUS_GAP,
                     KeyGeometry::statusLineCount(grid.height, _getContentHeight()));
  } else if (_drawTestedCount()) {
    drawn = true;
  }
  return drawn;
}

// One key: a filled rectangle with its label in the middle, and a frame
// where the key has room for one (`border` is KEY_NO_BORDER where not). The
// look is KeyGeometry::faceOf()'s: by the fill on a colour panel, by shapes
// on a monochrome one, which the panel says it is - comparing two inks as
// the panel converts them took the OLEDs for colour panels once library
// 2.2.1 lit the dark green.
void KeyboardTester::_drawKeyCell(int x, int y, int width, int height, const char* label,
                                  KeyTest::Look look, uint16_t border) {
  Adafruit_GFX& gfx = M1Shield.getGFX();
  const bool monochrome = M1Shield.isMonochrome();
  const KeyGeometry::Face face = KeyGeometry::faceOf(look, monochrome);

  gfx.fillRect(x, y, width, height, M1Shield.convertColor(face.fill));
  if (border != KEY_NO_BORDER) {
    // On a monochrome display the frame is white: lit, whatever the gray.
    gfx.drawRect(x, y, width, height, M1Shield.convertColor(monochrome ? Ink::WHITE : border));
  }

  if (face.label) {
    // The label, centred. A character of the size-1 font is 6 x 8 pixels.
    gfx.setTextColor(M1Shield.convertColor(face.ink));
    gfx.setTextSize(1);
    gfx.setCursor(x + (width - (int)strlen(label) * 6 + 1) / 2, y + (height - 8 + 1) / 2);
    gfx.print(label);
  }
  if (face.struck) {
    gfx.drawLine(x, y + height - 1, x + width - 1, y, M1Shield.convertColor(face.ink));
  }
}

Screen* KeyboardTester::actionTaken(ActionTaken action, int8_t offsetX, int8_t offsetY) {
  if (_done) {  // the Done page: MENU back to the keys
    if (action & BUTTON_MENU) {
      _done = false;
    } else if (isJoystickRepeat(action, _joystickRepeat)) {
      return nullptr;
    } else if (action & UP_ANY) {
      _page.move(-1);
    } else if (action & DOWN_ANY) {
      _page.move(1);
    } else if (action & BUTTON_SELECT) {
      _page.tick();
    } else if ((action & RIGHT_ANY) && pressIsDeliberate()) {
      _record();
      oneActionPerPress();  // recorded once, however long RIGHT is held
    } else {
      return nullptr;
    }
    _updateModeTitle();
    _headerStale = true;
    _needsFullRedraw = true;
    return nullptr;
  }
  if (action & BUTTON_MENU) {  // MENU
    if (Screen* back = backToDiagnosis()) {
      return back;
    }
    return makeScreen<MainMenu>();
  }
  if (isJoystickRepeat(action, _joystickRepeat)) {
    return nullptr;  // a joystick held to one side switches the view once at a time
  }

  // The hands-off watch: LEFT begins it, where the bus is held and the ROM
  // canary agreed, and ends it. While it runs nothing else acts but MENU.
  if (action & LEFT_ANY) {
    if (_watch.on()) {
      _endWatch();
    } else if (_bus.held() && _busTrusted) {
      _startWatch();
    }
    oneActionPerPress();  // one press, one start or one end
    return nullptr;
  }
  if (_watch.on()) {
    return nullptr;
  }

  if ((action & BUTTON_SELECT) && _bus.held()) {  // the Done page
    _openDone();
    return nullptr;
  }

  if (action & RIGHT_ANY) {  // Reset the progress: there is none without the bus
    if (_bus.held()) {
      _askOrReset();
    }
    return nullptr;
  }

  if (action & UP_ANY) {  // Cycle to previous mode
    _switchMode(MODE_COUNT - 1);
    return nullptr;
  }

  if (action & DOWN_ANY) {  // Cycle to next mode
    _switchMode(1);
    return nullptr;
  }

  return nullptr;
}

// A press of the reset button. One press must not wipe out a session of key
// presses: the first one asks, a second one within ConfirmWindow::WINDOW_MS
// resets. With nothing pressed yet there is nothing to ask about.
void KeyboardTester::_askOrReset() {
  if (_keys.testedCount() == 0) {
    return;
  }

  const Confirm press = _resetAsk.press(millis(), pressIsDeliberate);
  if (press == Confirm::IGNORED) {
    return;  // the stick that asked, still held: it does not answer
  }
  oneActionPerPress();  // the press that asks does not also answer
  if (press == Confirm::ASKED) {
    logInfo(TX("Keyboard: reset asked for, press again to reset"));
    // On every panel: the first press changes nothing else that shows, and
    // the second wipes the session. A panel without a footer draws it in a
    // band over the keys, which are drawn again when it goes.
    notifyF((const __FlashStringHelper*)KEY_RESET_AGAIN_NOTICE, ConfirmWindow::WINDOW_MS);
    return;
  }

  // What is about to be forgotten goes to the log first.
  _logSummary();
  logInfo(TX("Keyboard: progress reset"));
  _keys.resetProgress();
  _allPressedLogged = false;
  _needsFullRedraw = true;  // loop() draws
}

// The view `step` places further on, around the end. loop() draws it and
// its title.
void KeyboardTester::_switchMode(uint8_t step) {
  // The grid needs eight rows of text; the smallest panel has the keyboard
  // view only.
  if (!KeyGeometry::gridFor(_getContentWidth(), _getContentHeight()).fits) {
    return;
  }
  _currentMode = (Mode)(((uint8_t)_currentMode + step) % MODE_COUNT);
  oneActionPerPress();  // one view a press: each is drawn whole
  _updateModeTitle();
  _needsFullRedraw = true;
  _headerStale = true;
  logInfo(TX("Keyboard: view %S"), _viewTitle());
}

// LEFT: the hands-off watch begins (KeyWatch.h). loop() draws its title, its
// line and its footer; the progress bar shows its time.
void KeyboardTester::_startWatch() {
  _watch.start(millis());
  logInfo(TX("Keyboard: watch begins, hands off for %u s"), KeyWatch::SECONDS);
  _updateModeTitle();  // "Keys: Watch"
  _headerStale = true;
  _needsFullRedraw = true;
}

// Its end - its time up, LEFT again, or MENU: what closed by itself, in the
// log - how many, then row by row as the other lists - and, until the view
// or the page changes, in the title.
void KeyboardTester::_endWatch() {
  const uint8_t closed = _watch.count();
  logByOutcome(closed == 0 ? TestOutcome::PASS : TestOutcome::INCONCLUSIVE,
               TX("Keyboard: watch %u s, %u keys closed by themselves"), _watch.second(millis()),
               closed);
  for (uint8_t row = 0; row < KeyboardLayout::ROWS; row++) {
    _logRow(TX("Keyboard: closed by itself, row %u (%04X): %s"), row, _watch.closedIn(row));
  }
  _watch.stop();
  setTitleF(closed == 0 ? F("Watch: none") : F("Watch: closed"));
  _headerStale = true;
  _needsFullRedraw = true;  // the count in place of the watch's line
}

// The Done page, from what the keys have shown so far.
void KeyboardTester::_openDone() {
  _page.begin(KeyboardEvidence::seenIn(_keys));
  _done = true;
  _updateModeTitle();
  _headerStale = true;
  _needsFullRedraw = true;
  logInfo(TX("Keyboard: done asked, unseenRows=%02X unseenColumns=%02X"), _page.deadRows,
          _page.deadColumns);
}

// A key went down for the first time with the Done page open: its row and
// its column work, and leave the list with their ticks. The other lines
// keep theirs, and the cursor its place as far as the list still reaches.
void KeyboardTester::_seenOnDone() {
  const KeyboardEvidence::DonePage was = _page;
  _page.begin(KeyboardEvidence::seenIn(_keys));
  _page.tickedRows = (uint8_t)(was.tickedRows & _page.deadRows);
  _page.tickedColumns = (uint8_t)(was.tickedColumns & _page.deadColumns);
  const uint8_t count = _page.count();
  _page.cursor = was.cursor < count ? was.cursor : (uint8_t)(count == 0 ? 0 : count - 1);
  if (count != was.count()) {
    _needsFullRedraw = true;  // the list is shorter: loop() draws it
  }
}

// What the Done page says, once a session: each row and column a key of
// which went down passes, each one ticked fails. Nothing pressed and
// nothing ticked records nothing.
void KeyboardTester::_record() {
  if (_recorded) {
    logInfo(TX("Keyboard: recorded already, once a session"));
    _notice = F("Recorded already");
    return;
  }
  const KeyboardEvidence::Seen seen = KeyboardEvidence::seenIn(_keys);
  KeyboardEvidence::Lines lines = KeyboardEvidence::linesOf(seen, _page);
  // A key that went down after the page was last brought up to date: its
  // line works, ticked or not.
  lines.rowsFailed = (uint8_t)(lines.rowsFailed & ~seen.rows);
  lines.columnsFailed = (uint8_t)(lines.columnsFailed & ~seen.columns);
  if (lines.empty()) {
    logInfo(TX("Keyboard: nothing to record, no key pressed"));
    _notice = F("No key pressed");
    return;
  }
  _recorded = true;
  _done = false;
  const bool failed = (lines.rowsFailed | lines.columnsFailed) != 0;
  // Where the ROM canary did not agree as the bus was taken, what the keys
  // showed may be the bus's, not theirs: no verdict, and nothing for the
  // ledger.
  const TestOutcome outcome = _busTrusted ? outcomeOf(failed) : TestOutcome::INCONCLUSIVE;
  Globals.setLastOutcome(TestArea::KEYBOARD, outcome);
  if (outcome == TestOutcome::PASS) {
    logInfo(TX("Keyboard: RESULT PASS passedRows=%02X passedColumns=%02X"), lines.rowsPassed,
            lines.columnsPassed);
  } else {
    logByOutcome(outcome,
                 TX("Keyboard: RESULT %S passedRows=%02X passedColumns=%02X deadRows=%02X "
                    "deadColumns=%02X%S"),
                 Text::outcomeWord(outcome), lines.rowsPassed, lines.columnsPassed,
                 lines.rowsFailed, lines.columnsFailed, _busTrusted ? F("") : F(", ROM canary"));
  }
  if (!_busTrusted) {
    logWarn(TX("Keyboard: not kept for the ledger (ROM canary)"));
    _notice = F("Not kept");
    return;
  }
  Probes::Findings findings;
  findings.clear();
  KeyboardEvidence::note(lines, findings);
  Globals.recordEvidence(findings, F("Keyboard"), TestArea::KEYBOARD);
  _notice = F("Recorded");
}

// The rows and columns none of whose keys went down, a line each with its
// tick, as many as fit around the cursor; the buttons under them.
bool KeyboardTester::_drawDone() {
  Adafruit_GFX& gfx = M1Shield.getGFX();
  const int16_t left = (int16_t)(_getContentLeft() + 2);
  const int16_t top = (int16_t)(_getContentTop() + 1);
  const uint16_t rows = (uint16_t)(_getContentHeight() / 9);
  gfx.setTextSize(1);
  gfx.setTextWrap(false);
  int16_t y = top;
  textAt(left, y, Ink::STEP);
  const uint8_t count = _page.count();
  // A tick says that every key of the line was tried and none went down:
  // the line is recorded dead.
  printOn(gfx, count == 0 ? TX("A key seen in every") : TX("Tick: all keys tried"));
  y = (int16_t)(y + 9);
  // Why RIGHT records no verdict here, in place of a line of the list.
  const uint16_t chrome = _busTrusted ? 3 : 4;
  if (!_busTrusted) {
    printOn(textAt(left, y, Ink::WARN), TX("Bus not reliable"));
    y = (int16_t)(y + 9);
  }
  const uint16_t listRows = rows > chrome ? (uint16_t)(rows - chrome) : 1;
  if (count == 0) {
    printOn(textAt(left, y, Ink::PASS), TX("row and column."));
    y = (int16_t)(y + 9);
  }
  const uint8_t first =
      _page.cursor >= listRows ? (uint8_t)(_page.cursor - listRows + 1) : (uint8_t)0;
  // "> [x] Row 3 (A3) dead" is 21 characters: not on a 128x64 panel, which
  // has 20 after the margin.
  const bool hasRoomForDead = (_getContentWidth() - 2) / KeyGeometry::GLYPH_WIDTH >= 21;
  for (uint8_t i = first; i < count && i < first + listRows; i++) {
    bool isRow = false;
    uint8_t index = 0;
    _page.lineAt(i, isRow, index);
    textAt(left, y, i == _page.cursor ? Ink::VALUE : Ink::TEXT);
    gfx.print(i == _page.cursor ? F("> ") : F("  "));
    gfx.print(_page.ticked(i) ? F("[x] ") : F("[ ] "));
    gfx.print(isRow ? F("Row ") : F("Col "));
    gfx.print(index);
    gfx.print(isRow ? F(" (A") : F(" (D"));
    gfx.print(index);
    gfx.print(')');
    if (_page.ticked(i) && hasRoomForDead) {
      gfx.print(F(" dead"));
    }
    y = (int16_t)(y + 9);
  }
  // In footer notation, as the footer says it where there is one.
  y = (int16_t)(_getContentTop() + _getContentHeight() - 18);
  textAt(left, y, Ink::PROMPT).print(count == 0 ? F("") : F("SEL:Tick"));
  gfx.setCursor(left, (int16_t)(y + 9));
  printOn(gfx, _recorded ? TX("Recorded. M:Back") : TX("RT:Record M:Back"));
  return true;
}
