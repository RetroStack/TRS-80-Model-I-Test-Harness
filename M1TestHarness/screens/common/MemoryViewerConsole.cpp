#include "./MemoryViewerConsole.h"

#include <Arduino.h>
#include <Model1.h>

#include "../../BusScope.h"
#include "../../ConsoleStyle.h"
#include "../../CountOf.h"
#include "../../ScreenFactory.h"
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
  const __FlashStringHelper *buttons[] = {F("M:Exit"), F("UP:Prev"), F("DN:Next")};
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

uint16_t MemoryViewerConsole::_bytesPerLine() const {
  return MemoryViewer::bytesPerLine(_getContentWidth());
}

uint16_t MemoryViewerConsole::_pageSize() const {
  return (uint16_t)(_bytesPerLine() * MemoryViewer::linesPerPage(_getContentHeight()));
}

void MemoryViewerConsole::_showPage() {
  cls();
  setInk(*this, Ink::TEXT);

  const uint16_t start = MemoryViewer::regionStart(_region);
  const uint32_t end = _regionEnd();
  const uint16_t linesPerPage = MemoryViewer::linesPerPage(_getContentHeight());
  const uint8_t bytesPerLine = (uint8_t)_bytesPerLine();

  BusScope bus;
  const __FlashStringHelper *who;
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

  // One buffer for the three parts of a line, each printed in one piece: the
  // console redraws a buffered display on every write, so printing character
  // by character would redraw it for every character.
  uint8_t bytes[MemoryViewer::MAX_BYTES_PER_LINE];
  char text[MemoryViewer::HEX_TEXT_SIZE];

  for (uint16_t line = 0; line < linesPerPage; line++) {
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
    print(text);

    setInk(*this, Ink::TEXT);
    MemoryViewer::formatAscii(lineAddress, bytesPerLine, start, end, bytes, text);
    println(text);
  }
  bus.release();
}

Screen *MemoryViewerConsole::actionTaken(ActionTaken action, int8_t offsetX, int8_t offsetY) {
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
