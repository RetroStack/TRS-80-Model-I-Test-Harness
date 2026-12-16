#include "./MemoryViewerConsole.h"

#include <Arduino.h>
#include <M1Shield.h>
#include <Model1.h>

#include "../../BusScope.h"
#include "../../Buttons.h"
#include "../../ConsoleAccess.h"
#include "../../ConsoleStyle.h"
#include "../../CountOf.h"
#include "../../EiChecks.h"
#include "../../MemoryDump.h"
#include "../../Notices.h"
#include "../../ScreenFactory.h"
#include "../../StatusLed.h"
#include "../../Texts.h"
#include "../../config.h"
#include "../../globals.h"
#include "../dram/DRAMMenu.h"
#include "../expansion/ExpansionMenu.h"
#include "../rom/ROMMenu.h"
#include "../video/VideoMenu.h"

namespace {

// A region's names, by MemoryViewer::Region: who takes the bus, and what the
// screen and the log call it. A table, not switches: a switch that only
// returns addresses becomes a table of its own, in RAM (Texts.cpp).
struct ViewerNames {
  char who[12];
  char name[7];
};
const ViewerNames VIEWER_NAMES[] PROGMEM = {
    {"ROM viewer", "ROM"},
    {"VRAM viewer", "VRAM"},
    {"DRAM viewer", "DRAM"},
    {"EI viewer", "EI RAM"},
};
static_assert(countOf(VIEWER_NAMES) == (uint8_t)MemoryViewer::Region::EI_RAM + 1,
              "a name for every region");
// EiChecks::bankStart(0), which is not constexpr.
static_assert(MemoryViewer::EI_RAM_START ==
                  Probes::DRAM + EiChecks::FIRST_BANK * Probes::DRAM_BANK_BYTES,
              "the EI viewer starts at the interface's first bank");

const ViewerNames& viewerNamesOf(MemoryViewer::Region region) {
  return VIEWER_NAMES[(uint8_t)region];
}

// The 128x64 panels' line with its characters (MemoryViewer::
// compactLineFits()): in their images only, so that the colour panels'
// images do not carry it.
#if HARNESS_DISPLAY == HARNESS_DISPLAY_SSD1306 || HARNESS_DISPLAY == HARNESS_DISPLAY_SH1106
constexpr bool VIEWER_COMPACT_LINE = true;
#else
constexpr bool VIEWER_COMPACT_LINE = false;
#endif

// The title: the name of the menu row that opens it (ScreenName). Chosen in
// turn, not by a switch, for the same reason.
const __FlashStringHelper* viewerTitleOf(MemoryViewer::Region region) {
  if (region == MemoryViewer::Region::VIDEO_RAM) {
    return ScreenName::vramViewer();
  }
  if (region == MemoryViewer::Region::DRAM) {
    return ScreenName::dramViewer();
  }
  if (region == MemoryViewer::Region::EI_RAM) {
    return ScreenName::eiViewer();
  }
  return ScreenName::romViewer();
}

}  // namespace

MemoryViewerConsole::MemoryViewerConsole(MemoryViewer::Region region) : ConsoleScreen() {
  _region = region;
  _currentAddress = MemoryViewer::regionStart(region);
  _dumpRequested = false;

  setTitleF(viewerTitleOf(region));

  _setFooter();
}

// What the buttons do on a page: SELECT's jump a fifth hint where the panel
// has the room (Notices::hintsShown()), and LEFT's in the user guide. While
// it asks about a held line, RIGHT dumps at its second press: "RT:Again?" is
// longer than four hints hold, and UP and DOWN share one hint (conventions
// 2.4).
void MemoryViewerConsole::_setFooter() {
  if (_heldLineGate.waitsOn(0)) {
    const __FlashStringHelper* asking[] = {Hint::back(), F("UP/DN:Page"), Hint::again()};
    setButtonItemsF(asking, countOf(asking));
    return;
  }
  const __FlashStringHelper* buttons[] = {Hint::back(), F("UP:Prev"), F("DN:Next"), F("RT:Dump"),
                                          F("SEL:+1KB")};
  setButtonItemsF(buttons, Notices::hintsShown(countOf(buttons), M1Shield.getScreenWidth(), false));
}

// The region as the log names it.
const __FlashStringHelper* MemoryViewerConsole::_regionName() const {
  return (const __FlashStringHelper*)viewerNamesOf(_region).name;
}

// The dump runs here and not in the button handler: 48 KB take a quarter of
// a minute.
void MemoryViewerConsole::loop() {
  ConsoleScreen::loop();

  // An unanswered held-line question lapses: RT:Dump again.
  if (_heldLineGate.lapsed(millis())) {
    _setFooter();
    _drawFooter();
    M1Shield.display();
  }

  if (_dumpRequested) {
    _dumpRequested = false;
    _dump();
  }
}

// The whole region to the serial port as text (MemoryDump.h), whatever page
// is shown: for a report, or to compare with a known image. It only reads.
// The bus is held once, with DRAM refresh running, for as long as it takes -
// about 1.3 seconds for 4 KB - with the LED blue and the progress bar moving
// on 1 KB at a time; holding MENU stops it.
void MemoryViewerConsole::_dump() {
  const uint16_t start = MemoryViewer::regionStart(_region);
  const uint32_t end = _regionEnd();
  if (end <= start) {
    // DRAM without a size: the page says so, and the log why nothing is sent.
    logErr(TX("DRAM: DUMP SKIPPED DRAM size is not set"));
    return;
  }

  // In place of the page, while it runs.
  Paging::newPage(*this);
  setTextInk(*this);
  print(_regionName());
  print(' ');
  printRange(*this, start, (uint16_t)(end - 1));
  println();
  printPrompt(*this, TX("Sending to the serial port, 115200 baud. Hold MENU to stop."));
  showOneHint(*this, Hint::holdToStop());  // while the region is being sent

  // Taken under the viewer's own name, as its pages are. Refused, the log
  // says so as ROM Dump's does.
  const __FlashStringHelper* notice = nullptr;
  BusScope bus;
  if (!bus.acquire((const __FlashStringHelper*)viewerNamesOf(_region).who)) {
    logErr(TX("%S: DUMP SKIPPED bus not available"), _regionName());
  } else {
    StatusLed::working();  // seconds with the bus held (StatusLed.h)
    // What the lines that follow are, and where they end: a captured log is
    // cut apart at these two lines.
    logInfo(TX("%S: DUMP BEGIN range=%04X-%04X"), _regionName(), start, (uint16_t)(end - 1));
    // The bar moved on before each 1 KB (MemoryDump.h). The bus is held with
    // DRAM refresh running: a frame of the bar costs time, not memory.
    const MemoryDump dump = dumpMemoryToSerial(start, end, this);
    bus.release();
    StatusLed::off();
    setProgressValue(0);  // the page has no bar

    if (dump.stopped) {
      logWarn(TX("%S: DUMP ABORTED bytes=%lu"), _regionName(), (unsigned long)dump.bytes);
      notice = F("Dump stopped");
      waitForMenuRelease();  // the press that stopped the dump must not also leave the screen
    } else {
      logInfo(TX("%S: DUMP END bytes=%lu checksum=%04X"), _regionName(), (unsigned long)dump.bytes,
              dump.checksum);
      notice = F("Dump sent");
    }
  }

  // The page again. Without the bus it says so itself.
  _setFooter();
  _drawFooter();
  _showPage();
  if (notice != nullptr) {
    notifyF(notice);
  }
}

void MemoryViewerConsole::close() {
  closeLedOff(*this);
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
  Paging::newPage(*this);

  const uint16_t start = MemoryViewer::regionStart(_region);
  const uint32_t end = _regionEnd();
  const MemoryViewer::Layout layout = _layout();

  if (end <= start) {
    // Only DRAM can be empty: its size has not been set or detected yet.
    printWrappedIn(*this, Ink::WARN, Text::dramSizeNotSet());
    printPrompt(*this, Text::pressMenuForBack());
    return;
  }

  // One buffer for every part of a line, each printed in one piece: the
  // console redraws a buffered display on every write, so printing character
  // by character would redraw it for every character.
  char text[MemoryViewer::HEX_TEXT_SIZE];
  static_assert(MemoryViewer::HEX_TEXT_SIZE >= MemoryViewer::POSITION_TEXT_SIZE &&
                    MemoryViewer::HEX_TEXT_SIZE >= MemoryViewer::ADDRESS_TEXT_SIZE &&
                    MemoryViewer::HEX_TEXT_SIZE >= MemoryViewer::ASCII_TEXT_SIZE,
                "every part of a line fits the one buffer");

  // Where this page is, and how far the region goes.
  setTextInk(*this);
  if (!layout.compactPosition) {
    print(_regionName());
    print(' ');
  }
  MemoryViewer::formatPosition(_currentAddress, end, _pageSize(), layout.compactPosition, text);
  println(text);

  BusScope bus;
  const __FlashStringHelper* who = (const __FlashStringHelper*)viewerNamesOf(_region).who;
  if (!bus.acquire(who)) {
    printBusRefused(*this);
    printPrompt(*this, Text::pressMenuForBack());
    return;
  }

  uint8_t bytes[MemoryViewer::MAX_BYTES_PER_LINE];
  const uint8_t bytesPerLine = layout.bytesPerLine;
  const bool compact =
      VIEWER_COMPACT_LINE && MemoryViewer::compactLineFits(_getContentWidth(), layout);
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

    if (compact) {
      // In one piece and one ink: the panel shows no colours.
      setInk(*this, Ink::DATA);
      MemoryViewer::formatCompactLine(lineAddress, start, end, bytes, text);
      print(text);
    } else {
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
        setTextInk(*this);
        MemoryViewer::formatAscii(lineAddress, bytesPerLine, start, end, bytes, text);
        print(text);
      }
    }

    // No newline after the last line: it would move the cursor to the line
    // at which the console stops and asks for a button.
    if (line + 1 < lines) {
      println();
    }
  }
  bus.release();
  // The page shown, once the bus is let go: a press that turned it is seen
  // in the log (memory-viewers.scn).
  LOG_DEBUG(F("%S: viewer page %04X"), _regionName(), _currentAddress);
}

Screen* MemoryViewerConsole::actionTaken(ActionTaken action, int8_t offsetX, int8_t offsetY) {
  if (action & BUTTON_MENU) {
    switch (_region) {
      case MemoryViewer::Region::ROM:
        return makeScreen<ROMMenu>();
      case MemoryViewer::Region::VIDEO_RAM:
        return makeScreen<VideoMenu>();
      case MemoryViewer::Region::EI_RAM:
        return makeScreen<ExpansionMenu>();
      default:
        return makeScreen<DRAMMenu>();
    }
  }

  if (isJoystickRepeat(action, _joystickRepeat)) {
    return nullptr;  // a joystick held to one side steps once per interval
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

  // A KB on, a KB back, round the region (MemoryViewer.h): one page, one
  // takeover, as UP and DOWN take.
  if (action & (BUTTON_SELECT | LEFT_ANY)) {
    const uint16_t start = MemoryViewer::regionStart(_region);
    const uint32_t end = _regionEnd();
    const uint16_t to = (action & BUTTON_SELECT)
                            ? MemoryViewer::jumpForward(_currentAddress, start, end)
                            : MemoryViewer::jumpBack(_currentAddress, start, end);
    if (to != _currentAddress) {
      _currentAddress = to;
      _showPage();
    }
    return nullptr;
  }

  if (action & RIGHT_ANY) {
    oneActionPerPress();  // once: held, RIGHT would send it again
    const HeldLineGate::Press press = _heldLineGate.ask(*this, 0, false);
    if (press == HeldLineGate::Press::GO) {
      _dumpRequested = true;  // loop() sends the region
    } else if (press == HeldLineGate::Press::ASKED) {
      _setFooter();  // RT:Again?
      _drawFooter();
      M1Shield.display();
    }
    return nullptr;
  }

  return nullptr;
}
