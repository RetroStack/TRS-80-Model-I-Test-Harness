#include "./SignalOscilloscope.h"

#include <Adafruit_GFX.h>
#include <Arduino.h>
#include <M1Shield.h>
#include <Model1.h>

#include "../../BusSnapshot.h"
#include "../../Buttons.h"
#include "../../ConsoleStyle.h"
#include "../../ControlLines.h"
#include "../../CountOf.h"
#include "../../LineList.h"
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
  const ControlLine line =
      (ControlLine)pgm_read_byte(&SCOPE_CONTROL_LINES[trace - SCOPE_CONTROL_FIRST]);
  strcpy_P(out, (PGM_P)ControlLines::name(line));
  return (uint8_t)strlen(out);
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
  _footerStale = false;
  _titleStale = false;
  _currentPage = 0;
  _setFooter();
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
  return ScopeLayout::rows(_plotHeight(), (uint8_t)_getSignalsOnCurrentPage(), _onOverview());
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

// The footer says what LEFT does now: stop a running plot, or run a stopped
// one.
void SignalOscilloscope::_setFooter() {
  const __FlashStringHelper* buttons[] = {Hint::back(), _isRunning ? F("LT:Hold") : F("LT:Run"),
                                          F("RT:Clear"), F("UP/DN:Pg"), F("SEL:Log")};
  // Five hints of eight characters need 320 pixels. A narrower panel shows
  // the first four; SELECT writes its snapshot there all the same.
  const uint8_t shown = M1Shield.getScreenWidth() >= 320 ? countOf(buttons) : countOf(buttons) - 1;
  setButtonItemsF(buttons, shown);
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

  // A page change or a reset asked for a clean plot.
  if (_needsFullRedraw) {
    _drawContent();
    drawn = true;
  }

  if (_footerStale) {
    _setFooter();
    _drawFooter();
    _footerStale = false;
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
  if (_isRunning && currentTime - _lastUpdate > UPDATE_INTERVAL) {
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
  if (action & BUTTON_MENU) {
    return makeScreen<AdvancedMenu>();
  }
  if (isJoystickRepeat(action, _joystickRepeat)) {
    return nullptr;  // a joystick held to one side turns a page at a time
  }

  if (action & LEFT_ANY) {  // Start/Stop
    _isRunning = !_isRunning;
    _footerStale = true;  // LEFT does the opposite now
    _titleStale = true;   // and the title says which it is
    Globals.logger.infoF(_isRunning ? F("Scope: running") : F("Scope: held"));
    return nullptr;
  }

  if (action & UP_ANY) {
    _changePage(-1);
    return nullptr;
  }

  if (action & DOWN_ANY) {
    _changePage(1);
    return nullptr;
  }

  if (action & RIGHT_ANY) {  // Reset: loop() clears the plot
    _plotPosition = 0;
    _needsFullRedraw = true;
    Globals.logger.infoF(F("Scope: plot cleared"));
    return nullptr;
  }

  if (action & BUTTON_SELECT) {
    _logSnapshot();
    return nullptr;
  }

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
#if HARNESS_DEBUG
  char first[SCOPE_LABEL_SIZE];
  char last[SCOPE_LABEL_SIZE];
  scopeSignalLabel((uint8_t)_getFirstSignalOnCurrentPage(), false, first);
  scopeSignalLabel((uint8_t)(_getFirstSignalOnCurrentPage() + _getSignalsOnCurrentPage() - 1),
                   false, last);
  LOG_DEBUG(F("Scope: page %u of %u, %s to %s"), (unsigned int)(_currentPage + 1),
            (unsigned int)_pageCount(), first, last);
#endif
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

  // Clear only this single vertical column (creates the gap)
  if (clearGap) {
    gfx.drawFastVLine(plot.x + x, plot.y, plot.height, M1Shield.convertColor(Ink::BACKGROUND));
  } else {
    gfx.drawFastVLine(plot.x + x, plot.y, plot.height, Ink::device(Ink::RED));
  }
}

void SignalOscilloscope::_drawSignalColumn(int x, uint64_t stateData) {
  Adafruit_GFX& gfx = M1Shield.getGFX();
  const PlotArea plot = _plotArea();
  const int plotX = plot.x + x;

  // Draw signal values for this column
  int signalsOnPage = _getSignalsOnCurrentPage();
  int firstSignal = _getFirstSignalOnCurrentPage();

  const bool overview = _onOverview();
  const ScopeLayout::Rows rows = _rows();

  for (int i = 0; i < signalsOnPage; i++) {
    int actualSignalIndex = firstSignal + i;
    if (!overview && actualSignalIndex == SCOPE_PADDING) {
      continue;  // the bit that is not used: a gap in the overview, nothing here
    }
    bool signalValue = _extractSignalFromState(stateData, actualSignalIndex);

    // Calculate position for this signal on the page
    int baseY = plot.y + (i * rows.pitch);
    int yPos = baseY + (signalValue ? 1 : rows.height - 2);

    // Draw thicker line when signal is high, thinner when low
    uint16_t color = _getSignalColor(actualSignalIndex);
    if (signalValue) {
      // For larger pages, draw thicker lines
      int thickness = overview ? 2 : 3;
      gfx.drawFastVLine(plotX, yPos, thickness, color);
    } else {
      // Draw single pixel for low signal
      gfx.drawPixel(plotX, yPos, color);
    }
  }
}

// The bus as it reads right now, as one line of the log: the address, the
// data byte, and the control lines that are LOW by name - every other one is
// HIGH. A plot shows how the lines move; this is what they are, as text that
// can be sent to someone.
//
//   Scope: snapshot addr=3C00 data=41 low=RD*,RAS*,MUX
void SignalOscilloscope::_logSnapshot() {
  const uint64_t state = Model1.getStateData();
  char low[BusSnapshot::LOW_LINES_SIZE];
  BusSnapshot::formatLowLines(state, scopeControlLineName, low, sizeof(low));
  Globals.logger.infoF(F("Scope: snapshot addr=%04X data=%02X low=%s"), BusSnapshot::address(state),
                       BusSnapshot::data(state), low);
  notifyF(F("Snapshot logged"));
}

// Trace n is bit 63 - n of getStateData():
//   bits 63-48  address bus A15-A0
//   bits 47-40  data bus D7-D0
//   bits 39-33  RD, WR, IN, OUT, RAS, CAS, MUX; bit 32 is not used
//   bits 31-27  SYS_RES, INT_ACK, INT, TEST, WAIT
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

  int signalsOnPage = _getSignalsOnCurrentPage();
  int firstSignal = _getFirstSignalOnCurrentPage();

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
    gfx.setTextColor(_getSignalColor(actualSignalIndex));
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
uint16_t SignalOscilloscope::_getSignalColor(int signalIndex) const {
  if (signalIndex == SCOPE_PADDING) {
    return M1Shield.convertColor(SCOPE_PADDING_INK);
  }
  if (signalIndex < SCOPE_DATA_FIRST) {
    return Ink::device(Ink::YELLOW);
  } else if (signalIndex < SCOPE_CONTROL_FIRST) {
    return Ink::device(Ink::GREEN);
  } else if (signalIndex < SCOPE_SYSTEM_FIRST) {
    return Ink::device(Ink::CYAN);
  } else if (signalIndex < SIGNAL_COUNT) {
    return Ink::device(Ink::MAGENTA);
  }

  // Default fallback
  return Ink::device(Ink::WHITE);
}

int SignalOscilloscope::_getSignalsOnCurrentPage() const {
  return ScopeLayout::signalsOn((uint8_t)_currentPage, _plotHeight());
}

int SignalOscilloscope::_getFirstSignalOnCurrentPage() const {
  return ScopeLayout::firstSignal((uint8_t)_currentPage, _plotHeight());
}
