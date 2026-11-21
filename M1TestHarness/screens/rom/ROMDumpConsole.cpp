#include "./ROMDumpConsole.h"

#include <Arduino.h>
#include <M1Shield.h>

#include "../../BusScope.h"
#include "../../Buttons.h"
#include "../../ConsoleStyle.h"
#include "../../CountOf.h"
#include "../../MemoryDump.h"
#include "../../ScreenFactory.h"
#include "../../Texts.h"
#include "../../globals.h"
#include "./ROMMenu.h"

namespace {

const uint8_t ROM_DUMP_SOCKETS = 4;  // A, B, C and D

}  // namespace

ROMDumpConsole::ROMDumpConsole() : ConsoleScreen() {
  setTitleF(F("ROM Dump"));

  // The dump starts with the screen, and MENU is looked at between its lines.
  const __FlashStringHelper* buttons[] = {F("Hold M:Stop")};
  setButtonItemsF(buttons, countOf(buttons));
}

Screen* ROMDumpConsole::actionTaken(ActionTaken action, int8_t offsetX, int8_t offsetY) {
  if (action & BUTTON_MENU) {
    return makeScreen<ROMMenu>();
  }
  return nullptr;
}

void ROMDumpConsole::_showFooter(const __FlashStringHelper* hint) {
  const __FlashStringHelper* buttons[] = {hint};
  setButtonItemsF(buttons, countOf(buttons));
  _drawFooter();
  M1Shield.display();
}

void ROMDumpConsole::_executeOnce() {
  cls();
  setProgressValue(0);
  setInk(*this, Ink::TEXT);
  printWrapped(*this, F("Sends the four ROM areas to the serial port as text, at 115200 baud: "
                        "13 KB, about five seconds."));
  println();

  BusScope bus;
  if (!bus.acquire(F("ROM dump"))) {
    setInk(*this, Ink::FAIL);
    println(busRefusedText());
    Globals.logger.errF(F("ROM: DUMP SKIPPED bus not available"));
    setInk(*this, Ink::TEXT);
    println();
    printWrapped(*this, Text::pressMenuForBack());
    _showFooter(Hint::back());
    return;
  }

  // Nothing waits for a button while the bus is held.
  const ConsolePagingMode pagingAtEntry = getPagingMode();
  setPagingMode(PAGING_AUTO_CLEAR);

  uint32_t sent = 0;
  bool stopped = false;
  for (uint8_t socket = 0; socket < ROM_DUMP_SOCKETS && !stopped; socket++) {
    setProgressValue((uint8_t)(socket * (100 / ROM_DUMP_SOCKETS)));
    const char letter = (char)('A' + socket);
    const uint16_t start = Globals.rom.getROMStartAddress(socket);
    const uint32_t end = (uint32_t)start + Globals.rom.getROMLength(socket);

    setInk(*this, Ink::TEXT);
    print(F("ROM "));
    print(letter);
    print(' ');
    printHex(*this, start, 4);
    print('-');
    printHex(*this, (uint16_t)(end - 1), 4);
    print(F("..."));

    // What the lines that follow are, and where they end: a captured log is
    // cut apart at these two lines.
    Globals.logger.infoF(F("ROM: DUMP BEGIN rom=%c range=%04X-%04X"), letter, start,
                         (uint16_t)(end - 1));
    const MemoryDump dump = dumpMemoryToSerial(start, end);
    sent += dump.bytes;

    if (dump.stopped) {
      stopped = true;
      setInk(*this, Ink::WARN);
      println(F(" stopped"));
      Globals.logger.warnF(F("ROM: DUMP ABORTED rom=%c bytes=%lu"), letter,
                           (unsigned long)dump.bytes);
    } else {
      setInk(*this, Ink::DATA);
      print(F(" 0x"));
      printHex(*this, dump.checksum, 4);
      println();
      Globals.logger.infoF(F("ROM: DUMP END rom=%c bytes=%lu checksum=%04X"), letter,
                           (unsigned long)dump.bytes, dump.checksum);
    }
  }

  bus.release();
  setPagingMode(pagingAtEntry);
  setProgressValue(100);

  println();
  setInk(*this, Ink::TEXT);
  print(F("Sent "));
  print(sent);
  println(F(" bytes."));
  if (!stopped) {
    printWrapped(*this, F("The value after each range is the sum of its bytes, as ROM Detection "
                          "shows it."));
  }
  println();
  printWrapped(*this, Text::pressMenuForBack());
  _showFooter(Hint::back());

  if (stopped) {
    waitForMenuRelease();  // the press that stopped the dump must not also leave the screen
  }
}
