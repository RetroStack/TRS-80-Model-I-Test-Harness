#include "./ROMDetectionConsole.h"

#include <Arduino.h>

#include "../../BusScope.h"
#include "../../ConsoleStyle.h"
#include "../../CountOf.h"
#include "../../ScreenFactory.h"
#include "../../StatusLed.h"
#include "../../globals.h"
#include "./ROMMenu.h"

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

  // Step 1: Read ROM A checksum
  setProgressValue(10);
  setInk(*this, Ink::STEP);
  print(F("Reading ROM A..."));
  uint16_t a = Globals.rom.getChecksum(0);
  println(F(" done"));

  // Step 2: Read ROM B checksum
  setProgressValue(30);
  setInk(*this, Ink::STEP);
  print(F("Reading ROM B..."));
  uint16_t b = Globals.rom.getChecksum(1);
  println(F(" done"));

  // Step 3: Read ROM C checksum
  setProgressValue(50);
  setInk(*this, Ink::STEP);
  print(F("Reading ROM C..."));
  uint16_t c = Globals.rom.getChecksum(2);
  println(F(" done"));

  // Step 4: Read ROM D checksum
  setProgressValue(70);
  setInk(*this, Ink::STEP);
  print(F("Reading ROM D..."));
  uint16_t d = Globals.rom.getChecksum(3);
  println(F(" done"));

  println();

  // Display checksums
  setInk(*this, Ink::TEXT);
  print(F("Checksum ROM A: "));
  setInk(*this, Ink::DATA);
  println(a, HEX);

  setInk(*this, Ink::TEXT);
  print(F("Checksum ROM B: "));
  setInk(*this, Ink::DATA);
  println(b, HEX);

  setInk(*this, Ink::TEXT);
  print(F("Checksum ROM C: "));
  setInk(*this, Ink::DATA);
  println(c, HEX);

  setInk(*this, Ink::TEXT);
  print(F("Checksum ROM D: "));
  setInk(*this, Ink::DATA);
  println(d, HEX);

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
