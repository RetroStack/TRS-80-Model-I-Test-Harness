#ifndef SIGNAL_OSCILLOSCOPE_H
#define SIGNAL_OSCILLOSCOPE_H

#include <ContentScreen.h>

// A rolling plot of every line the harness can read: the address and data
// bus and twelve control lines, sampled every UPDATE_INTERVAL ms. Page 1 is
// an overview of all of them; the pages after it show eight at a time.
//
// It only reads. What is on the lines is whatever the Model I, or the Signal
// Generator, puts there.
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

 private:
  // Signal definitions - ALL available signals from getStateData()
  static const int SIGNAL_COUNT = 37;
  static const int UPDATE_INTERVAL = 20;  // ms between updates - faster for responsiveness
  static const int SIGNALS_PER_PAGE = 8;  // Max signals per page (except first page shows all)
  static const int LABEL_WIDTH = 70;      // pixels left of the plot, for the labels

  // Where the traces are drawn, in display pixels.
  struct PlotArea {
    int x;
    int y;
    int width;
    int height;
  };
  PlotArea _plotArea() const;

  // The height of one trace on the current page, and the distance from one
  // trace to the next.
  void _rowMetrics(int plotHeight, int& rowHeight, int& rowPitch) const;

  // Current position in the rolling display
  int _plotPosition;  // Current X position for drawing

  // Paging support
  int _currentPage;  // Current page number (0-based)
  int _totalPages;   // Total number of pages

  // Timing and state tracking
  unsigned long _lastUpdate;
  bool _needsFullRedraw;
  bool _isRunning;
  bool _footerStale;  // _isRunning changed and the footer still shows the old hint

  // Private methods
  void _drawSignalLabels();
  void _clearPlotColumn(int x, bool clearGap);
  void _drawSignalColumn(int x, uint64_t stateData);
  uint16_t _getSignalColor(int signalIndex) const;
  static bool _extractSignalFromState(uint64_t stateData, int signalIndex);
  void _setFooter();

  // Page management
  void _changePage(int step);
  int _getSignalsOnCurrentPage() const;
  int _getFirstSignalOnCurrentPage() const;
};

#endif  // SIGNAL_OSCILLOSCOPE_H
