#include "./VRAMContentViewerConsole.h"

#include <Arduino.h>
#include <Model1.h>

#include "../../BusScope.h"
#include "../../ConsoleStyle.h"
#include "../../CountOf.h"
#include "../../ScreenFactory.h"
#include "../../memory_map.h"
#include "./VideoMenu.h"

VRAMContentViewerConsole::VRAMContentViewerConsole() : ConsoleScreen() {
  setTitleF(F("VRAM Viewer"));

  _currentAddress = MemoryMap::VIDEO_RAM_START;

  // Set button labels for navigation
  const __FlashStringHelper *buttons[] = {F("M:Exit"), F("UP:Prev"), F("DN:Next")};
  setButtonItemsF(buttons, countOf(buttons));
}

void VRAMContentViewerConsole::_executeOnce() {
  displayVRAMContent();
}

void VRAMContentViewerConsole::displayVRAMContent() {
  cls();
  setInk(*this, Ink::TEXT);

  // Get dynamic dimensions based on available screen space
  uint16_t linesPerPage = getLinesPerPage();
  uint16_t bytesPerLine = getBytesPerLine();

  // Display hex dump
  BusScope bus;
  if (!bus.acquire(F("VRAM viewer"))) {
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
      if (address >= MemoryMap::VIDEO_RAM_START && address < MemoryMap::VIDEO_RAM_END)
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

    // ASCII/Character representation
    String charPart = " ";
    for (uint16_t col = 0; col < bytesPerLine; col++) {
      uint16_t address = lineAddress + col;
      if (address >= MemoryMap::VIDEO_RAM_START && address < MemoryMap::VIDEO_RAM_END) {
        uint8_t value = Model1.readMemory(address);
        // Standard hex editor convention:
        // 0x00-0x1F: Control characters -> "."
        // 0x20-0x7F: Printable ASCII -> actual character
        // 0x80-0xFF: Extended/graphics characters -> "."
        if (value >= 0x20 && value <= 0x7F) {
          charPart += (char)value;
        } else {
          charPart += ".";
        }
      } else {
        charPart += " ";
      }
    }

    // Print address in yellow
    setInk(*this, Ink::VALUE);
    print(addressPart);

    // Print hex bytes in cyan
    setInk(*this, Ink::DATA);
    print(hexPart);

    // Print characters in white
    setInk(*this, Ink::TEXT);
    println(charPart);
  }
  bus.release();
}

Screen *VRAMContentViewerConsole::actionTaken(ActionTaken action, int8_t offsetX, int8_t offsetY) {
  if (action & BUTTON_MENU) {
    return makeScreen<VideoMenu>();
  }

  if (action & UP_ANY) {
    uint16_t linesPerPage = getLinesPerPage();
    uint16_t bytesPerLine = getBytesPerLine();
    uint16_t pageSize = bytesPerLine * linesPerPage;
    // Ensure we don't go below VRAM start and have a full page to go back
    if (_currentAddress >= MemoryMap::VIDEO_RAM_START + pageSize) {
      _currentAddress -= pageSize;
      displayVRAMContent();
    }
    return nullptr;
  }

  if (action & DOWN_ANY) {
    uint16_t linesPerPage = getLinesPerPage();
    uint16_t bytesPerLine = getBytesPerLine();
    uint16_t pageSize = bytesPerLine * linesPerPage;
    // Ensure the next page fits entirely within VRAM
    if (_currentAddress + pageSize <= MemoryMap::VIDEO_RAM_END) {
      _currentAddress += pageSize;
      displayVRAMContent();
    }
    return nullptr;
  }

  return nullptr;
}

uint16_t VRAMContentViewerConsole::getLinesPerPage() const {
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

uint16_t VRAMContentViewerConsole::getBytesPerLine() const {
  // Get available content width
  uint16_t contentWidth = _getContentWidth();

  // Calculate character width for default text size
  uint16_t charWidth = 6;  // Default size 1 character width
  uint16_t maxChars = contentWidth / charWidth;

  // Format: "XXXX: " (6 chars) + hex bytes (3 chars each) + " " (1 char) + chars (1 char each)
  // Total per byte: 4 characters (3 hex + 1 char)
  // Fixed overhead: 7 characters (address + ": " + space between hex and chars)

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
