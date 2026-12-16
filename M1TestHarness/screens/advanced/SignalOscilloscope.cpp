#include "./SignalOscilloscope.h"

#include <Adafruit_GFX.h>
#include <Arduino.h>
#include <M1Shield.h>
#include <Model1.h>
#include <Model1LowLevel.h>

#include "../../BusSnapshot.h"
#include "../../Buttons.h"
#include "../../ConsoleStyle.h"
#include "../../ControlLines.h"
#include "../../CountOf.h"
#include "../../DisplayBasics.h"
#include "../../LineList.h"
#include "../../ScopeBar.h"
#include "../../ScopeLayout.h"
#include "../../ScreenFactory.h"
#include "../../Texts.h"
#include "../../globals.h"
#include "./AdvancedMenu.h"
#include "./AdvancedSignalController.h"

namespace {

// The padding entry "---" is drawn barely visible. It is deliberately not made
// legible on monochrome panels, where it disappears.
constexpr uint16_t SCOPE_PADDING_INK = 0x2104;  // very dark gray

// The traces, top to bottom, are the bits of Model1.getStateData() from bit
// 63 down: A15-A0, D7-D0, seven bus-control lines, one bit that is not used,
// and five system lines.
constexpr uint8_t SCOPE_DATA_FIRST = 16;
constexpr uint8_t SCOPE_CONTROL_FIRST = 24;
constexpr uint8_t SCOPE_PADDING = 31;  // the unused bit: a trace without a line
constexpr uint8_t SCOPE_SYSTEM_FIRST = 32;

// The control line behind each trace from SCOPE_CONTROL_FIRST on, in the
// order getStateData() packs them.
const ControlLine SCOPE_CONTROL_LINES[] PROGMEM = {
    ControlLine::RD,      ControlLine::WR,      ControlLine::IN,  ControlLine::OUT,
    ControlLine::RAS,     ControlLine::CAS,     ControlLine::MUX, ControlLine::COUNT,  // unused bit
    ControlLine::SYS_RES, ControlLine::INT_ACK, ControlLine::INT, ControlLine::TEST,
    ControlLine::WAIT};

// Room for the text of a cell, as long as the widest cell holds, and its end.
constexpr uint8_t SCOPE_CELL_TEXT_SIZE = 20;

// Room for the longest label, "RAS*", and its end.
constexpr uint8_t SCOPE_LABEL_SIZE = 5;

// The label of a trace: three characters at most, as the overview needs them
// for its columns 23 pixels apart. With `marker`, a control line that is
// active when it is LOW gets its asterisk, "RD*": four characters at most.
// `out` holds SCOPE_LABEL_SIZE characters.
void scopeSignalLabel(uint8_t index, bool marker, char* out) {
  if (index < SCOPE_DATA_FIRST) {
    LineList::numberedName('A', (uint8_t)(15 - index), out);
  } else if (index < SCOPE_CONTROL_FIRST) {
    LineList::numberedName('D', (uint8_t)(23 - index), out);
  } else if (index == SCOPE_PADDING) {
    strcpy_P(out, PSTR("---"));
  } else {
    const ControlLine line =
        (ControlLine)pgm_read_byte(&SCOPE_CONTROL_LINES[index - SCOPE_CONTROL_FIRST]);
    strcpy_P(out, (PGM_P)ControlLines::shortName(line));
    if (marker && line != ControlLine::MUX) {  // MUX is the one line that is active HIGH
      strcat_P(out, PSTR("*"));
    }
  }
}

// The full name of the control line behind a trace, for the log: "INT_ACK*".
uint8_t scopeControlLineName(uint8_t trace, char* out) {
  return LineList::controlLineName(pgm_read_byte(&SCOPE_CONTROL_LINES[trace - SCOPE_CONTROL_FIRST]),
                                   out);
}

}  // namespace

SignalOscilloscope::SignalOscilloscope() : ContentScreen() {
  static_assert(SCOPE_CONTROL_FIRST + countOf(SCOPE_CONTROL_LINES) == SIGNAL_COUNT,
                "a control line, or the unused bit, for every trace after the buses");
  static_assert(SIGNAL_COUNT == BusSnapshot::TRACE_COUNT &&
                    SCOPE_CONTROL_FIRST == BusSnapshot::FIRST_CONTROL_TRACE &&
                    SCOPE_PADDING == BusSnapshot::UNUSED_TRACE,
                "the traces are the bits BusSnapshot.h describes");

  // Initialize state
  _plotPosition = 0;
  _lastUpdate = 0;
  _needsFullRedraw = true;
  _isRunning = true;
  _titleStale = false;
  _currentPage = 0;
  _barSelected = CELL_RUN;
  _barFirst = 0;
  _barStale = false;
  _barShown = false;
  _barShownAt = 0;
  _popUpOpen = false;
  _popUpSelected = 0;
  _popUpFirst = 0;
  _popUpStale = false;
  // The bar is the footer: no button labels of the library's.
  clearButtonItems();
  _setTitle();
}

// What the traces share: the height of the content area less its margin.
// Which traces a page shows, and how high they are, follows from it
// (ScopeLayout.h).
uint16_t SignalOscilloscope::_plotHeight() const {
  return (uint16_t)(_getContentHeight() - 2);
}

bool SignalOscilloscope::_onOverview() const {
  return ScopeLayout::isOverview((uint8_t)_currentPage, _plotHeight());
}

int SignalOscilloscope::_pageCount() const {
  return ScopeLayout::pageCount(_plotHeight());
}

uint8_t SignalOscilloscope::_labelSize() const {
  return _onOverview() ? 1 : ScopeLayout::detailLabelSize(_plotHeight(), _getContentWidth());
}

ScopeLayout::Rows SignalOscilloscope::_rows() const {
  return ScopeLayout::rows(_plotHeight(), (uint8_t)_signalsOnPage(), _onOverview());
}

SignalOscilloscope::PlotArea SignalOscilloscope::_plotArea() const {
  const int labelWidth = ScopeLayout::labelWidth(_onOverview(), _labelSize());
  PlotArea plot;
  plot.x = _getContentLeft() + labelWidth;
  plot.y = _getContentTop() + 2;
  plot.width = _getContentWidth() - labelWidth - 2;  // leave a margin
  plot.height = _plotHeight();
  return plot;
}

// ---------------------------------------------------------------------------
// The bar (ScopeBar.h)
// ---------------------------------------------------------------------------

bool SignalOscilloscope::_hasFooter() const {
  return _getFooterHeight() > 0;
}

// The generator's cells, except on an interface's outward connector, where
// the bus must not be taken (BusScope.h): WAIT* and INT* need no TEST*, and
// would otherwise be driven from here where the Signal Gen menu is refused.
bool SignalOscilloscope::_generatorOffered() {
  return Globals.getTarget() != Target::Kind::PASS_THROUGH;
}

uint8_t SignalOscilloscope::_barCount() const {
  return _generatorOffered() ? (uint8_t)CELL_COUNT : (uint8_t)FIRST_SETTING_CELL;
}

// For a cell from FIRST_SETTING_CELL on.
SignalRules::GeneratorSetting SignalOscilloscope::_settingOf(uint8_t cell) {
  return (SignalRules::GeneratorSetting)(cell - FIRST_SETTING_CELL);
}

// The cells that can be highlighted, a bit each: the plot's own always, a
// setting's where it can be changed now.
uint32_t SignalOscilloscope::_barEnabled() const {
  uint32_t enabled = ((uint32_t)1 << FIRST_SETTING_CELL) - 1;
  for (uint8_t cell = FIRST_SETTING_CELL; cell < _barCount(); cell++) {
    if (AdvancedSignals.available(_settingOf(cell))) {
      enabled |= (uint32_t)1 << cell;
    }
  }
  return enabled;
}

// Always where the panel has a footer; on demand where it has none.
bool SignalOscilloscope::_barVisible() const {
  return _hasFooter() || _barShown;
}

// The footer, or the band the library's notifications use at the bottom of
// the content area on a panel without one.
uint16_t SignalOscilloscope::_barTop() const {
  return _hasFooter() ? _getFooterTop() : _getOverlayTop();
}

uint16_t SignalOscilloscope::_barHeight() const {
  return _hasFooter() ? _getFooterHeight() : _getOverlayHeight();
}

// The plot draws down to here: to the end of its area, or to the bar's band
// where that lies over it.
uint16_t SignalOscilloscope::_plotBottom() const {
  const PlotArea plot = _plotArea();
  const uint16_t end = (uint16_t)(plot.y + plot.height);
  if (!_hasFooter() && _barShown && _barTop() < end) {
    return _barTop();
  }
  return end;
}

// The text of a cell: what SELECT does there - "Hold" stops a running plot,
// "Run" starts a held one - or a setting's name and value, "Addr Multi1".
// The two steps and Walk all go by short names, so that "AStep 100ms" and
// "Walk Off" fit a cell (conventions 2.4; scripts/check_menus.py).
void SignalOscilloscope::_cellText(uint8_t cell, char* out, uint8_t size) const {
  if (cell >= FIRST_SETTING_CELL) {
    const SignalRules::GeneratorSetting setting = _settingOf(cell);
    const __FlashStringHelper* name = AdvancedSignalController::settingName(setting);
    if (setting == SignalRules::GeneratorSetting::ADDRESS_STEP) {
      name = F("AStep");
    } else if (setting == SignalRules::GeneratorSetting::DATA_STEP) {
      name = F("DStep");
    } else if (setting == SignalRules::GeneratorSetting::WALK_ALL) {
      name = F("Walk");
    }
    const bool asks = !_popUpOpen && _pending.waitsOn(cell);
    snprintf_P(out, size, PSTR("%S %S"), name,
               asks ? Text::again() : AdvancedSignals.valueName(setting));
    return;
  }
  const __FlashStringHelper* text = F("Log");
  if (cell == CELL_RUN) {
    text = _isRunning ? F("Hold") : F("Run");
  } else if (cell == CELL_CLEAR) {
    text = F("Clear");
  }
  strncpy_P(out, (PGM_P)text, size - 1);
  out[size - 1] = '\0';
}

void SignalOscilloscope::_drawFooter() {
  _drawBar();
}

// The bar drawn whole: the cells that fit, the highlighted one inverted, a
// mark at an end beyond which there are more.
void SignalOscilloscope::_drawBar() {
  if (!isActive() || !_barVisible()) {
    return;
  }
  Adafruit_GFX& gfx = M1Shield.getGFX();
  const uint16_t top = _barTop();
  const uint16_t height = _barHeight();
  const uint16_t left = _getContentLeft();
  const uint16_t width = _getContentWidth();
  const uint8_t count = _barCount();
  const uint8_t shown = ScopeBar::cellsShown(width, count);
  const uint32_t enabled = _barEnabled();
  const uint16_t dim = Ink::device(DisplayBasics::GREY);  // a greyed cell, as a greyed menu row
  _barFirst = ScopeBar::firstShown(_barFirst, _barSelected, shown, count);
  const uint16_t cell = ScopeBar::cellWidth(width, shown);
  const uint8_t chars = ScopeBar::cellChars(cell);
  const uint16_t background = M1Shield.convertColor(Ink::BACKGROUND);
  const uint16_t ink = Ink::device(Ink::TEXT);
  const int16_t textY = (int16_t)(top + (height - ScopeBar::GLYPH_HEIGHT) / 2);

  gfx.startWrite();
  gfx.fillRect(0, top, M1Shield.getScreenWidth(), height, background);
  gfx.setTextSize(1);
  gfx.setTextColor(ink);
  if (ScopeBar::moreBefore(_barFirst)) {
    gfx.setCursor(left, textY);
    gfx.print('<');
  }
  if (ScopeBar::moreAfter(_barFirst, shown, count)) {
    gfx.setCursor(left + width - ScopeBar::MARK_WIDTH, textY);
    gfx.print('>');
  }
  char text[SCOPE_CELL_TEXT_SIZE];
  for (uint8_t i = 0; i < shown; i++) {
    const uint8_t index = (uint8_t)(_barFirst + i);
    const uint16_t x = ScopeBar::cellX(left, width, shown, _barFirst, index);
    _cellText(index, text, sizeof(text));
    if (strlen(text) > chars) {
      text[chars] = '\0';
    }
    if (index == _barSelected) {
      gfx.fillRect(x, top + 1, cell - 2, height - 2, ink);
      gfx.setTextColor(background);
    } else {
      gfx.setTextColor(ScopeBar::isEnabled(enabled, index) ? ink : dim);
    }
    gfx.setCursor(x + 2, textY);
    gfx.print(text);
  }
  gfx.endWrite();
  _barStale = false;
}

// LEFT or RIGHT: the next cell that way, if there is one. A notification
// over the bar goes, so that the highlight can be seen.
void SignalOscilloscope::_moveHighlight(bool forward) {
  const uint8_t next = ScopeBar::step(_barEnabled(), _barCount(), _barSelected, forward);
  if (isNotificationActive()) {
    dismissNotification();
  }
  if (next == _barSelected) {
    return;
  }
  _barSelected = next;
  _barStale = true;
}

// SELECT on a cell: the plot's own act; TEST* and Walk all take their other
// option; every other setting opens its pop-up.
void SignalOscilloscope::_activateCell(uint8_t cell) {
  if (cell == CELL_RUN) {
    _toggleRunning();
  } else if (cell == CELL_CLEAR) {
    _clearPlot();
  } else if (cell == CELL_LOG) {
    _logSnapshot();
  } else {
    const SignalRules::GeneratorSetting setting = _settingOf(cell);
    if (SignalRules::optionCount(setting) == 2) {
      _choose(cell, SignalRules::nextOption(setting, AdvancedSignals.option(setting)));
    } else {
      _openPopUp();
    }
  }
}

// A choice of the generator's, from a cell or a pop-up. One that would drive
// against the Model I - a Rev A's own RAS*, CAS* and MUX included - or
// assert a write strobe takes a second press of the same option within
// ConfirmWindow::WINDOW_MS, as in the Signal Gen menu; the option then reads
// "Again?". Returns true when the choice was made.
bool SignalOscilloscope::_choose(uint8_t cell, uint8_t option) {
  const SignalRules::GeneratorSetting setting = _settingOf(cell);
  const Confirm press = AdvancedSignals.confirmChoice(_pending, cell, setting, option, *this);
  if (press == Confirm::IGNORED) {
    return false;  // the stick that asked, still held: it does not answer
  }
  oneActionPerPress();  // a choice, or its question, once per press
  if (press == Confirm::ASKED) {
    _barStale = true;  // the option reads "Again?"
    _popUpStale = _popUpOpen;
    return false;
  }
  const __FlashStringHelper* notice = AdvancedSignals.choose(setting, option);
  // TEST* let go greys most cells out: the highlight goes to one that is not.
  _barSelected = ScopeBar::settle(_barEnabled(), _barCount(), _barSelected);
  _barStale = true;
  if (notice != nullptr) {
    notifyOnEveryPanel(*this, notice);
  }
  return true;
}

// The pop-up of the highlighted cell, on the option its setting is at. The
// plot stands still while it is open.
void SignalOscilloscope::_openPopUp() {
  _popUpOpen = true;
  _popUpSelected = AdvancedSignals.option(_settingOf(_barSelected));
  _popUpFirst = 0;
  _popUpStale = true;
  if (isNotificationActive()) {
    dismissNotification();
  }
}

// The pop-up closed: the plot is drawn again whole, over where it was.
void SignalOscilloscope::_closePopUp() {
  _popUpOpen = false;
  _pending.close();
  _barStale = true;
  _needsFullRedraw = true;
}

// UP (backward) or DOWN (forward) in the pop-up, stopping at its ends.
void SignalOscilloscope::_movePopUp(bool forward) {
  const uint8_t count = SignalRules::optionCount(_settingOf(_barSelected));
  if (forward ? _popUpSelected + 1 < count : _popUpSelected > 0) {
    _popUpSelected = forward ? (uint8_t)(_popUpSelected + 1) : (uint8_t)(_popUpSelected - 1);
    _popUpStale = true;
  }
}

// The pop-up drawn whole: a framed list above the bar, under the highlighted
// cell (ScopeBar::popUp), the option the setting is at marked ">", the
// highlighted one inverted, "^" and "v" at the frame where the list goes on.
void SignalOscilloscope::_drawPopUp() {
  _popUpStale = false;
  if (!isActive() || !_popUpOpen) {
    return;
  }
  const SignalRules::GeneratorSetting setting = _settingOf(_barSelected);
  const uint8_t count = SignalRules::optionCount(setting);
  const uint8_t current = AdvancedSignals.option(setting);
  const uint16_t left = _getContentLeft();
  const uint16_t width = _getContentWidth();
  const uint8_t shown = ScopeBar::cellsShown(width, _barCount());
  const uint16_t anchor = ScopeBar::cellX(left, width, shown, _barFirst, _barSelected);
  // Six characters: the longest option, "0x5555" or "Sweep1", and "Again?".
  const ScopeBar::Box box =
      ScopeBar::popUp(left, _getContentTop(), width, _barTop(), anchor, count, 6);
  _popUpFirst = ScopeBar::firstShown(_popUpFirst, _popUpSelected, box.rows, count);

  Adafruit_GFX& gfx = M1Shield.getGFX();
  const uint16_t background = M1Shield.convertColor(Ink::BACKGROUND);
  const uint16_t ink = Ink::device(Ink::TEXT);
  gfx.startWrite();
  gfx.fillRect(box.x, box.y, box.width, box.height, background);
  gfx.drawRect(box.x, box.y, box.width, box.height, ink);
  gfx.setTextSize(1);
  for (uint8_t row = 0; row < box.rows; row++) {
    const uint8_t option = (uint8_t)(_popUpFirst + row);
    const uint16_t y = ScopeBar::rowY(box, row);
    if (option == _popUpSelected) {
      gfx.fillRect(box.x + ScopeBar::FRAME, y, box.width - 2 * ScopeBar::FRAME,
                   ScopeBar::ROW_HEIGHT, ink);
      gfx.setTextColor(background);
    } else {
      gfx.setTextColor(ink);
    }
    gfx.setCursor(box.x + ScopeBar::FRAME + ScopeBar::PADDING, y + 1);
    gfx.print(option == current ? '>' : ' ');
    gfx.print(' ');
    gfx.print(_pending.waitsOn(_barSelected, option)
                  ? Text::again()
                  : AdvancedSignalController::optionName(setting, option));
  }
  gfx.setTextColor(ink);
  const uint16_t markX = (uint16_t)(box.x + box.width - ScopeBar::FRAME - ScopeBar::GLYPH_WIDTH);
  if (_popUpFirst > 0) {
    gfx.setCursor(markX, ScopeBar::rowY(box, 0) + 1);
    gfx.print('^');
  }
  if (_popUpFirst + box.rows < count) {
    gfx.setCursor(markX, ScopeBar::rowY(box, (uint8_t)(box.rows - 1)) + 1);
    gfx.print('v');
  }
  gfx.endWrite();
}

// Hold a running plot, run a held one.
void SignalOscilloscope::_toggleRunning() {
  _isRunning = !_isRunning;
  _barStale = true;    // the cell says the opposite now
  _titleStale = true;  // and the title says which it is
  Globals.logger.infoF(_isRunning ? F("Scope: running") : F("Scope: held"));
}

// Reset: loop() clears the plot.
void SignalOscilloscope::_clearPlot() {
  _plotPosition = 0;
  _needsFullRedraw = true;
  logInfo(TX("Scope: plot cleared"));
}

// The bar on a panel without a footer goes: the plot is drawn again whole,
// over the band it took.
void SignalOscilloscope::_hideBar() {
  _barShown = false;
  _needsFullRedraw = true;
}

// After a notification on a panel without a footer: the bar where it was, or
// the plot drawn again.
void SignalOscilloscope::_restoreOverlayContent(uint16_t top, uint16_t height) {
  if (_barVisible()) {
    _drawBar();
    return;
  }
  ContentScreen::_restoreOverlayContent(top, height);
}

// The title says which page is shown and whether the plot runs: "Scope 2/6",
// "Hold 2/6". A plot that is held looks like a bus on which nothing
// happens, and on a panel without a footer nothing else tells them apart.
//
// Setting a title copies it to the heap: only when the page or the state has
// changed, never per frame.
void SignalOscilloscope::_setTitle() {
  char title[14];  // "Scope 10/10" and its end
  snprintf_P(title, sizeof(title), _isRunning ? PSTR("Scope %u/%u") : PSTR("Hold %u/%u"),
             (unsigned int)(_currentPage + 1), (unsigned int)_pageCount());
  setTitle(title);
}

void SignalOscilloscope::loop() {
  ContentScreen::loop();  // a notification times out there

  // Let the global signal controller handle signal updates
  AdvancedSignals.loop();

  bool drawn = false;

  // An unanswered "Again?" lapses, and its cell or option shows its name.
  if (_pending.lapsed(millis())) {
    _barStale = true;
    _popUpStale = _popUpOpen;
  }

  // The bar on a panel without a footer goes a while after the last key -
  // not while a pop-up is open.
  if (!_hasFooter() && _barShown && !_popUpOpen &&
      Timing::elapsed(millis(), _barShownAt, BAR_SHOWN_MS)) {
    _hideBar();
  }

  // A page change or a reset asked for a clean plot; over the bar's band on a
  // panel without a footer, which is then drawn again on top.
  if (_needsFullRedraw) {
    _drawContent();
    _barStale = _barStale || _barShown;
    _popUpStale = _popUpOpen;
    drawn = true;
  }

  // Not over a notification, which has the bar's band: the bar stays stale
  // until it goes (ScopeBar::drawnNow()).
  if (ScopeBar::drawnNow(_barStale, isNotificationActive())) {
    _drawBar();
    drawn = true;
  }

  if (_popUpStale) {
    _drawPopUp();
    drawn = true;
  }

  // Setting a title does not draw it.
  if (_titleStale) {
    _setTitle();
    _drawHeader();
    _titleStale = false;
    drawn = true;
  }

  // Update signal states at regular intervals
  const unsigned long currentTime = millis();
  if (_isRunning && !_popUpOpen && currentTime - _lastUpdate > UPDATE_INTERVAL) {
    _lastUpdate = currentTime;

    const int plotWidth = _plotArea().width;

    // Read state data once per update cycle for efficiency
    uint64_t stateData = Model1.getStateData();

    // Ahead of the trace: a red cursor column, and a cleared one before the
    // old trace begins.
    _clearPlotColumn((_plotPosition + 2) % plotWidth, false);
    _clearPlotColumn((_plotPosition + 3) % plotWidth, true);

    // Move to the next position, which was the cursor column until now.
    _plotPosition = (_plotPosition + 1) % plotWidth;
    _clearPlotColumn(_plotPosition, true);

    // Draw all signals at current position with continuous lines
    _drawSignalColumn(_plotPosition, stateData);
    drawn = true;
  }

  // A buffered display shows nothing until it is told to.
  if (drawn) {
    M1Shield.display();
  }
}

Screen* SignalOscilloscope::actionTaken(ActionTaken action, int8_t offsetX, int8_t offsetY) {
  if (!_hasFooter()) {
    _barShownAt = millis();  // every press keeps the bar a while longer
  }

  // In a pop-up: UP and DOWN walk it, SELECT chooses, MENU leaves it, LEFT
  // and RIGHT leave it and move on along the bar.
  if (_popUpOpen) {
    if (action & BUTTON_MENU) {
      _closePopUp();
      return nullptr;
    }
    if (isJoystickRepeat(action, _joystickRepeat)) {
      return nullptr;
    }
    if (action & (UP_ANY | DOWN_ANY)) {
      _movePopUp((action & DOWN_ANY) != 0);
      return nullptr;
    }
    if (action & BUTTON_SELECT) {
      if (_choose(_barSelected, _popUpSelected)) {
        _closePopUp();
      }
      return nullptr;
    }
    if (action & (LEFT_ANY | RIGHT_ANY)) {
      _closePopUp();
      _moveHighlight((action & RIGHT_ANY) != 0);
    }
    return nullptr;
  }

  if (action & BUTTON_MENU) {
    return makeScreen<AdvancedMenu>();
  }
  if (isJoystickRepeat(action, _joystickRepeat)) {
    return nullptr;  // a joystick held to one side moves a page or a cell at a time
  }

  if (action & UP_ANY) {
    _changePage(-1);
    return nullptr;
  }
  if (action & DOWN_ANY) {
    _changePage(1);
    return nullptr;
  }

  const bool left = (action & LEFT_ANY) != 0;
  const bool right = (action & RIGHT_ANY) != 0;
  if (!left && !right && (action & BUTTON_SELECT) == 0) {
    return nullptr;
  }

  // Without a footer the first press only shows the bar.
  if (!_hasFooter() && !_barShown) {
    _barShown = true;
    _barStale = true;
    return nullptr;
  }

  if (left || right) {
    _moveHighlight(right);
    return nullptr;
  }
  _activateCell(_barSelected);
  return nullptr;
}

// One page up (-1) or down (1), if there is one. loop() draws it.
void SignalOscilloscope::_changePage(int step) {
  const int page = _currentPage + step;
  if (page < 0 || page >= _pageCount()) {
    return;
  }
  _currentPage = page;
  _needsFullRedraw = true;
  _titleStale = true;

  // Which traces are shown, by the names beside them. Turning a page is not
  // an event of the run: a debug line.
  char first[SCOPE_LABEL_SIZE];
  char last[SCOPE_LABEL_SIZE];
  scopeSignalLabel((uint8_t)_firstSignalOnPage(), false, first);
  scopeSignalLabel((uint8_t)(_firstSignalOnPage() + _signalsOnPage() - 1), false, last);
  LOG_DEBUG(F("Scope: page %u of %u, %s to %s"), (unsigned int)(_currentPage + 1),
            (unsigned int)_pageCount(), first, last);
}

// The empty plot and its labels. The traces are added by loop(), a column at
// a time.
void SignalOscilloscope::_drawContent() {
  if (!isActive())
    return;

  Adafruit_GFX& gfx = M1Shield.getGFX();
  gfx.startWrite();

  gfx.fillRect(_getContentLeft(), _getContentTop(), _getContentWidth(), _getContentHeight(),
               M1Shield.convertColor(Ink::BACKGROUND));
  _drawSignalLabels();

  gfx.endWrite();
  _needsFullRedraw = false;
}

void SignalOscilloscope::_clearPlotColumn(int x, bool clearGap) {
  Adafruit_GFX& gfx = M1Shield.getGFX();
  const PlotArea plot = _plotArea();
  const int height = (int)_plotBottom() - plot.y;  // not into the bar's band

  // Clear only this single vertical column (creates the gap)
  if (clearGap) {
    gfx.drawFastVLine(plot.x + x, plot.y, height, M1Shield.convertColor(Ink::BACKGROUND));
  } else {
    gfx.drawFastVLine(plot.x + x, plot.y, height, Ink::device(Ink::RED));
  }
}

void SignalOscilloscope::_drawSignalColumn(int x, uint64_t stateData) {
  Adafruit_GFX& gfx = M1Shield.getGFX();
  const PlotArea plot = _plotArea();
  const int plotX = plot.x + x;

  // Draw signal values for this column
  int signalsOnPage = _signalsOnPage();
  int firstSignal = _firstSignalOnPage();

  const bool overview = _onOverview();
  const ScopeLayout::Rows rows = _rows();
  const ScopeLayout::LevelRows levels = ScopeLayout::levelRows(rows.height, overview);
  const int bottom = (int)_plotBottom();  // not into the bar's band

  for (int i = 0; i < signalsOnPage; i++) {
    int actualSignalIndex = firstSignal + i;
    if (!overview && actualSignalIndex == SCOPE_PADDING) {
      continue;  // the bit that is not used: a gap in the overview, nothing here
    }
    if (plot.y + i * rows.pitch + rows.height > bottom) {
      break;  // this trace and those below it lie under the bar
    }
    bool signalValue = _extractSignalFromState(stateData, actualSignalIndex);

    // HIGH a thick line at the top of the trace, LOW a pixel near its
    // bottom (ScopeLayout::levelRows()).
    const int baseY = plot.y + (i * rows.pitch);
    const uint16_t color = _signalColor(actualSignalIndex);
    if (signalValue) {
      gfx.drawFastVLine(plotX, baseY + levels.highTop, levels.highRows, color);
    } else {
      gfx.drawPixel(plotX, baseY + levels.lowRow, color);
    }
  }
}

// The bus as it reads right now, as one line of the log: the address, the
// data byte, and the control lines that are LOW by name - every other one is
// HIGH. A plot shows how the lines move; this is what they are, as text that
// can be sent to someone.
//
//   Scope: snapshot addr=3C00 data=41 low=RD*,RAS*,MUX
//   Scope: snapshot out addr=FFFF data=00 ctrl=TEST*
//
// The second line is which lines the harness drives: each pin's direction
// as the library has it set, through its own accessors (Model1LowLevel.h,
// its pin map - no register is read here), the control lines at the bits
// of their levels (BusSnapshot::controlsOf()). getStateConfigData() packs
// the same bits into 64, in some 700 bytes of flash nothing else needs;
// Model1.logState() allocates 255 bytes.
void SignalOscilloscope::_logSnapshot() {
  const uint64_t state = Model1.getStateData();
  char low[BusSnapshot::LOW_LINES_SIZE];
  BusSnapshot::formatLowLines(state, scopeControlLineName, low, sizeof(low));
  logInfo(TX("Scope: snapshot addr=%04X data=%02X low=%s"), BusSnapshot::address(state),
          BusSnapshot::data(state), low);
  typedef Model1LowLevel Pins;
  uint16_t controls = 0;
  controls |= Pins::configReadRD() ? 0x1000 : 0;
  controls |= Pins::configReadWR() ? 0x0800 : 0;
  controls |= Pins::configReadIN() ? 0x0400 : 0;
  controls |= Pins::configReadOUT() ? 0x0200 : 0;
  controls |= Pins::configReadRAS() ? 0x0100 : 0;
  controls |= Pins::configReadCAS() ? 0x0080 : 0;
  controls |= Pins::configReadMUX() ? 0x0040 : 0;
  controls |= Pins::configReadSYS_RES() ? 0x0010 : 0;  // 0x0020 is no line (pin 17)
  controls |= Pins::configReadINT_ACK() ? 0x0008 : 0;
  controls |= Pins::configReadINT() ? 0x0004 : 0;
  controls |= Pins::configReadTEST() ? 0x0002 : 0;
  controls |= Pins::configReadWAIT() ? 0x0001 : 0;
  BusSnapshot::formatLines(controls, true, scopeControlLineName, low, BusSnapshot::OUT_LINES_SIZE);
  logInfo(TX("Scope: snapshot out addr=%04X data=%02X ctrl=%s"), Pins::configReadAddressBus(),
          Pins::configReadDataBus(), low);
  notifyF(F("Snapshot logged"));
}

// Trace n is bit 63 - n of getStateData():
//   bits 63-48  address bus A15-A0
//   bits 47-40  data bus D7-D0
//   bits 39-33  RD*, WR*, IN*, OUT*, RAS*, CAS*, MUX; bit 32 is not used
//   bits 31-27  SYS_RES*, INT_ACK*, INT*, TEST*, WAIT*
bool SignalOscilloscope::_extractSignalFromState(uint64_t stateData, int signalIndex) {
  if (signalIndex < 0 || signalIndex >= SIGNAL_COUNT || signalIndex == SCOPE_PADDING) {
    return false;
  }
  return BusSnapshot::level(stateData, (uint8_t)signalIndex);
}

void SignalOscilloscope::_drawSignalLabels() {
  Adafruit_GFX& gfx = M1Shield.getGFX();
  const PlotArea plot = _plotArea();
  const int contentLeft = _getContentLeft();

  int signalsOnPage = _signalsOnPage();
  int firstSignal = _firstSignalOnPage();

  const bool overview = _onOverview();
  const ScopeLayout::Rows rows = _rows();

  // The overview sets small labels in three staggered columns. The other
  // pages have a label per row: large where the rows are high enough and the
  // display is wide enough, small where not.
  const uint8_t labelSize = _labelSize();
  gfx.setTextSize(labelSize);

  for (int i = 0; i < signalsOnPage; i++) {
    int actualSignalIndex = firstSignal + i;
    if (!overview && actualSignalIndex == SCOPE_PADDING) {
      continue;  // the bit that is not used has no row of its own to name
    }

    // Calculate position for this signal on the page
    int baseY = plot.y + (i * rows.pitch);

    int labelX, labelY;
    if (overview) {
      // 3-column staggering to prevent overlap
      int column = i % 3;
      labelX = contentLeft + 2 + (column * 23);  // 23 pixels apart for 3-char labels
      labelY = baseY + (rows.height / 2) - 3;    // Center vertically in signal space
    } else if (labelSize >= 2) {
      labelX = contentLeft + 15;
      labelY = baseY + (rows.height / 2) - 6;  // Center for larger text
    } else {
      labelX = contentLeft + 2;
      labelY = baseY + (rows.height / 2) - 3;
    }

    // A label has the colour of its trace.
    gfx.setTextColor(_signalColor(actualSignalIndex));
    gfx.setCursor(labelX, labelY);

    // Where a row has a label to itself there is room for the asterisk of a
    // line that is active LOW.
    char label[SCOPE_LABEL_SIZE];
    scopeSignalLabel((uint8_t)actualSignalIndex, !overview, label);
    gfx.print(label);
  }

  gfx.setTextSize(1);
}

// Each group of signals has its colour, and the detail pages follow the
// groups: address (two pages), data, bus control, system.
uint16_t SignalOscilloscope::_signalColor(int signalIndex) {
  if (signalIndex == SCOPE_PADDING) {
    return M1Shield.convertColor(SCOPE_PADDING_INK);
  }
  if (signalIndex < SCOPE_DATA_FIRST) {
    return Ink::device(Ink::YELLOW);
  } else if (signalIndex < SCOPE_CONTROL_FIRST) {
    return Ink::device(Ink::GREEN);
  } else if (signalIndex < SCOPE_SYSTEM_FIRST) {
    return Ink::device(Ink::CYAN);
  }
  return Ink::device(Ink::MAGENTA);  // the system lines, up to SIGNAL_COUNT
}

int SignalOscilloscope::_signalsOnPage() const {
  return ScopeLayout::signalsOn((uint8_t)_currentPage, _plotHeight());
}

int SignalOscilloscope::_firstSignalOnPage() const {
  return ScopeLayout::firstSignal((uint8_t)_currentPage, _plotHeight());
}
