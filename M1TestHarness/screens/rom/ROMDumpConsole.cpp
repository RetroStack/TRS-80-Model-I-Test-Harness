#include "./ROMDumpConsole.h"

#include <Arduino.h>

#include "../../BusScope.h"
#include "../../Buttons.h"
#include "../../ConsoleAccess.h"
#include "../../ConsoleFit.h"
#include "../../ConsoleStyle.h"
#include "../../CountOf.h"
#include "../../MemoryDump.h"
#include "../../ScreenFactory.h"
#include "../../StatusLed.h"
#include "../../Texts.h"
#include "../../globals.h"
#include "../../memory_map.h"
#include "./ROMMenu.h"

ROMDumpConsole::ROMDumpConsole() : ConsoleScreen() {
  setTitleF(ScreenName::romDump());

  // The dump starts with the screen, and MENU is looked at between its lines.
  const __FlashStringHelper* buttons[] = {Hint::holdToStop()};
  setButtonItemsF(buttons, countOf(buttons));
}

Screen* ROMDumpConsole::actionTaken(ActionTaken action, int8_t offsetX, int8_t offsetY) {
  if (action & BUTTON_MENU) {
    return makeScreen<ROMMenu>();
  }
  return nullptr;
}

void ROMDumpConsole::close() {
  closeLedOff(*this);
}

void ROMDumpConsole::_executeOnce() {
  Paging::newPage(*this);
  setProgressValue(0);
  // Five lines on 21 columns, as before the way to stop it was added: a sixth
  // would wait for a button before the dump.
  printWrappedIn(*this, Ink::TEXT,
                 TX("Sends the four ROM areas to the serial port, 115200 baud: 13KB, "
                    "about 5 s. Hold MENU to stop."));
  println();

  BusScope bus;
  if (!bus.acquire(F("ROM dump"))) {
    printBusRefused(*this);
    logErr(TX("ROM: DUMP SKIPPED bus not available"));
    println();
    printPrompt(*this, Text::pressMenuForBack());
    showOneHint(*this, Hint::back());
    return;
  }

  // Blue while the bus is held (StatusLed.h), and on a panel without a footer
  // the way to stop it in the title.
  StatusLed::working();
  cueInTitle(*this, Hint::holdToStop());
  // Nothing waits for a button while the bus is held.
  setAutoClearPaging(*this);

  // "ROM A 0000-0FFF... 0xAE5D" where it fits; on a 128x64 panel "ROM A...
  // AE5D", one line, whose range ROM Detection shows - the long line broke
  // inside the sum there, two lines an area (ConsoleFit::romDumpLineFits()).
  const uint8_t columns = consoleColumns();
  const bool range = ConsoleFit::romDumpLineFits(columns);
  const bool prefixed = ConsoleFit::romSumPrefixed(columns);

  uint32_t sent = 0;
  bool stopped = false;
  for (uint8_t socket = 0; socket < MemoryMap::ROM_SOCKETS && !stopped; socket++) {
    setProgressValue((uint8_t)(socket * (100 / MemoryMap::ROM_SOCKETS)));
    const char letter = (char)('A' + socket);
    const uint16_t start = Globals.rom.getROMStartAddress(socket);
    const uint32_t end = (uint32_t)start + Globals.rom.getROMLength(socket);

    setTextInk(*this);
    printRomSocket(*this, socket, start, (uint16_t)(end - 1), range);
    print(F("..."));

    // What the lines that follow are, and where they end: a captured log is
    // cut apart at these two lines.
    logInfo(TX("ROM: DUMP BEGIN rom=%c range=%04X-%04X"), letter, start, (uint16_t)(end - 1));
    const MemoryDump dump = dumpMemoryToSerial(start, end);
    sent += dump.bytes;

    if (dump.stopped) {
      stopped = true;
      printLineIn(*this, Ink::WARN, TX(" stopped"));
      logWarn(TX("ROM: DUMP ABORTED rom=%c bytes=%lu"), letter, (unsigned long)dump.bytes);
    } else {
      setInk(*this, Ink::DATA);
      print(' ');
      printRomSum(*this, dump.checksum, prefixed);
      println();
      logInfo(TX("ROM: DUMP END rom=%c bytes=%lu checksum=%04X"), letter, (unsigned long)dump.bytes,
              dump.checksum);
    }
  }

  bus.release();
  StatusLed::off();  // no verdict: nothing to report
  cueInTitle(*this, ScreenName::romDump());
  // What was sent is read, not watched: a full page waits for a button.
  setPagingMode(PAGING_WAIT_BUTTON);
  setProgressValue(100);

  println();
  setTextInk(*this);
  printText(*this, TX("Sent "));
  print(sent);
  printLine(*this, TX(" bytes."));
  if (!stopped) {
    printWrapped(*this, TX("The value after each ROM is the sum of its bytes, as ROM Detection "
                           "shows it."));
  }
  println();
  printPrompt(*this, Text::pressMenuForBack());
  showOneHint(*this, Hint::back());

  if (stopped) {
    waitForMenuRelease();  // the press that stopped the dump must not also leave the screen
  }
}
