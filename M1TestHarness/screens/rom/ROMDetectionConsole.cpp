#include "./ROMDetectionConsole.h"

#include <Arduino.h>

#include "../../BusScope.h"
#include "../../ConsoleStyle.h"
#include "../../CountOf.h"
#include "../../ScreenFactory.h"
#include "../../StatusLed.h"
#include "../../globals.h"
#include "./ROMMenu.h"

namespace {

const uint8_t ROM_SOCKETS = 4;  // A, B, C and D

}  // namespace

ROMDetectionConsole::ROMDetectionConsole() : ConsoleScreen() {
  setTitleF(F("ROM Detection"));

  // Set button labels
  const __FlashStringHelper *buttons[] = {F("M:Back")};
  setButtonItemsF(buttons, countOf(buttons));

}

void ROMDetectionConsole::_executeOnce() {
  cls();
  setInk(*this, Ink::TEXT);
  println(F("=== ROM DETECTION CONSOLE ==="));
  println();
  println(F("Analyzing ROM contents..."));
  println();

  // Initialize progress and LED
  setProgressValue(0);
  BusScope bus;
  if (!bus.acquire(F("ROM detection"))) {
    setInk(*this, Ink::FAIL);
    println(busRefusedText());
    return;
  }
  StatusLed::working();

  // The checksum of each of the four ROM sockets, A to D.
  uint16_t checksums[ROM_SOCKETS];
  for (uint8_t socket = 0; socket < ROM_SOCKETS; socket++) {
    setProgressValue((uint8_t)(10 + 20 * socket));
    setInk(*this, Ink::STEP);
    print(F("Reading ROM "));
    print((char)('A' + socket));
    print(F("..."));
    checksums[socket] = Globals.rom.getChecksum(socket);
    println(F(" done"));
  }
  println();

  for (uint8_t socket = 0; socket < ROM_SOCKETS; socket++) {
    setInk(*this, Ink::TEXT);
    print(F("Checksum ROM "));
    print((char)('A' + socket));
    print(F(": "));
    setInk(*this, Ink::DATA);
    println(checksums[socket], HEX);
  }

  // Step 5: ROM identification
  setProgressValue(85);
  setInk(*this, Ink::STEP);
  print(F("Identifying ROM type..."));
  const __FlashStringHelper *romType = Globals.rom.identifyROM();
  println(F(" done"));

  bus.release();

  print(F("ROM Type: "));
  if (romType != nullptr) {
    setInk(*this, Ink::PASS);
    println(romType);
  } else {
    setInk(*this, Ink::FAIL);
    println(F("Unknown"));
  }
  setProgressValue(100);
  StatusLed::show(outcomeOf(romType == nullptr));  // an unknown ROM is shown as a failure

  println();
  setInk(*this, Ink::MAGENTA);
  println(F("Detection complete!"));
}

void ROMDetectionConsole::close() {
  StatusLed::off();
  ConsoleScreen::close();
}

Screen *ROMDetectionConsole::actionTaken(ActionTaken action, int8_t offsetX, int8_t offsetY) {
  if (action & BUTTON_MENU) {
    return makeScreen<ROMMenu>();
  }

  return nullptr;
}
