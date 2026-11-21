#include "./KeyboardTester.h"

#include <Adafruit_GFX.h>
#include <Arduino.h>
#include <Keyboard.h>
#include <M1Shield.h>

#include "../../ConsoleStyle.h"
#include "../../CountOf.h"
#include "../../KeyboardLayout.h"
#include "../../ScreenFactory.h"
#include "../../StatusLed.h"
#include "../../globals.h"
#include "../MainMenu.h"

constexpr uint16_t KEY_HIGHLIGHT_MS = 500;  // how long a key stays highlighted after a press
constexpr uint16_t KEY_POLL_MS = 100;       // how often the key matrix is read

// What a key's cell looks like (RGB565): white while it is highlighted, dark
// green once it has been pressed, dark red until then.
constexpr uint16_t KEY_INK_TESTED = 0x0320;
constexpr uint16_t KEY_INK_UNTESTED = 0x8000;
constexpr uint16_t KEY_INK_BORDER = 0x5AEB;  // light gray, around the keys of the drawing

// The drawing of the keyboard, in pixels. Its longest row has 14 keys, so it
// needs a content area at least 306 pixels wide; on a narrower display it is
// clipped.
constexpr int KEY_WIDTH = 20;
constexpr int KEY_HEIGHT = 18;
constexpr int KEY_GAP = 2;
constexpr int KEY_SPACE_BAR_WIDTH = 120;
constexpr int KEY_DRAWING_WIDTH = 14 * (KEY_WIDTH + KEY_GAP) - KEY_GAP;
constexpr int KEY_DRAWING_HEIGHT = 5 * (KEY_HEIGHT + 5) + 20;  // four rows, the space bar, gaps

// The 8 x 8 grid of the matrix view, with a line of numbers above and to the
// left of it.
constexpr int KEY_CELL_WIDTH = 30;
constexpr int KEY_CELL_HEIGHT = 15;
constexpr int KEY_GRID_HEADER = 18;

KeyboardTester::KeyboardTester() : ContentScreen() {
  _lastUpdate = 0;
  _currentMode = MODE_GRAPHICAL;
  _needsFullRedraw = true;

  _resetKeyState();

  updateModeTitle();

  const __FlashStringHelper *buttons[] = {F("M:Menu"), F("RT:Reset"), F("UP:Prev"), F("DN:Next")};
  setButtonItemsF(buttons, countOf(buttons));
}

void KeyboardTester::updateModeTitle() {
  switch (_currentMode) {
    case MODE_GRAPHICAL:
      setTitleF(F("Graphical Test"));
      break;
    case MODE_MATRIX:
      setTitleF(F("Matrix Test"));
      break;
  }
}

bool KeyboardTester::open() {
  // Call parent implementation
  bool result = ContentScreen::open();

  // Activate test signal to allow keyboard access
  if (_bus.acquire(F("Keyboard test"))) {
    Globals.keyboard.update();  // Keep keyboard state current
  } else if (!isSmallDisplay()) {
    notifyF(busRefusedText());
  }

  // Force a full redraw when opening
  _needsFullRedraw = true;

  return result;
}

void KeyboardTester::close() {
  // Deactivate test signal when screen is closed
  _bus.release();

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
      Adafruit_GFX &gfx = M1Shield.getGFX();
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

  if (drawn) {
    M1Shield.display();
  }
}

void KeyboardTester::_resetKeyState() {
  memset(_keyTested, 0, sizeof(_keyTested));
  memset(_keyJustPressed, 0, sizeof(_keyJustPressed));
  memset(_keyHighlightTime, 0, sizeof(_keyHighlightTime));
}

// Reads what the keys did since the last call: what is tested, what was just
// pressed, the LED and the progress bar. Draws nothing.
void KeyboardTester::_pollKeys() {
  unsigned long currentTime = millis();

  // Reset just pressed state; will be set in the next section if it was just pressed
  memset(_keyJustPressed, 0, sizeof(_keyJustPressed));

  // Use keyboard iterator to get all key changes
  KeyboardChangeIterator it = Globals.keyboard.changes();
  bool anyPressed = false;
  bool anyNewKeyTested = false;
  while (it.hasNext()) {
    uint8_t row = it.row();
    uint8_t col = it.column();
    uint8_t keyValue = it.keyValue();

    // Update the key state directly for this specific position
    if (row < 8 && col < 8) {
      bool isPressed = it.isPressed();
      if (isPressed) {
        anyPressed = true;
        _keyHighlightTime[row][col] = currentTime;
      } else {
        if (currentTime - _keyHighlightTime[row][col] > KEY_HIGHLIGHT_MS) {
          _keyHighlightTime[row][col] = 0;
        }
      }

      // Mark key as just-pressed and tested when pressed
      if (it.wasJustPressed()) {
        if (!_keyTested[row][col]) {
          anyNewKeyTested = true;  // Track if we discovered a new key
        }
        _keyTested[row][col] = true;
        _keyJustPressed[row][col] = true;
      }
    }

    // Log key activity
    if (it.wasJustPressed() || it.wasReleased()) {
      String keyName = it.keyName();
      Globals.logger.infoF(F("Key %S: %s (0x%02X) at row %d, col %d"),
                           it.wasJustPressed() ? F("pressed") : F("released"), keyName.c_str(),
                           keyValue, row, col);
    }

    it.next();
  }

  // Enhanced LED feedback for keyboard testing
  if (anyNewKeyTested) {
    // Flash green when a new key is discovered/tested
    M1Shield.setLEDColor(COLOR_GREEN);
  } else if (anyPressed) {
    // White for any key currently pressed
    M1Shield.setLEDColor(COLOR_WHITE);
  } else {
    // Blue for idle/waiting state
    M1Shield.setLEDColor(COLOR_BLUE);
  }

  // Calculate and update testing progress.
  // Count only positions with a physical key behind them: rows 3 and 7 are
  // mostly empty, so a denominator of 64 meant progress could never reach
  // 100% no matter how many keys the operator pressed.
  uint16_t totalKeys = 0;
  uint16_t testedKeys = 0;
  for (uint8_t row = 0; row < 8; row++) {
    for (uint8_t col = 0; col < 8; col++) {
      if (!KeyboardLayout::hasKeyAt(row, col)) {
        continue;
      }
      totalKeys++;
      if (_keyTested[row][col]) {
        testedKeys++;
      }
    }
  }

  // Update progress (0-100%)
  uint8_t progress = totalKeys ? (uint8_t)((testedKeys * 100UL) / totalKeys) : 0;
  setProgressValue(progress);
}

// The whole view, on a cleared content area. Called by the framework when
// the screen opens, and by loop().
void KeyboardTester::_drawContent() {
  // Only draw when screen is active
  if (!isActive())
    return;

  Adafruit_GFX &gfx = M1Shield.getGFX();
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
  switch (_currentMode) {
    case MODE_GRAPHICAL:
      return _drawKeyboard(fullDraw);
    case MODE_MATRIX:
      return _drawMatrix(fullDraw);
  }
  return false;
}

// Whether the cell of the key at a matrix position has to be drawn: always on
// a full draw, otherwise when the key was just pressed or its highlight has
// just run out. Also says whether the key is highlighted now.
bool KeyboardTester::_keyDue(bool fullDraw, uint8_t row, uint8_t col, unsigned long now,
                             bool &highlighted) {
  highlighted = false;
  bool expired = false;
  if (_keyHighlightTime[row][col] != 0) {
    highlighted = now - _keyHighlightTime[row][col] < KEY_HIGHLIGHT_MS;
    if (!highlighted) {
      _keyHighlightTime[row][col] = 0;
      expired = true;
    }
  }
  return fullDraw || _keyJustPressed[row][col] || expired;
}

// The top left corner at which a box of the given size is centred in the
// content area, and never left of or above it. `bias` moves the box right
// and down by half of it.
void KeyboardTester::_centerBox(int boxWidth, int boxHeight, int bias, int &x, int &y) const {
  uint16_t contentLeft = _getContentLeft();
  uint16_t contentTop = _getContentTop();
  uint16_t contentWidth = _getContentWidth();
  uint16_t contentHeight = _getContentHeight();

  int tempX = contentLeft + (contentWidth - boxWidth + bias) / 2;
  int tempY = contentTop + (contentHeight - boxHeight + bias) / 2;

  // Safety check: ensure coordinates are not negative
  x = (tempX < (int)contentLeft) ? contentLeft : tempX;
  y = (tempY < (int)contentTop) ? contentTop : tempY;
}

// The keyboard as it is laid out on the machine (KeyboardLayout.h).
bool KeyboardTester::_drawKeyboard(bool fullDraw) {
  int startX, startY;
  _centerBox(KEY_DRAWING_WIDTH, KEY_DRAWING_HEIGHT, 0, startX, startY);

  const unsigned long now = millis();
  bool drawn = false;

  for (uint8_t r = 0; r < KeyboardLayout::DRAWN_ROW_COUNT; r++) {
    const KeyboardLayout::DrawnRow row = KeyboardLayout::drawnRow(r);
    for (uint8_t i = 0; i < row.count; i++) {
      const uint8_t key = KeyboardLayout::drawnKey((uint8_t)(row.first + i));
      const uint8_t matrixRow = KeyboardLayout::rowOf(key);
      const uint8_t matrixCol = KeyboardLayout::columnOf(key);

      bool highlighted;
      if (!_keyDue(fullDraw, matrixRow, matrixCol, now, highlighted)) {
        continue;
      }

      char label[KeyboardLayout::DRAWN_LABEL_SIZE];
      KeyboardLayout::copyDrawnLabel(key, label);
      const int width = key == KeyboardLayout::SPACE_KEY ? KEY_SPACE_BAR_WIDTH : KEY_WIDTH;
      _drawKeyCell(startX + row.x + i * (KEY_WIDTH + KEY_GAP), startY + row.y, width, KEY_HEIGHT,
                   label, _keyTested[matrixRow][matrixCol], highlighted, KEY_INK_BORDER);
      drawn = true;
    }
  }
  return drawn;
}

// The key matrix as a grid: eight rows of eight positions, numbered.
bool KeyboardTester::_drawMatrix(bool fullDraw) {
  int startX, startY;
  _centerBox(8 * KEY_CELL_WIDTH + KEY_GRID_HEADER, 8 * KEY_CELL_HEIGHT + KEY_GRID_HEADER,
             KEY_GRID_HEADER, startX, startY);

  Adafruit_GFX &gfx = M1Shield.getGFX();

  if (fullDraw) {
    // The numbers of the columns above the grid and of the rows left of it.
    gfx.setTextColor(Ink::device(Ink::CYAN));
    gfx.setTextSize(1);
    for (int i = 0; i < 8; i++) {
      gfx.setCursor(startX + i * KEY_CELL_WIDTH + KEY_CELL_WIDTH / 2 - 3, startY - 15);
      gfx.print(i);
      gfx.setCursor(startX - 15, startY + i * KEY_CELL_HEIGHT + 6);
      gfx.print(i);
    }
  }

  const unsigned long now = millis();
  bool drawn = false;

  for (uint8_t row = 0; row < 8; row++) {
    for (uint8_t col = 0; col < 8; col++) {
      bool highlighted;
      if (!_keyDue(fullDraw, row, col, now, highlighted)) {
        continue;
      }

      char label[KeyboardLayout::LABEL_SIZE];
      KeyboardLayout::copyLabel(row, col, label);
      _drawKeyCell(startX + col * KEY_CELL_WIDTH, startY + row * KEY_CELL_HEIGHT,
                   KEY_CELL_WIDTH - 1, KEY_CELL_HEIGHT - 1, label, _keyTested[row][col],
                   highlighted, Ink::WHITE);
      drawn = true;
    }
  }
  return drawn;
}

// One key: a filled, bordered rectangle with its label in the middle.
void KeyboardTester::_drawKeyCell(int x, int y, int width, int height, const char *label,
                                  bool tested, bool highlighted, uint16_t border) {
  Adafruit_GFX &gfx = M1Shield.getGFX();

  uint16_t bgColor = tested ? KEY_INK_TESTED : KEY_INK_UNTESTED;
  uint16_t textColor = Ink::WHITE;
  if (highlighted) {
    // Just pressed: white, with black text.
    bgColor = Ink::WHITE;
    textColor = Ink::BLACK;
  }

  gfx.fillRect(x, y, width, height, M1Shield.convertColor(bgColor));
  gfx.drawRect(x, y, width, height, M1Shield.convertColor(border));

  // The label, centred. A character of the size-1 font is 6 x 8 pixels.
  gfx.setTextColor(M1Shield.convertColor(textColor));
  gfx.setTextSize(1);
  gfx.setCursor(x + (width - (int)strlen(label) * 6) / 2, y + (height - 8) / 2);
  gfx.print(label);
}

Screen *KeyboardTester::actionTaken(ActionTaken action, int8_t offsetX, int8_t offsetY) {
  if (action & BUTTON_MENU) {  // MENU
    return makeScreen<MainMenu>();
  }

  if (action & BUTTON_RIGHT) {  // RESET - Reset all key testing status
    Globals.logger.infoF(F("Resetting key test status"));
    _resetKeyState();
    _needsFullRedraw = true;  // loop() draws
  }

  if (action & UP_ANY) {  // Cycle to previous mode
    _switchMode(MODE_COUNT - 1);
  }

  if (action & DOWN_ANY) {  // Cycle to next mode
    _switchMode(1);
  }

  return nullptr;
}

// The view `step` places further on, around the end. loop() draws it.
void KeyboardTester::_switchMode(uint8_t step) {
  _currentMode = (DisplayMode)((_currentMode + step) % MODE_COUNT);
  updateModeTitle();
  _needsFullRedraw = true;
  Globals.logger.infoF(F("Switched to mode: %d"), _currentMode);
}
