#ifndef SIGNAL_OSCILLOSCOPE_H
#define SIGNAL_OSCILLOSCOPE_H

#include <ContentScreen.h>

#include "../../Buttons.h"
#include "../../ScopeLayout.h"
#include "../../SignalRules.h"
#include "../../Timing.h"

// A rolling plot of every line the harness can read: the address and data
// bus and twelve control lines, sampled every UPDATE_INTERVAL ms. Page 1 is
// an overview of all of them; the pages after it show eight at a time.
//
// The plot only reads: what is on the lines is whatever the Model I, or the
// Signal Generator, puts there. Along the bottom is a bar of soft keys, as on
// an oscilloscope (ScopeBar.h): LEFT and RIGHT walk along it, SELECT acts on
// the highlighted cell - Hold or Run the plot, Clear it, Log the bus as it
// reads now - and then the Signal Generator's settings, each as its name and
// value: TEST* and Walk all change at a press, the others open a pop-up list
// of their options, walked with UP and DOWN, chosen with SELECT and left
// with MENU, LEFT or RIGHT. Such a choice drives the lines at once, as the
// Signal Gen menu's row does (AdvancedSignalController), and stays in force
// when the screen is left; a hazardous one takes a second press, as there.
// UP and DOWN turn the pages, MENU leads back to the Advanced menu. On a
// panel without a footer (128 pixels or less) the bar is shown on demand:
// the first press of LEFT, RIGHT or SELECT shows it over the bottom of the
// plot, and it goes BAR_SHOWN_MS after the last. On an interface's outward
// connector the generator is not offered.
//
// Drawing happens in loop() and nowhere else: a button sets a flag. Each pass
// that drew something ends with one M1Shield.display(), without which a
// buffered display (the OLED panels) would show nothing.
class SignalOscilloscope : public ContentScreen {
 public:
  SignalOscilloscope();
  void loop() override;
  Screen* actionTaken(ActionTaken action, int8_t offsetX, int8_t offsetY) override;

 protected:
  void _drawContent() override;
  void _drawFooter() override;  // the bar, where the panel has a footer
  void _restoreOverlayContent(uint16_t top, uint16_t height) override;

 private:
  // Signal definitions - ALL available signals from getStateData()
  static const int SIGNAL_COUNT = ScopeLayout::SIGNAL_COUNT;
  static const int UPDATE_INTERVAL = 20;  // ms between updates
  static const uint16_t BAR_SHOWN_MS = 5000;

  // The cells of the bar, in its order: the plot's three, then a cell for
  // each of the generator's settings, in SignalRules::GeneratorSetting order.
  enum Cell : uint8_t {
    CELL_RUN,
    CELL_CLEAR,
    CELL_LOG,
    FIRST_SETTING_CELL,
    CELL_COUNT = FIRST_SETTING_CELL + SignalRules::GENERATOR_SETTING_COUNT
  };

  // Where the traces are drawn, in display pixels.
  struct PlotArea {
    int x;
    int y;
    int width;
    int height;
  };

  PlotArea _plotArea() const;

  // How the plot is divided on this display (ScopeLayout.h): what the traces
  // share, whether the current page is the overview of all of them, how many
  // pages there are, the text size of the labels, and the height of one trace
  // with the distance to the next.
  uint16_t _plotHeight() const;
  bool _onOverview() const;
  int _pageCount() const;
  uint8_t _labelSize() const;
  ScopeLayout::Rows _rows() const;

  static bool _generatorOffered();
  uint8_t _barCount() const;
  static SignalRules::GeneratorSetting _settingOf(uint8_t cell);
  bool _choose(uint8_t cell, uint8_t option);
  void _openPopUp();
  void _closePopUp();
  void _movePopUp(bool forward);
  void _drawPopUp();

  bool _hasFooter() const;
  bool _barVisible() const;
  uint32_t _barEnabled() const;
  uint16_t _barTop() const;
  uint16_t _barHeight() const;
  uint16_t _plotBottom() const;  // where plot drawing stops: above the bar's band
  void _drawBar();
  void _cellText(uint8_t cell, char* out, uint8_t size) const;
  void _moveHighlight(bool forward);
  void _activateCell(uint8_t cell);
  void _hideBar();

  // The plot: its labels and columns, the snapshot in the log, the title.
  void _drawSignalLabels();
  void _clearPlotColumn(int x, bool clearGap);
  void _drawSignalColumn(int x, uint64_t stateData);
  static uint16_t _signalColor(int signalIndex);
  static bool _extractSignalFromState(uint64_t stateData, int signalIndex);
  void _logSnapshot();
  void _setTitle();
  void _toggleRunning();
  void _clearPlot();

  // Page management
  void _changePage(int step);
  int _signalsOnPage() const;
  int _firstSignalOnPage() const;

  // Current position in the rolling display
  int _plotPosition;  // Current X position for drawing

  // Paging support
  int _currentPage;  // Current page number (0-based)

  // Timing and state tracking
  unsigned long _lastUpdate;
  bool _needsFullRedraw;
  bool _isRunning;
  bool _titleStale;  // the page or _isRunning changed and the title still shows the old one
  JoystickRepeat _joystickRepeat;

  // The bar: the highlighted cell, the first one shown, and whether it has
  // to be drawn again. On a panel without a footer: whether it is shown, and
  // since when.
  uint8_t _barSelected;
  uint8_t _barFirst;
  bool _barStale;
  bool _barShown;
  unsigned long _barShownAt;

  // The pop-up of the highlighted cell: open, its highlighted option, the
  // first one shown, and whether it has to be drawn again. A hazardous
  // choice, from a pop-up or a cell, waits for its second press.
  bool _popUpOpen;
  uint8_t _popUpSelected;
  uint8_t _popUpFirst;
  bool _popUpStale;
  PendingChoice _pending;
};

#endif  // SIGNAL_OSCILLOSCOPE_H
