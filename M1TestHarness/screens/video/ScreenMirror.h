/*
 * ScreenMirror.h - a mirror of the TRS-80 Model I's screen
 * Authors: Marcel Erz (RetroStack)
 * Released under the MIT License.
 */

#ifndef SCREEN_MIRROR_H
#define SCREEN_MIRROR_H

#include <Adafruit_GFX.h>
#include <Arduino.h>
#include <ContentScreen.h>

#include "../../Buttons.h"
#include "../../MirrorView.h"
#include "../../config.h"
#include "../../memory_map.h"

// What the mirror keeps of what it has drawn: on the 128x64 panels, whose
// view shows a few rows of some twenty characters, only the cells the view
// can draw (MirrorView::windowSlot()), in a window as large as the panel
// less the mirror's padding of 3 pixels on each side allows; elsewhere one
// byte per character of the Model I's screen. A change of the view, of the
// font or of the characters to the line draws every pixel of the view again
// (_redraw()), which does not look at what was drawn: the window then holds
// the cells of the new view.
#if HARNESS_DISPLAY == HARNESS_DISPLAY_SSD1306 || HARNESS_DISPLAY == HARNESS_DISPLAY_SH1106
constexpr bool MIRROR_WRITTEN_WINDOW = true;
const uint16_t MIRROR_WRITTEN_CELLS =
    (uint16_t)MirrorView::windowColumns(128 - 6) * MirrorView::windowRows(64 - 6);
#else
constexpr bool MIRROR_WRITTEN_WINDOW = false;
const uint16_t MIRROR_WRITTEN_CELLS = MemoryMap::VIDEO_RAM_BYTES;
#endif

// A read-only mirror of the Model I's screen: the 64 x 16 characters of its
// video RAM, drawn with the Model I's character shapes.
//
// What it does to the Model I. It takes the bus (TEST*) for one read of the
// 1 KB at 0x3C00 when it opens, and again at the top of every sweep over the
// screen, at most once in 500 ms, for as long as it is open and live. A
// program on the Model I is halted for each read; docs/constraints.md,
// section 1, says what a takeover can cost on a machine without the TEST*
// modification. It never writes. When the bus is refused, the mirror keeps
// what it has, says so once - in the log, in a notification, and in its
// title, "Mirror: Stale" - and reads again once it can: it looks at a TEST*
// that reads LOW until it lets go, does not try again on an interface's
// outward connector, and tries a TEST* that does not go LOW ever less often,
// up to every 8 s (MirrorView::retryAfterMs()). The first read after a
// refused first one draws the whole area again.
//
// SELECT holds the picture. While it is held the mirror leaves the bus
// alone: that is the way to look at a screen without halting the program
// that drew it twice a second. The mirror is live when it opens. MENU leads
// back to the Video menu, and the log says how often the visit took the bus
// and how often it was refused.
//
// 32 characters to the line. Each read also asks port 0xFF which mode the
// Model I is in. In 32-character mode it shows the even columns of video
// RAM, each as wide as two, and so does the mirror.
//
// How it draws. It keeps two copies of video RAM: what was last read and
// what is on the display. Each pass of loop() looks at one character and,
// where the copies differ, writes the pixels that differ. A sweep over the
// screen is 1,024 passes. After a scroll or a change of font the next sweep
// writes every pixel.
//
// Most displays show less than 64 x 16 characters; the buttons move the
// view (see actionTaken() and MirrorView.h), and a bar below and one right
// of the characters show which part of the Model I's screen it is.
//
// The two copies are 2 KB of the screen object, which exists only while the
// screen is open; on a 128x64 panel the second holds only the cells its view
// can draw (MIRROR_WRITTEN_CELLS, above), and the two are about 1.1 KB.
class ScreenMirror : public ContentScreen {
 public:
  ScreenMirror();

  // Loads video RAM when a load is due, then draws one character. A buffered
  // display is updated once per sweep.
  void loop() override;

  // MENU: back to the Video menu.
  // RIGHT, DOWN: move the view right or down.
  // LEFT, UP: move the view left or up; at the left or top edge, where there
  // is nowhere to go, switch the font.
  // LEFT and RIGHT together, or the joystick button: switch the font.
  // SELECT: hold the picture, or follow the Model I again.
  Screen* actionTaken(ActionTaken action, int8_t offsetX, int8_t offsetY) override;

 protected:
  // Clears the content area and starts a full redraw. Until video RAM has
  // been read there is nothing to draw, and the area says why. The
  // characters themselves are drawn by loop().
  void _drawContent() override;

 private:
  static const int NO_REDRAW = -1;  // _redrawIndex while no full redraw is in progress

  // The next character of the sweep: drawn if it has changed, or if a full
  // redraw is in progress. Returns whether it was drawn.
  bool _updateNext();

  // Starts a full redraw.
  void _redraw();

  // Moves the view one step: left or right, up or down. A step is several
  // characters and never leaves the Model I's screen. The view and the bars
  // are drawn from loop().
  void _scrollHorizontal(bool right);
  void _scrollVertical(bool down);
  // After a step: the view is drawn again, all of it, and the bars.
  void _viewMoved();

  // Switches to the other font.
  void _nextFont();

  // Reads video RAM into _bufferedVidMem, and the 32/64 mode, under one bus
  // takeover.
  void _loadFromModel1();

  // Holds the picture, or follows the Model I again.
  void _toggleHold();

  // Sets the footer to what the buttons do in this layout, at this place.
  void _setFooter();

  // What the footer depends on, as one value: it is set again when this
  // differs from the value it was set for.
  uint8_t _footerNow() const;

  // Whether this display shows all of the Model I's screen.
  bool _showsAll() const;

  // Draws the two bars that show where the view is: from loop() after a
  // scroll, and with the content.
  void _drawBars();

  // Where in _writtenVidMem the character of the sweep is kept: nullptr
  // where the window has no place for it, because the view cannot draw it.
  uint8_t* _writtenOfNext();

  // The twelve scanlines of character `code` into `lines`, leftmost pixel in
  // bit 7; codes from 128 are block graphics (MirrorFont::graphicsRow).
  void _cellLines(uint8_t code, uint8_t* lines);

  // Draws a character cell. terminalX and terminalY are its top left corner
  // in pixels from the top left of the content area, and are negative for a
  // cell that the view has partly scrolled out. Only pixels that differ
  // between the two characters are written, unless a full redraw is in
  // progress.
  void _updateXY(int16_t terminalX, int16_t terminalY, uint8_t currentCharIndex,
                 uint8_t previousCharIndex);

  // Draws row y (0-11) of a cell: the six pixels of the two patterns that
  // differ and lie inside the content area.
  void _updatePixelLine(Adafruit_GFX& gfx, uint8_t currentPixelLine, uint8_t previousPixelLine,
                        int16_t terminalX, int16_t terminalY, uint16_t y);

  // Video RAM as last read: one byte per character, row by row.
  uint8_t _bufferedVidMem[MemoryMap::VIDEO_RAM_BYTES];
  // What is drawn on the display: compared with the above to find changes.
  // One byte per character, or per cell of the view's window (above).
  uint8_t _writtenVidMem[MIRROR_WRITTEN_CELLS];

  // Where the sweep is: the index into video RAM and the same as column and
  // row.
  int _currentUpdateIndex;
  uint8_t _xCoordinate;
  uint8_t _yCoordinate;

  uint8_t _fontIndex;  // which of the two fonts is drawn

  // The view: the column and row of the Model I's screen shown at the top
  // left of the content area.
  uint8_t _horizontalScrollOffset;
  uint8_t _verticalScrollOffset;
  JoystickRepeat _joystickRepeat;  // a joystick held to one side scrolls step by step

  bool _held;            // the picture is held: nothing is read
  bool _wide;            // drawn with 32 characters to the line
  bool _lastReadWide;    // what the last read of the mode said
  bool _titleStale;      // the title does not say yet what MirrorView::titleOf() says
  uint8_t _shownFooter;  // _footerNow() when the footer was set, and MIRROR_BARS_STALE
  uint32_t _loadCount;   // how often video RAM has been read: bus takeovers

  bool _model1Loaded;  // video RAM has been read at least once
  // Takeovers refused in a row, up to 255: 0 when the last load took the
  // bus. See _loadFromModel1().
  uint8_t _refused;
  uint16_t _refusedCount;              // takeovers refused this visit, up to 65,535
  unsigned long _model1VideoLoadTime;  // millis() of the last load attempt

  // Something was drawn in this sweep that a buffered display has not been
  // told about yet. See loop().
  bool _unflushed;

  // A full redraw is a sweep in which every pixel is written. It ends when
  // the sweep is back at this index; NO_REDRAW when none is in progress.
  int _redrawIndex;

  // The area the characters are drawn in, in display pixels. All 0 until the
  // first load, when it is measured.
  uint16_t _contentLeft;
  uint16_t _contentTop;
  uint16_t _contentWidth;
  uint16_t _contentHeight;
};

#endif  // SCREEN_MIRROR_H
