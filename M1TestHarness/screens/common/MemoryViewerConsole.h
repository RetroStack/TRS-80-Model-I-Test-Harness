#ifndef MEMORY_VIEWER_CONSOLE_H
#define MEMORY_VIEWER_CONSOLE_H

#include <ConsoleScreen.h>

#include "../../Buttons.h"
#include "../../HeldLineGate.h"
#include "../../MemoryViewer.h"

// A paged hex dump of one region of the Model I's memory: the ROMs, video RAM,
// DRAM or the Expansion Interface's RAM. The ROM, Video, DRAM and Exp
// Interface (EI Viewer) menus each open it with their region.
//
// The first line says where the page is ("DRAM 4000-420F of 7FFF"). How many
// bytes a line holds, and whether there is room for the character column,
// follows from the display (MemoryViewer::layoutFor).
//
// Each page is read under one bus takeover, which is released before the
// screen waits for a button. Reading does not change the Model I's memory,
// but it does stop its program for the time of the read.
//
// UP and DOWN page; SELECT and LEFT jump to the next and the previous 1 KB
// boundary, round the region, a page each (MemoryViewer::jumpForward()).
// MENU returns to the menu the region belongs to. RIGHT
// sends the whole region, which holds the bus for seconds: it asks first
// where that would drive a line the last Bus Check found held
// (HeldLineGate.h).
class MemoryViewerConsole : public ConsoleScreen {
 public:
  explicit MemoryViewerConsole(MemoryViewer::Region region);

  // Sends the region to the serial port once RIGHT has asked for it.
  void loop() override;

  // MENU: back. UP, DOWN: a page. SELECT, LEFT: a KB on or back. RIGHT: the
  // whole region to the serial port.
  Screen* actionTaken(ActionTaken action, int8_t offsetX, int8_t offsetY) override;
  // The LED off (StatusLed.h): it is blue while the region is sent.
  void close() override;

 protected:
  void _executeOnce() override;

 private:
  void _showPage();
  void _dump();
  void _setFooter();
  const __FlashStringHelper* _regionName() const;
  MemoryViewer::Layout _layout() const;
  uint16_t _pageSize() const;
  uint32_t _regionEnd() const;

  JoystickRepeat _joystickRepeat;  // a stick held to one side steps once per interval
  MemoryViewer::Region _region;
  uint16_t _currentAddress;    // the first address on the page
  bool _dumpRequested;         // RIGHT was pressed; loop() sends the region
  HeldLineGate _heldLineGate;  // see HeldLineGate.h
};

#endif  // MEMORY_VIEWER_CONSOLE_H
