#include "./DRAMContentViewerConsole.h"

#include <Arduino.h>
#include <Model1.h>

#include "../../BusScope.h"
#include "../../ConsoleStyle.h"
#include "../../CountOf.h"
#include "../../ScreenFactory.h"
#include "../../globals.h"
#include "../../memory_map.h"
#include "./DRAMMenu.h"

DRAMContentViewerConsole::DRAMContentViewerConsole() : ConsoleScreen() {
  setTitleF(F("DRAM Viewer"));

  _currentAddress = MemoryMap::DRAM_START;

  // Set button labels for navigation
  const __FlashStringHelper *buttons[] = {F("M:Exit"), F("UP:Prev"), F("DN:Next")};
  setButtonItemsF(buttons, countOf(buttons));
}

void DRAMContentViewerConsole::_executeOnce() {
  displayDRAMContent();
}

void DRAMContentViewerConsole::displayDRAMContent() {
  cls();
  setInk(*this, Ink::TEXT);

  // Get current DRAM size from globals
  uint16_t dramSizeKB = Globals.getDRAMSizeKB();
  const uint16_t dramEndAddress = (uint16_t)(MemoryMap::dramEnd(dramSizeKB) - 1);  // last address

  // Get dynamic dimensions based on available screen space
  uint16_t linesPerPage = getLinesPerPage();
  uint16_t bytesPerLine = getBytesPerLine();

  // Display hex dump
  BusScope bus;
  if (!bus.acquire(F("DRAM viewer"))) {
    setInk(*this, Ink::FAIL);
    println(busRefusedText());
    return;
  }
  for (uint16_t line = 0; line < linesPerPage; line++) {
    uint16_t lineAddress = _currentAddress + (line * bytesPerLine);

    // Build complete line as a single string
    String completeLine = "";

    // Address column (magenta will be set before printing)
    String addressPart = "";
    if (lineAddress < 0x1000)
      addressPart += "0";
    if (lineAddress < 0x0100)
      addressPart += "0";
    if (lineAddress < 0x0010)
      addressPart += "0";
    addressPart += String(lineAddress, HEX);
    addressPart += ": ";

    // Hex bytes
    String hexPart = "";
    for (uint16_t col = 0; col < bytesPerLine; col++) {
      uint16_t address = lineAddress + col;
      if (address >= MemoryMap::DRAM_START && address <= dramEndAddress)  // selected size
      {
        uint8_t value = Model1.readMemory(address);
        if (value < 0x10)
          hexPart += "0";
        hexPart += String(value, HEX);
        hexPart += " ";
      } else {
        hexPart += "-- ";
      }
    }

    // ASCII representation
    String asciiPart = " ";
    for (uint16_t col = 0; col < bytesPerLine; col++) {
      uint16_t address = lineAddress + col;
      if (address >= MemoryMap::DRAM_START && address <= dramEndAddress) {
        uint8_t value = Model1.readMemory(address);
        // Standard hex editor convention:
        // 0x00-0x1F: Control characters -> "."
        // 0x20-0x7F: Printable ASCII -> actual character
        // 0x80-0xFF: Extended/graphics characters -> "."
        if (value >= 0x20 && value <= 0x7F) {
          asciiPart += (char)value;
        } else {
          asciiPart += ".";
        }
      } else {
        asciiPart += " ";
      }
    }

    // Print address in yellow
    setInk(*this, Ink::VALUE);
    print(addressPart);

    // Print hex bytes in cyan
    setInk(*this, Ink::DATA);
    print(hexPart);

    // Print ASCII in white
    setInk(*this, Ink::TEXT);
    println(asciiPart);
  }
  bus.release();
}

Screen *DRAMContentViewerConsole::actionTaken(ActionTaken action, int8_t offsetX, int8_t offsetY) {
  if (action & BUTTON_MENU) {
    return makeScreen<DRAMMenu>();
  }

  if (action & UP_ANY) {
    uint16_t linesPerPage = getLinesPerPage();
    uint16_t bytesPerLine = getBytesPerLine();
    uint16_t pageSize = bytesPerLine * linesPerPage;
    // Ensure we don't go below DRAM start and have a full page to go back
    if (_currentAddress >= MemoryMap::DRAM_START + pageSize) {
      _currentAddress -= pageSize;
      displayDRAMContent();
    }
    return nullptr;
  }

  if (action & DOWN_ANY) {
    uint16_t linesPerPage = getLinesPerPage();
    uint16_t bytesPerLine = getBytesPerLine();
    uint16_t pageSize = bytesPerLine * linesPerPage;

    // The end of the selected DRAM, one past its last byte. 32 bits: with
    // 48 KB it is 0x10000, which would be 0 in 16 bits and make the guard
    // below permanently false.
    const uint32_t dramEndAddress = MemoryMap::dramEnd(Globals.getDRAMSizeKB());

    // Ensure the next page fits entirely within selected DRAM size
    if ((uint32_t)_currentAddress + pageSize <= dramEndAddress) {
      _currentAddress += pageSize;
      displayDRAMContent();
    }
    return nullptr;
  }

  return nullptr;
}

uint16_t DRAMContentViewerConsole::getLinesPerPage() const {
  // Account for header (2 lines: title + blank line)
  // Use the ConsoleScreen's internal dimensions and line height
  uint16_t availableHeight = _getContentHeight();
  uint16_t headerHeight = 2 * 8;  // Assuming default text size (8 pixels per line)

  // Use current text size to calculate line height
  uint16_t lineHeight = 8;  // Default size 1 text height

  // Calculate usable height after header
  uint16_t usableHeight = availableHeight - headerHeight;

  // Calculate how many lines fit, with a minimum of 5 lines
  uint16_t calculatedLines = usableHeight / lineHeight;

  // Ensure we have at least 5 lines and don't exceed reasonable limits
  if (calculatedLines < 5)
    calculatedLines = 5;

  return calculatedLines;
}

uint16_t DRAMContentViewerConsole::getBytesPerLine() const {
  // Get available content width
  uint16_t contentWidth = _getContentWidth();

  // Calculate character width for default text size
  uint16_t charWidth = 6;  // Default size 1 character width
  uint16_t maxChars = contentWidth / charWidth;

  // Format: "XXXX: " (6 chars) + hex bytes (3 chars each) + " " (1 char) + ASCII (1 char each)
  // Total per byte: 4 characters (3 hex + 1 ASCII)
  // Fixed overhead: 7 characters (address + ": " + space between hex and ASCII)

  // Calculate: maxChars = 7 + (4 * bytesPerLine)
  // Solve for bytesPerLine: (maxChars - 7) / 4
  uint16_t calculatedBytes = (maxChars > 7) ? (maxChars - 7) / 4 : 8;

  // Ensure reasonable bounds: minimum 8, maximum 32
  if (calculatedBytes < 8)
    calculatedBytes = 8;
  else if (calculatedBytes > 32)
    calculatedBytes = 32;

  // Prefer multiples of 8 for better alignment
  calculatedBytes = (calculatedBytes / 8) * 8;

  return calculatedBytes;
}
