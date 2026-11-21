#include "./MemoryViewerConsole.h"

#include <Arduino.h>
#include <Model1.h>

#include "../../BusScope.h"
#include "../../ConsoleStyle.h"
#include "../../CountOf.h"
#include "../../ScreenFactory.h"
#include "../../Texts.h"
#include "../../globals.h"
#include "../dram/DRAMMenu.h"
#include "../rom/ROMMenu.h"
#include "../video/VideoMenu.h"

using MemoryViewer::Region;

MemoryViewerConsole::MemoryViewerConsole(Region region) : ConsoleScreen() {
  _region = region;
  _currentAddress = MemoryViewer::regionStart(region);

  switch (region) {
    case Region::ROM:
      setTitleF(F("ROM Viewer"));
      break;
    case Region::VIDEO_RAM:
      setTitleF(F("VRAM Viewer"));
      break;
    default:
      setTitleF(F("DRAM Viewer"));
      break;
  }

  // Set button labels for navigation
  const __FlashStringHelper* buttons[] = {Hint::back(), F("UP:Prev"), F("DN:Next")};
  setButtonItemsF(buttons, countOf(buttons));
}

void MemoryViewerConsole::_executeOnce() {
  _showPage();
}

// DRAM ends where the configured size says; that can change between two
// visits to this screen, so it is asked for every time.
uint32_t MemoryViewerConsole::_regionEnd() const {
  return MemoryViewer::regionEnd(_region, Globals.getDRAMSizeKB());
}

MemoryViewer::Layout MemoryViewerConsole::_layout() const {
  return MemoryViewer::layoutFor(_getContentWidth(), _getContentHeight());
}

uint16_t MemoryViewerConsole::_pageSize() const {
  const MemoryViewer::Layout layout = _layout();
  return (uint16_t)(layout.bytesPerLine * layout.linesPerPage);
}

void MemoryViewerConsole::_showPage() {
  cls();

  const uint16_t start = MemoryViewer::regionStart(_region);
  const uint32_t end = _regionEnd();
  const MemoryViewer::Layout layout = _layout();

  if (end <= start) {
    // Only DRAM can be empty: its size has not been set or detected yet.
    setInk(*this, Ink::WARN);
    println(F("DRAM size is not set."));
    println(F("Set it in DRAM menu."));
    return;
  }

  // One buffer for every part of a line, each printed in one piece: the
  // console redraws a buffered display on every write, so printing character
  // by character would redraw it for every character.
  char text[MemoryViewer::HEX_TEXT_SIZE];

  // Where this page is, and how far the region goes.
  setInk(*this, Ink::TEXT);
  if (!layout.compactPosition) {
    switch (_region) {
      case Region::ROM:
        print(F("ROM "));
        break;
      case Region::VIDEO_RAM:
        print(F("VRAM "));
        break;
      default:
        print(F("DRAM "));
        break;
    }
  }
  MemoryViewer::formatPosition(_currentAddress, end, _pageSize(), layout.compactPosition, text);
  println(text);

  BusScope bus;
  const __FlashStringHelper* who;
  switch (_region) {
    case Region::ROM:
      who = F("ROM viewer");
      break;
    case Region::VIDEO_RAM:
      who = F("VRAM viewer");
      break;
    default:
      who = F("DRAM viewer");
      break;
  }
  if (!bus.acquire(who)) {
    setInk(*this, Ink::FAIL);
    println(busRefusedText());
    return;
  }

  uint8_t bytes[MemoryViewer::MAX_BYTES_PER_LINE];
  const uint8_t bytesPerLine = layout.bytesPerLine;
  const uint16_t lines =
      MemoryViewer::linesOnPage(_currentAddress, end, bytesPerLine, layout.linesPerPage);

  for (uint16_t line = 0; line < lines; line++) {
    const uint16_t lineAddress = (uint16_t)(_currentAddress + line * bytesPerLine);

    // Each byte is read once and shown twice, as hex and as a character.
    for (uint8_t col = 0; col < bytesPerLine; col++) {
      const uint16_t address = (uint16_t)(lineAddress + col);
      if (MemoryViewer::inRegion(address, start, end)) {
        bytes[col] = Model1.readMemory(address);
      }
    }

    setInk(*this, Ink::VALUE);
    MemoryViewer::formatAddress(lineAddress, text);
    print(text);

    setInk(*this, Ink::DATA);
    MemoryViewer::formatHex(lineAddress, bytesPerLine, start, end, bytes, text);
    if (!layout.showText) {
      text[bytesPerLine * 3 - 1] = '\0';  // nothing follows the hex: no space after it
    }
    print(text);

    if (layout.showText) {
      setInk(*this, Ink::TEXT);
      MemoryViewer::formatAscii(lineAddress, bytesPerLine, start, end, bytes, text);
      print(text);
    }

    // No newline after the last line: it would move the cursor to the line
    // at which the console stops and asks for a button.
    if (line + 1 < lines) {
      println();
    }
  }
  bus.release();
}

Screen* MemoryViewerConsole::actionTaken(ActionTaken action, int8_t offsetX, int8_t offsetY) {
  if (action & BUTTON_MENU) {
    switch (_region) {
      case Region::ROM:
        return makeScreen<ROMMenu>();
      case Region::VIDEO_RAM:
        return makeScreen<VideoMenu>();
      default:
        return makeScreen<DRAMMenu>();
    }
  }

  if (action & UP_ANY) {
    const uint16_t pageSize = _pageSize();
    if (MemoryViewer::canPageUp(_currentAddress, MemoryViewer::regionStart(_region), pageSize)) {
      _currentAddress -= pageSize;
      _showPage();
    }
    return nullptr;
  }

  if (action & DOWN_ANY) {
    const uint16_t pageSize = _pageSize();
    if (MemoryViewer::canPageDown(_currentAddress, _regionEnd(), pageSize)) {
      _currentAddress += pageSize;
      _showPage();
    }
    return nullptr;
  }

  return nullptr;
}
