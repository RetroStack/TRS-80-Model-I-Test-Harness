#include "./KeyboardTester.h"

#include <Adafruit_GFX.h>
#include <Arduino.h>
#include <Keyboard.h>
#include <M1Shield.h>
#include <Model1.h>

#include "../../Buttons.h"
#include "../../ConsoleStyle.h"
#include "../../CountOf.h"
#include "../../KeyGeometry.h"
#include "../../KeyboardLayout.h"
#include "../../ScreenFactory.h"
#include "../../StatusLed.h"
#include "../../Texts.h"
#include "../../globals.h"
#include "../MainMenu.h"

constexpr uint16_t KEY_POLL_MS = 100;  // how often the key matrix is read

// A reset of the progress has to be asked for twice within this time.
constexpr uint16_t KEY_RESET_CONFIRM_MS = 3000;

// Notifications: 12 pixels to the character, 19 of them fit a 240-pixel
// panel. The log lines say them in full.
const char KEYS_CLOSED_NOTICE[] PROGMEM = "Keys read closed";
const char RESET_AGAIN_NOTICE[] PROGMEM = "RT again: reset";
static_assert(sizeof(KEYS_CLOSED_NOTICE) <= 20 && sizeof(RESET_AGAIN_NOTICE) <= 20,
              "a notification fits a 240-pixel panel");

// What a key's cell looks like (RGB565): dark red until the key has been
// pressed, dark green after, white for as long as it is held. Yellow: it was
// already closed when the test began and has not opened since.
constexpr uint16_t KEY_INK_TESTED = 0x0320;
constexpr uint16_t KEY_INK_UNTESTED = 0x8000;
constexpr uint16_t KEY_INK_DOWN = Ink::WHITE;
constexpr uint16_t KEY_INK_CLOSED_AT_ENTRY = Ink::YELLOW;
constexpr uint16_t KEY_INK_BORDER = 0x5AEB;  // light gray, around the keys of the drawing
// "No frame", for a key too small to have one. Not a colour that is used:
// pure blue.
constexpr uint16_t KEY_NO_BORDER = 0x001F;

// How large the two views are drawn depends on the display: KeyGeometry.h.

// The lines under the keys: how many have been pressed, and the note about
// keys that were closed when the test began. Drawn where there is room.
constexpr int KEY_STATUS_GAP = 4;
constexpr int KEY_STATUS_LINE = 10;

KeyboardTester::KeyboardTester() : ContentScreen() {
  _lastUpdate = 0;
  _currentMode = MODE_GRAPHICAL;
  _needsFullRedraw = true;
  _headerStale = false;
  _resetAsked = false;
  _resetAskedAt = 0;
  _allPressedLogged = false;
  _shownClosedAtEntry = 0;
  _statusX = 0;
  _statusY = NO_STATUS_LINE;
  _shownTested = NOTHING_SHOWN;

  _updateModeTitle();

  const __FlashStringHelper* buttons[] = {Hint::back(), F("RT:Reset"), F("UP/DN:View")};
  setButtonItemsF(buttons, countOf(buttons));
}

const __FlashStringHelper* KeyboardTester::_modeTitle() const {
  switch (_currentMode) {
    case MODE_MATRIX:
      return F("Key Matrix");
    case MODE_GRAPHICAL:
      break;
  }
  return ScreenName::keyboard();
}

void KeyboardTester::_updateModeTitle() {
  setTitleF(_modeTitle());
}

bool KeyboardTester::open() {
  // Call parent implementation
  bool result = ContentScreen::open();

  // Activate test signal to allow keyboard access
  if (_bus.acquire(F("keyboard test"))) {
    // The library reports changes from here on, so a key that is already
    // closed never shows up as one. What is closed now is read separately.
    Globals.keyboard.update();
    Globals.logger.infoF(F("Keyboard: START keys=%u"), KeyTest::State::keyCount());
    _readKeysAtEntry();
  } else {
    // No key is read: there is no progress to reset.
    const __FlashStringHelper* buttons[] = {Hint::back(), F("UP/DN:View")};
    setButtonItemsF(buttons, countOf(buttons));
    _drawFooter();
    if (!isSmallDisplay()) {
      notifyF(busRefusedText());
    }
  }

  // Force a full redraw when opening
  _needsFullRedraw = true;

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
    _logRow(F("Keyboard: closed at entry, row %u (%04X): %s"), row, _keys.closedAtEntry(row));
  }
  if (_keys.everyPositionClosedAtEntry()) {
    Globals.logger.warnF(
        F("Keyboard: every position reads closed - Model I off, or a bus or decode fault"));
  }
  if (!isSmallDisplay()) {
    notifyF((const __FlashStringHelper*)KEYS_CLOSED_NOTICE);
  }
}

// One warning for the keys in `mask` of a row; nothing for an empty mask.
// The text takes the row, its address and the keys' labels.
void KeyboardTester::_logRow(const __FlashStringHelper* text, uint8_t row, uint8_t mask) {
  if (mask == 0) {
    return;
  }
  char labels[KeyTest::ROW_LABELS_SIZE];
  KeyTest::formatLabels(row, mask, labels);
  Globals.logger.warnF(text, row, KeyboardLayout::rowAddress(row), labels);
}

// What the test found, for the serial log: the keys nobody pressed are the
// result, and they are gone once the screen is.
void KeyboardTester::_logSummary() {
  const uint8_t tested = _keys.testedCount();
  if (tested == 0 && _keys.closedAtEntryCount() == 0) {
    Globals.logger.infoF(F("Keyboard: no key pressed"));
    return;
  }
  Globals.logger.infoF(F("Keyboard: %u of %u keys pressed"), tested, KeyTest::State::keyCount());

  for (uint8_t row = 0; row < KeyboardLayout::ROWS; row++) {
    _logRow(F("Keyboard: still closed since entry, row %u (%04X): %s"), row,
            _keys.closedAtEntry(row));
  }
  if (tested == 0) {
    return;  // nobody tried: a list of all keys says nothing
  }
  for (uint8_t row = 0; row < KeyboardLayout::ROWS; row++) {
    _logRow(F("Keyboard: not pressed, row %u (%04X): %s"), row, _keys.notPressed(row));
  }

  // Keys that fail together usually share what selects or reads them.
  uint8_t index = 0;
  switch (_keys.notPressedShare(index)) {
    case KeyTest::SharedLine::ROW:
      Globals.logger.warnF(F("Keyboard: all of them are in row %u - check address line A%u"), index,
                           index);
      break;
    case KeyTest::SharedLine::COLUMN:
      Globals.logger.warnF(F("Keyboard: all of them are in column %u - check data line D%u"), index,
                           index);
      break;
    case KeyTest::SharedLine::NONE:
      break;
  }
}

void KeyboardTester::close() {
  // Deactivate test signal when screen is closed
  const bool tested = _bus.held();
  _bus.release();
  if (tested) {
    _logSummary();
  }

  // The LED follows the keys while this screen is open; it does not carry
  // over into the menu.
  StatusLed::off();

  // Call parent implementation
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
    _pollKeys();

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

  if (drawn) {
    M1Shield.display();
  }
}

// Takes in what the keys did since the last call, and sets the LED and the
// progress bar. Draws nothing.
void KeyboardTester::_pollKeys() {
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
        if (_keys.press(row, col)) {
          anyNewKeyTested = true;
        }
        Globals.logger.infoF(F("Keyboard: key %s down (row %u, col %u)"), label, row, col);
      } else if (it.wasReleased()) {
        if (_keys.look(row, col) == KeyTest::Look::CLOSED_AT_ENTRY) {
          Globals.logger.infoF(F("Keyboard: key %s opened, it was closed at entry"), label);
        } else {
          LOG_DEBUG(F("Keyboard: key %s up (row %u, col %u)"), label, row, col);
        }
        _keys.release(row, col);
      }
    }

    it.next();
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
  // without a key do not count, or 100% could never be reached.
  const uint8_t total = KeyTest::State::keyCount();
  const uint8_t tested = _keys.testedCount();
  setProgressValue((uint8_t)((tested * 100UL) / total));
  if (tested == total && !_allPressedLogged) {
    _allPressedLogged = true;
    Globals.logger.infoF(F("Keyboard: all %u keys pressed"), total);
    notifyF(F("All keys pressed"));  // once: the progress bar alone is easy to miss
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
  bool drawn = false;
  switch (_currentMode) {
    case MODE_GRAPHICAL:
      drawn = _drawKeyboard(fullDraw);
      break;
    case MODE_MATRIX:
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

// Under the keys, where there is room: how many keys have been pressed, and
// while any are closed since the test began, what the yellow ones are. On a
// display without room the progress bar, the notice at entry and the log say
// it.
void KeyboardTester::_drawStatusLines(int x, int y) {
  const int bottom = (int)(_getContentTop() + _getContentHeight());
  _statusX = (int16_t)x;
  _statusY = y + 8 <= bottom ? (int16_t)y : NO_STATUS_LINE;
  _shownTested = NOTHING_SHOWN;
  if (!_bus.held()) {
    // Without the bus no key is read, and "0 of 52 keys" would look like a
    // keyboard on which no key works.
    if (_statusY == NO_STATUS_LINE) {
      return;
    }
    Adafruit_GFX& gfx = M1Shield.getGFX();
    gfx.setTextSize(1);
    gfx.setTextColor(Ink::device(Ink::FAIL));
    gfx.setCursor(x, y);
    gfx.print(busRefusedText());
    if (y + KEY_STATUS_LINE + 8 <= bottom) {
      gfx.setCursor(x, y + KEY_STATUS_LINE);
      gfx.print(F("Keys are not read."));
    }
    return;
  }
  _drawTestedCount();

  _shownClosedAtEntry = _keys.closedAtEntryCount();
  y += KEY_STATUS_LINE;
  if (_shownClosedAtEntry == 0 || y + 2 * KEY_STATUS_LINE - 2 > bottom) {
    return;
  }

  Adafruit_GFX& gfx = M1Shield.getGFX();
  gfx.setTextSize(1);
  gfx.setTextColor(Ink::device(Ink::WARN));
  gfx.setCursor(x, y);
  if (_keys.everyPositionClosedAtEntry()) {
    gfx.print(F("Every key reads closed."));
    gfx.setCursor(x, y + KEY_STATUS_LINE);
    gfx.print(F("Is the Model I on?"));
    return;
  }
  gfx.print(_shownClosedAtEntry);
  gfx.print(_shownClosedAtEntry == 1 ? F(" key closed at entry.") : F(" keys closed at entry."));
  gfx.setCursor(x, y + KEY_STATUS_LINE);
  gfx.print(F("Not held by you? Stuck."));
}

// "37 of 52 keys", where the status lines begin. Drawn again when the count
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
  gfx.setTextColor(Ink::device(tested == KeyTest::State::keyCount() ? Ink::PASS : Ink::TEXT));
  gfx.setCursor(_statusX, _statusY);
  gfx.print(tested);
  gfx.print(F(" of "));
  gfx.print(KeyTest::State::keyCount());
  gfx.print(F(" keys"));
  return true;
}

// The keyboard as it is laid out on the machine (KeyboardLayout.h), as large
// as this display allows (KeyGeometry.h).
bool KeyboardTester::_drawKeyboard(bool fullDraw) {
  const KeyGeometry::Drawing drawing =
      KeyGeometry::drawingFor(_getContentWidth(), _getContentHeight());
  int startX, startY;
  _centerBox(drawing.width, drawing.height + KEY_STATUS_GAP + 3 * KEY_STATUS_LINE, startX, startY);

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
    _drawStatusLines(startX, startY + (int)drawing.height + KEY_STATUS_GAP);
  } else if (_drawTestedCount()) {
    drawn = true;
  }
  return drawn;
}

// The key matrix as a grid: eight rows of eight positions, numbered.
bool KeyboardTester::_drawMatrix(bool fullDraw) {
  const KeyGeometry::Grid grid = KeyGeometry::gridFor(_getContentWidth(), _getContentHeight());
  int startX, startY;
  _centerBox(grid.width, grid.height + KEY_STATUS_GAP + 3 * KEY_STATUS_LINE, startX, startY);
  // The cells begin right of and below the numbers.
  const int cellsX = startX + grid.header;
  const int cellsY = startY + grid.header;

  Adafruit_GFX& gfx = M1Shield.getGFX();

  if (fullDraw) {
    // The numbers of the columns above the grid and of the rows left of it.
    gfx.setTextColor(Ink::device(Ink::CYAN));
    gfx.setTextSize(1);
    for (int i = 0; i < 8; i++) {
      gfx.setCursor(cellsX + i * grid.cellWidth + (grid.cellWidth - 6) / 2, startY);
      gfx.print(i);
      gfx.setCursor(startX, cellsY + i * grid.cellHeight + (grid.cellHeight - 8) / 2);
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
                   grid.cellHeight > KeyGeometry::CHAR_HEIGHT + 2 ? Ink::WHITE : KEY_NO_BORDER);
      drawn = true;
    }
  }

  if (fullDraw) {
    _drawStatusLines(startX, startY + (int)grid.height + KEY_STATUS_GAP);
  } else if (_drawTestedCount()) {
    drawn = true;
  }
  return drawn;
}

// One key: a filled rectangle with its label in the middle, and a frame
// where the key has room for one (`border` is KEY_NO_BORDER where not).
//
// A colour display tells the four looks apart by the fill. A monochrome one
// has two colours, and the dark red and the dark green of "not pressed yet"
// and "pressed" are both black there. It gets shapes instead: an empty key
// has not been pressed, a filled one has, a filled one without its label is
// down right now, and a struck-through one was closed when the test began.
void KeyboardTester::_drawKeyCell(int x, int y, int width, int height, const char* label,
                                  KeyTest::Look look, uint16_t border) {
  Adafruit_GFX& gfx = M1Shield.getGFX();
  const bool monochrome =
      M1Shield.convertColor(KEY_INK_TESTED) == M1Shield.convertColor(KEY_INK_UNTESTED);

  uint16_t bgColor = KEY_INK_UNTESTED;
  uint16_t textColor = Ink::WHITE;
  bool showLabel = true;
  bool strike = false;
  switch (look) {
    case KeyTest::Look::UNTESTED:
      break;
    case KeyTest::Look::TESTED:
      bgColor = KEY_INK_TESTED;
      if (monochrome) {
        bgColor = Ink::WHITE;
        textColor = Ink::BLACK;
      }
      break;
    case KeyTest::Look::DOWN:
      bgColor = KEY_INK_DOWN;
      textColor = Ink::BLACK;
      showLabel = !monochrome;
      break;
    case KeyTest::Look::CLOSED_AT_ENTRY:
      bgColor = KEY_INK_CLOSED_AT_ENTRY;
      textColor = Ink::BLACK;
      if (monochrome) {
        bgColor = Ink::BLACK;
        textColor = Ink::WHITE;
        strike = true;
      }
      break;
  }

  gfx.fillRect(x, y, width, height, M1Shield.convertColor(bgColor));
  if (border != KEY_NO_BORDER) {
    // The gray of the frame is black on a monochrome display too.
    gfx.drawRect(x, y, width, height, M1Shield.convertColor(monochrome ? Ink::WHITE : border));
  }

  if (showLabel) {
    // The label, centred. A character of the size-1 font is 6 x 8 pixels.
    gfx.setTextColor(M1Shield.convertColor(textColor));
    gfx.setTextSize(1);
    gfx.setCursor(x + (width - (int)strlen(label) * 6 + 1) / 2, y + (height - 8 + 1) / 2);
    gfx.print(label);
  }
  if (strike) {
    gfx.drawLine(x, y + height - 1, x + width - 1, y, M1Shield.convertColor(Ink::WHITE));
  }
}

Screen* KeyboardTester::actionTaken(ActionTaken action, int8_t offsetX, int8_t offsetY) {
  if (action & BUTTON_MENU) {  // MENU
    return makeScreen<MainMenu>();
  }
  if (isJoystickRepeat(action, _joystickRepeat)) {
    return nullptr;  // a joystick held to one side switches the view once at a time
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
// presses: the first one asks, a second one within KEY_RESET_CONFIRM_MS
// resets. With nothing pressed yet there is nothing to ask about.
void KeyboardTester::_askOrReset() {
  if (_keys.testedCount() == 0) {
    return;
  }

  const unsigned long now = millis();
  const bool asked = _resetAsked && now - _resetAskedAt < KEY_RESET_CONFIRM_MS;
  if (asked && !pressIsDeliberate()) {
    return;  // the stick that asked, still held: it does not answer
  }
  if (!asked) {
    _resetAsked = true;
    _resetAskedAt = now;
    Globals.logger.infoF(F("Keyboard: reset asked for, press again to reset"));
    if (!isSmallDisplay()) {
      notifyF((const __FlashStringHelper*)RESET_AGAIN_NOTICE, KEY_RESET_CONFIRM_MS);
    }
    return;
  }

  // What is about to be forgotten goes to the log first.
  _logSummary();
  Globals.logger.infoF(F("Keyboard: progress reset"));
  _keys.resetProgress();
  _resetAsked = false;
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
  _currentMode = (DisplayMode)((_currentMode + step) % MODE_COUNT);
  _updateModeTitle();
  _needsFullRedraw = true;
  _headerStale = true;
  Globals.logger.infoF(F("Keyboard: view %S"), _modeTitle());
}
