/*
 * ScreenMirror.cpp - a mirror of the TRS-80 Model I's screen
 * Authors: Marcel Erz (RetroStack)
 * Released under the MIT License.
 */

#include "./ScreenMirror.h"

#include <M1Shield.h>
#include <Model1.h>

#include "../../BusScope.h"
#include "../../Buttons.h"
#include "../../DisplayBasics.h"
#include "../../MirrorFont.h"
#include "../../MirrorView.h"
#include "../../ScreenFactory.h"
#include "../../Texts.h"
#include "../../Timing.h"
#include "../../globals.h"
#include "../../memory_map.h"
#include "./VideoMenu.h"

// ============================================================================
// Colors
// ============================================================================

constexpr uint16_t MIRROR_NO_DATA_BG = 0x001F;
constexpr uint16_t MIRROR_NO_DATA_FG = DisplayBasics::YELLOW;
constexpr uint16_t MIRROR_COLOR_BG = DisplayBasics::BLACK;
constexpr uint16_t MIRROR_COLOR_FG = DisplayBasics::WHITE;
static_assert(MirrorView::BAR_INK == MIRROR_COLOR_FG, "the bar has the colour of the characters");

constexpr uint16_t MIRROR_PADDING = 3;

// The bars that show where the view is: MirrorView::BAR_INK on a track of
// MirrorView::TRACK_INK, dark gray. A monochrome panel lights the gray too
// (library 2.2.1 lights a pixel from luminance 32): there the track is two
// end marks (MirrorView::trackDrawnWhole()).
//
// A scroll sets this bit of _shownFooter, which _footerNow() leaves free, and
// loop() draws the bars: a screen draws from loop() and nowhere else
// (docs/conventions.md, 1.1).
constexpr uint8_t MIRROR_BARS_STALE = 8;

// ============================================================================
// Character Display Constants
// ============================================================================

constexpr uint8_t MIRROR_CHAR_FULL_HEIGHT = MirrorView::CELL_HEIGHT_PX;  // a cell, with spacing
constexpr uint8_t MIRROR_CHAR_WIDTH = MirrorView::CELL_WIDTH_PX;
constexpr uint8_t MIRROR_CHAR_START_BIT = 2;  // bit shift applied when rendering character pixels
constexpr uint8_t MIRROR_CHAR_FONTS = 2;      // font sets (MirrorFont.h)

// ============================================================================
// TRS-80 Graphics Character Constants
// ============================================================================

constexpr uint8_t MIRROR_GRAPHICS_HEIGHT_REPEAT =
    4;                                            // each scanline is repeated to fill the height
constexpr uint8_t MIRROR_GRAPHICS_START_BIT = 2;  // bit shift applied when rendering graphics
static_assert(MIRROR_CHAR_FULL_HEIGHT == 3 * MIRROR_GRAPHICS_HEIGHT_REPEAT,
              "a cell is the three rows of blocks of a graphic, each repeated");
constexpr uint8_t MIRROR_COLS = MirrorView::COLUMNS;  // the Model I's screen, in characters
constexpr uint8_t MIRROR_ROWS = MirrorView::ROWS;

// Minimum time between two loads of the Model I's video memory. Each load is
// a bus takeover. After refusals the next comes later: MirrorView::retryAfterMs().
constexpr uint16_t MIRROR_RELOAD_INTERVAL_MS = MirrorView::RELOAD_MS;

// The character shapes and the block graphics are in MirrorFont.h.

// ============================================================================
// ScreenMirror Implementation
// ============================================================================

ScreenMirror::ScreenMirror() : ContentScreen() {
  // Initialize rendering state
  _currentUpdateIndex = 0;      // Start at first character position
  _xCoordinate = 0;             // Cursor at column 0
  _yCoordinate = 0;             // Cursor at row 0
  _fontIndex = 0;               // Use default font
  _horizontalScrollOffset = 0;  // Start with no horizontal scroll
  _verticalScrollOffset = 0;    // Start with no vertical scroll

  // Zeroed so that both buffers hold defined values; the first load's full
  // redraw (_drawContent() -> _redraw()) draws every cell whatever they hold.
  memset(_bufferedVidMem, 0, sizeof(_bufferedVidMem));
  memset(_writtenVidMem, 0, sizeof(_writtenVidMem));

  // Initialize display state
  _model1Loaded = false;  // Model1 content not yet loaded
  _refused = 0;
  _refusedCount = 0;
  // One interval in the past, so that the first load is not delayed.
  _model1VideoLoadTime = millis() - MIRROR_RELOAD_INTERVAL_MS;
  _redrawIndex = NO_REDRAW;
  _unflushed = false;

  // Set initial content area (uninitialized)
  _contentLeft = 0;
  _contentTop = 0;
  _contentWidth = 0;
  _contentHeight = 0;

  // Configure ContentScreen interface
  setTitleF(ScreenName::screenMirror());

  _held = false;
  _wide = false;
  _lastReadWide = false;
  _titleStale = false;
  _loadCount = 0;
  _setFooter();
}

bool ScreenMirror::_showsAll() const {
  return MirrorView::showsAll((uint16_t)(_getContentWidth() - 2 * MIRROR_PADDING),
                              (uint16_t)(_getContentHeight() - 2 * MIRROR_PADDING));
}

// The footer says what the buttons do in this layout, at this place.
//
// Where the display shows all of the Model I's screen there is nothing to
// move, and LEFT and UP switch the font. Where it shows a part, the four
// direction buttons - "DIR" - move the view. LEFT at the left edge and UP at
// the top edge have nowhere to go there and switch the font instead: the
// hint names the one that does so now, and goes when neither does.
//
// SELECT holds the picture, or follows the Model I again.
void ScreenMirror::_setFooter() {
  const __FlashStringHelper* hints[4];
  uint8_t count = 0;
  hints[count++] = Hint::back();
  if (_showsAll()) {
    hints[count++] = F("LT/UP:Font");
  } else {
    hints[count++] = F("DIR:Move");
    if (_horizontalScrollOffset == 0) {
      hints[count++] = F("LT:Font");
    } else if (_verticalScrollOffset == 0) {
      hints[count++] = F("UP:Font");
    }
  }
  hints[count++] = _held ? F("SEL:Live") : F("SEL:Hold");
  setButtonItemsF(hints, count);
  _shownFooter = _footerNow();
}

uint8_t ScreenMirror::_footerNow() const {
  return (uint8_t)((_held ? 1 : 0) | (_horizontalScrollOffset == 0 ? 2 : 0) |
                   (_verticalScrollOffset == 0 ? 4 : 0));
}

// Below the characters and right of them, in the padding: a track that
// stands for the 64 columns or the 16 rows, and on it a bar for the ones
// that are shown. Where all are shown there is no bar. On a monochrome
// panel the track is cleared and marked at its two ends only.
void ScreenMirror::_drawBars() {
  if (!isActive() || _contentWidth == 0) {
    return;
  }
  Adafruit_GFX& gfx = M1Shield.getGFX();
  const bool whole = MirrorView::trackDrawnWhole(M1Shield.isMonochrome());
  const uint16_t trackColor =
      M1Shield.convertColor(whole ? MirrorView::TRACK_INK : MIRROR_COLOR_BG);
  const uint16_t barColor = M1Shield.convertColor(MirrorView::BAR_INK);

  const uint8_t columns = MirrorView::visibleColumns(_contentWidth);
  if (columns < MIRROR_COLS) {
    const MirrorView::Bar bar =
        MirrorView::bar(_contentWidth, MIRROR_COLS, columns, _horizontalScrollOffset);
    const int16_t y = (int16_t)(_contentTop + _contentHeight + 1);
    gfx.fillRect(_contentLeft, y, _contentWidth, 2, trackColor);
    if (!whole) {
      gfx.fillRect(_contentLeft, y, 1, 2, barColor);
      gfx.fillRect(_contentLeft + _contentWidth - 1, y, 1, 2, barColor);
    }
    gfx.fillRect(_contentLeft + bar.start, y, bar.length, 2, barColor);
  }

  const uint8_t rows = MirrorView::visibleRows(_contentHeight);
  if (rows < MIRROR_ROWS) {
    const MirrorView::Bar bar =
        MirrorView::bar(_contentHeight, MIRROR_ROWS, rows, _verticalScrollOffset);
    const int16_t x = (int16_t)(_contentLeft + _contentWidth + 1);
    gfx.fillRect(x, _contentTop, 2, _contentHeight, trackColor);
    if (!whole) {
      gfx.fillRect(x, _contentTop, 2, 1, barColor);
      gfx.fillRect(x, _contentTop + _contentHeight - 1, 2, 1, barColor);
    }
    gfx.fillRect(x, _contentTop + bar.start, 2, bar.length, barColor);
  }
  _unflushed = true;
}

void ScreenMirror::_toggleHold() {
  _held = !_held;
  _titleStale = true;
  if (!_held) {
    // Live again: read at the top of the next sweep, not an interval later -
    // after refusals too, which is how to ask for the bus at once.
    _model1VideoLoadTime = millis() - MirrorView::retryAfterMs(_refused);
  }
  Globals.logger.infoF(_held ? F("Video: mirror held, the bus is left alone")
                             : F("Video: mirror live"));
}

// The twelve scanlines of a cell, each with its pixels from bit 7 down: a
// character's eight rows and four empty ones, or the three rows of a block
// graphic, each four scanlines high.
void ScreenMirror::_cellLines(uint8_t code, uint8_t* lines) {
  if (code < 128) {
    MirrorFont::rowsOf(_fontIndex, code, lines);
    for (uint8_t y = 0; y < MirrorFont::ROWS; y++) {
      lines[y] = (uint8_t)(lines[y] << MIRROR_CHAR_START_BIT);
    }
    for (uint8_t y = MirrorFont::ROWS; y < MIRROR_CHAR_FULL_HEIGHT; y++) {
      lines[y] = 0;
    }
    return;
  }
  for (uint8_t y = 0; y < MIRROR_CHAR_FULL_HEIGHT; y++) {
    lines[y] = (uint8_t)(MirrorFont::graphicsRow(code, (uint8_t)(y / MIRROR_GRAPHICS_HEIGHT_REPEAT))
                         << MIRROR_GRAPHICS_START_BIT);
  }
}

void ScreenMirror::_updateXY(int16_t terminalX, int16_t terminalY, uint8_t currentCharIndex,
                             uint8_t previousCharIndex) {
  // Get display reference and begin batch update
  Adafruit_GFX& gfx = M1Shield.getGFX();
  gfx.startWrite();

  // The cell's scanlines, now and before, decoded once. No value of the
  // previous character means "nothing was there": 0xFF is a graphics
  // character like any other (all cells set), and a cell that held it has to
  // be compared like any other. A redraw that must not compare goes through
  // _redrawIndex in _updatePixelLine().
  uint8_t current[MIRROR_CHAR_FULL_HEIGHT];
  uint8_t previous[MIRROR_CHAR_FULL_HEIGHT];
  _cellLines(currentCharIndex, current);
  _cellLines(previousCharIndex, previous);

  // Update each scanline with differential rendering
  for (uint8_t y = 0; y < MIRROR_CHAR_FULL_HEIGHT; y++) {
    _updatePixelLine(gfx, current[y], previous[y], terminalX, terminalY, y);
  }

  // Complete batch update
  gfx.endWrite();
}

void ScreenMirror::_updatePixelLine(Adafruit_GFX& gfx, uint8_t currentPixelLine,
                                    uint8_t previousPixelLine, int16_t terminalX, int16_t terminalY,
                                    uint16_t y) {
  // Calculate absolute screen coordinates
  int16_t xCoord = _contentLeft + terminalX;
  int16_t yCoord = _contentTop + terminalY + y;

  uint16_t fgColor = M1Shield.convertColor(MIRROR_COLOR_FG);
  uint16_t bgColor = M1Shield.convertColor(MIRROR_COLOR_BG);

  // Vertical bounds are the same for every pixel in this scanline, so test
  // once rather than six times. Note `<`, not `<=`: for a content area of
  // height H the valid rows are 0..H-1.
  const int16_t rowY = terminalY + (int16_t)y;
  if (rowY < 0 || rowY >= (int16_t)_contentHeight) {
    return;
  }

  // With 32 characters to the line a pixel of the shape is two pixels wide.
  const int16_t scale = _wide ? 2 : 1;

  // Process all 6 pixels in this scanline
  for (int16_t x = 0; x < MIRROR_CHAR_WIDTH; x++) {
    // Extract current and previous pixel states (MSB = leftmost)
    bool hasPixel = (currentPixelLine & 0x80);
    bool wasPixel = (previousPixelLine & 0x80);

    // Update pixel only if it changed or during forced redraw
    if (_redrawIndex != NO_REDRAW || (hasPixel != wasPixel)) {
      for (int16_t s = 0; s < scale; s++) {
        // Each column is checked on its own, with a signed comparison: a
        // character scrolled partly off the left edge draws the columns that
        // are visible. _updateNext() passes such a cell in on purpose.
        const int16_t colX = terminalX + x * scale + s;
        if (colX >= 0 && colX < (int16_t)_contentWidth) {
          gfx.writePixel(xCoord + x * scale + s, yCoord, hasPixel ? fgColor : bgColor);
        }
      }
    }

    // Shift in every iteration, for a clipped column as well: a column
    // that is not drawn still uses up its bit, or the columns after it would
    // show the wrong ones.
    currentPixelLine <<= 1;
    previousPixelLine <<= 1;
  }
}

uint8_t* ScreenMirror::_writtenOfNext() {
#if MIRROR_WRITTEN_WINDOW
  if (!MirrorView::isDrawn(_xCoordinate, _yCoordinate, _wide, _horizontalScrollOffset,
                           _verticalScrollOffset, _contentWidth, _contentHeight)) {
    return nullptr;
  }
  const uint16_t slot = MirrorView::windowSlot(_xCoordinate, _yCoordinate, _horizontalScrollOffset,
                                               _verticalScrollOffset, _contentWidth);
  // Below the window's size wherever the content area is no larger than the
  // panel less the padding, which is every area the library lays out: never
  // a write past the window.
  return slot < MIRROR_WRITTEN_CELLS ? &_writtenVidMem[slot] : nullptr;
#else
  return &_writtenVidMem[_currentUpdateIndex];
#endif
}

bool ScreenMirror::_updateNext() {
  if (!isActive())
    return false;

  bool drawn = false;

  // Check if character needs updating (changed or during redraw). A
  // character without a place in a window is one the view cannot draw.
  uint8_t* const written = _writtenOfNext();
  if (written != nullptr &&
      (_redrawIndex != NO_REDRAW || _bufferedVidMem[_currentUpdateIndex] != *written)) {
    // Convert character grid coordinates to pixel coordinates
    int16_t terminalX =
        (_xCoordinate - _horizontalScrollOffset) * MIRROR_CHAR_WIDTH;  // Apply horizontal scroll
    int16_t terminalY =
        (_yCoordinate - _verticalScrollOffset) * MIRROR_CHAR_FULL_HEIGHT;  // Apply vertical scroll

    // Only render if character is within the visible viewport, and one of
    // those the Model I shows: with 32 to the line, the even columns. Such a
    // cell is twice as wide and begins where its column begins, so the place
    // is the same in both modes.
    if (MirrorView::isDrawn(_xCoordinate, _yCoordinate, _wide, _horizontalScrollOffset,
                            _verticalScrollOffset, _contentWidth, _contentHeight)) {
      _updateXY(terminalX, terminalY, _bufferedVidMem[_currentUpdateIndex], *written);
      drawn = true;
    }

    // Update shadow buffer to reflect rendered state
    *written = _bufferedVidMem[_currentUpdateIndex];
  }

  // Advance to next character position
  _currentUpdateIndex++;

  // Handle end-of-row wraparound
  _xCoordinate++;
  if (_xCoordinate >= MIRROR_COLS) {
    _xCoordinate = 0;  // Reset to left column
    _yCoordinate++;    // Move to next row
  }

  // Handle end-of-screen wraparound
  if (_yCoordinate >= MIRROR_ROWS) {
    _yCoordinate = 0;         // Reset to top row
    _currentUpdateIndex = 0;  // Reset to first character
  }

  // Check if full redraw cycle is complete
  if (_currentUpdateIndex == _redrawIndex) {
    _redrawIndex = NO_REDRAW;
  }
  return drawn;
}

// Every pixel is written from here until the sweep is back at this position.
void ScreenMirror::_redraw() {
  _redrawIndex = _currentUpdateIndex;
}

void ScreenMirror::_scrollHorizontal(bool right) {
  const uint8_t visible = MirrorView::visibleColumns(_contentWidth);
  const uint8_t step = MirrorView::columnStep(visible);
  _horizontalScrollOffset = right ? MirrorView::stepForward(_horizontalScrollOffset, step,
                                                            MirrorView::maxColumnOffset(visible))
                                  : MirrorView::stepBack(_horizontalScrollOffset, step);
  _viewMoved();
}

void ScreenMirror::_scrollVertical(bool down) {
  const uint8_t visible = MirrorView::visibleRows(_contentHeight);
  const uint8_t step = MirrorView::rowStep(visible);
  _verticalScrollOffset =
      down ? MirrorView::stepForward(_verticalScrollOffset, step, MirrorView::maxRowOffset(visible))
           : MirrorView::stepBack(_verticalScrollOffset, step);
  _viewMoved();
}

// Out of line: inlined into each scroll, the two stores cost more flash than
// the call.
__attribute__((noinline)) void ScreenMirror::_viewMoved() {
  _redraw();
  _shownFooter = (uint8_t)(_shownFooter | MIRROR_BARS_STALE);
}

void ScreenMirror::_nextFont() {
  _fontIndex = (_fontIndex + 1) % MIRROR_CHAR_FONTS;
  _redraw();  // Schedule full redraw with new font
  // One font a press: a scroll held to the edge switches once and stops.
  oneActionPerPress();
}

// One takeover covers the whole read. The bytes are read one at a time on
// purpose: the library's block read runs the same per-byte loop, but into a
// buffer it allocates, which would be a 1 KB malloc, a copy and a free on
// every load.
void ScreenMirror::_loadFromModel1() {
  // Stamped on every attempt, so that a refused takeover is retried later
  // (MirrorView::retryAfterMs()) and not on every pass of the loop.
  _model1VideoLoadTime = millis();

  // While a refusal lasts, the bus is not asked for where that could only
  // be refused again: the target, an interface's outward connector, cannot
  // change while the mirror is open, and a TEST* that reads LOW is looked
  // at, not driven. A TEST* that does not go LOW is asked for again, ever
  // less often, and quietly: the first refusal of a run is the one logged.
  if (_refused != 0 &&
      (Globals.getTarget() == Target::Kind::PASS_THROUGH || Model1.hasActiveTestSignal())) {
    return;
  }

  BusScope bus;
  if (!bus.acquire(F("screen mirror"), _refused != 0)) {
    if (_refused == 0) {
      notifyIfShown(*this, busRefusedText());
      _titleStale = true;  // a picture that cannot be read again is stale
    }
    if (_refused != 0xFF) {
      _refused++;
    }
    if (_refusedCount != 0xFFFF) {
      _refusedCount++;
    }
    return;
  }
  const bool readsAgain = _refused != 0;
  _refused = 0;

  for (uint16_t i = 0; i < sizeof(_bufferedVidMem); i++) {
    _bufferedVidMem[i] = Model1.readMemory(MemoryMap::VIDEO_RAM_START + i);
  }
  // While the bus is taken anyway: 32 or 64 characters to the line.
  const bool wide = !Globals.cassette.is64CharacterMode();
  bus.release();
  _loadCount++;
  if (readsAgain) {
    _titleStale = true;
    logInfo(TX("Video: mirror reads again"));
  }

  // The first reading is taken as it is. After that the mirror follows a
  // change of mode when two reads in a row have said so: the library reads
  // the port with a settle time no board has confirmed (docs/constraints.md,
  // section 16), and one odd reading would draw the whole screen twice.
  if (wide != _wide && (!_model1Loaded || wide == _lastReadWide)) {
    _wide = wide;
    _redraw();
    logInfo(TX("Video: mirror draws %u characters to the line"), (unsigned int)(_wide ? 32 : 64));
  }
  _lastReadWide = wide;

  _model1Loaded = true;
}

void ScreenMirror::loop() {
  ContentScreen::loop();  // a notification times out there

  // Process incremental character rendering when terminal is active
  if (!isActive())
    return;

  // The bars follow a scroll, the footer the place of the view and the hold;
  // the title says when the picture is held. Neither is drawn by being set.
  if ((_shownFooter & MIRROR_BARS_STALE) != 0) {
    _shownFooter = (uint8_t)(_shownFooter & ~MIRROR_BARS_STALE);
    _drawBars();
  }
  if (_footerNow() != _shownFooter) {
    _setFooter();
    _drawFooter();
    _unflushed = true;
  }
  if (_titleStale) {
    // Comparisons, not a switch, which could become a table in RAM.
    const MirrorView::Title title = MirrorView::titleOf(_held, _refused != 0, _model1Loaded);
    setTitleF(title == MirrorView::Title::HELD    ? F("Mirror: Hold")
              : title == MirrorView::Title::STALE ? F("Mirror: Stale")
                                                  : ScreenName::screenMirror());
    _drawHeader();
    _titleStale = false;
    _unflushed = true;
  }

  // Load at once when the screen opens, then at the top of a display sweep.
  // Either way the last attempt has to be MIRROR_RELOAD_INTERVAL_MS old, or
  // older after refusals: every load is a bus takeover, and the interval is
  // what limits their rate. While the picture is held, nothing is loaded.
  if (!_held && (!_model1Loaded || _currentUpdateIndex == 0) &&
      Timing::elapsed(millis(), _model1VideoLoadTime, MirrorView::retryAfterMs(_refused))) {
    const bool wasLoaded = _model1Loaded;
    _loadFromModel1();

    // The first load is also when the content area is measured. The full
    // draw that follows clears it; the characters come with the next passes.
    // So does the first read after a refused first one: the area shows the
    // refusal on blue.
    const bool measured = _contentHeight != 0 && _contentWidth != 0;
    if (!measured) {
      _contentLeft = _getContentLeft() + MIRROR_PADDING;
      _contentTop = _getContentTop() + MIRROR_PADDING;
      _contentWidth = _getContentWidth() - MIRROR_PADDING - MIRROR_PADDING;
      _contentHeight = _getContentHeight() - MIRROR_PADDING - MIRROR_PADDING;
    }
    if (MirrorView::drawsAll(measured, wasLoaded, _model1Loaded)) {
      refresh();
      return;
    }
  }

  // One character per pass.
  if (_updateNext()) {
    _unflushed = true;
  }

  // A buffered display (the OLED panels) shows nothing until it is sent its
  // whole frame, which takes far longer than drawing a character. Once per
  // sweep, and only when the sweep drew something: sent after every
  // character, a sweep took 1,024 frames.
  if (_currentUpdateIndex == 0 && _unflushed) {
    M1Shield.display();
    _unflushed = false;
  }
}

void ScreenMirror::_drawContent() {
  if (!isActive())
    return;

  uint16_t top = _getContentTop();
  uint16_t left = _getContentLeft();
  uint16_t width = _getContentWidth();
  uint16_t height = _getContentHeight();

  Adafruit_GFX& gfx = M1Shield.getGFX();

  gfx.fillRect(left, top, width, height,
               M1Shield.convertColor(_model1Loaded ? MIRROR_COLOR_BG : MIRROR_NO_DATA_BG));

  if (_model1Loaded) {
    _redraw();  // loop() draws the characters
    _drawBars();
    return;
  }

  // Nothing has been read yet: say whether that is still to come or was
  // refused. Small text where the large would not fit.
  const __FlashStringHelper* text = _refused != 0 ? busRefusedText() : F("Reading VRAM...");
  const uint16_t length = strlen_P((PGM_P)text);
  const uint8_t size = (length * 12 <= width) ? 2 : 1;
  gfx.setTextColor(M1Shield.convertColor(MIRROR_NO_DATA_FG));
  gfx.setTextSize(size);
  gfx.setCursor(MirrorView::centred(left, width, length * 6 * size),
                MirrorView::centred(top, height, 8 * size));
  gfx.print(text);
  gfx.setTextSize(1);
}

Screen* ScreenMirror::actionTaken(ActionTaken action, int8_t offsetX, int8_t offsetY) {
  // Only process input when terminal is active
  if (!isActive()) {
    return nullptr;
  }

  if (action & BUTTON_MENU) {  // Go back to the menu
    // How often this visit took the bus: what a crash of the mirrored
    // machine is to be read with (docs/constraints.md, section 1). And how
    // often it was refused, of which only the first of a run is logged.
    logInfo(TX("Video: mirror left, bus taken %lu times, refused %u"), (unsigned long)_loadCount,
            (unsigned int)_refusedCount);
    return makeScreen<VideoMenu>();
  }
  if (isJoystickRepeat(action, _joystickRepeat)) {
    return nullptr;  // a joystick held to one side scrolls a step at a time
  }

  // Hold or live. Not before the first read: there is nothing to hold yet.
  if (action & BUTTON_SELECT) {
    if (_contentWidth != 0) {
      _toggleHold();
    }
    return nullptr;
  }

  // Font switching (Left + Right combination)
  if (((action & BUTTON_LEFT) && (action & BUTTON_RIGHT)) || action & BUTTON_JOYSTICK) {
    _nextFont();
    return nullptr;
  }

  if (action & RIGHT_ANY) {
    _scrollHorizontal(true);
    return nullptr;
  }

  // At the left and at the top edge there is nowhere to scroll to: there
  // these two buttons switch the font.
  if (action & LEFT_ANY) {
    if (_horizontalScrollOffset == 0) {
      _nextFont();
    } else {
      _scrollHorizontal(false);
    }
    return nullptr;
  }

  if (action & UP_ANY) {
    if (_verticalScrollOffset == 0) {
      _nextFont();
    } else {
      _scrollVertical(false);
    }
    return nullptr;
  }

  if (action & DOWN_ANY) {
    _scrollVertical(true);
    return nullptr;
  }

  // No screen navigation occurred
  return nullptr;
}
