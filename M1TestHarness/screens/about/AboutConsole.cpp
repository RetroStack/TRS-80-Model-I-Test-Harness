#include "./AboutConsole.h"

#include <Arduino.h>
#include <M1Shield.h>
#include <Model1.h>

#include "../../Buttons.h"
#include "../../ConsoleFit.h"
#include "../../CountOf.h"
#include "../../ScreenFactory.h"
#include "../../Texts.h"
#include "../../globals.h"
#include "../MainMenu.h"

namespace {

// The processor's SRAM, from its own header: 8192 bytes on the ATmega2560.
constexpr uint16_t MEGA_SRAM_BYTES = RAMEND - RAMSTART + 1;

}  // namespace

AboutConsole::AboutConsole() : ConsoleScreen() {
  setTitleF(ScreenName::about());

  // RIGHT sends the report; every other button leaves this screen, not only
  // MENU.
  const __FlashStringHelper* buttons[] = {Hint::back(), F("RT:Report")};
  setButtonItemsF(buttons, countOf(buttons));
}

void AboutConsole::_executeOnce() {
  // Read, not watched: a full page waits for a button.
  setPagingMode(PAGING_WAIT_BUTTON);
  // Display information about the test harness
  printWrapped(*this, Text::productName());
  print(F("Version: "));
  // VERSION lives in PROGMEM. Passing it to Print::println(const char*)
  // dereferences the flash offset as a RAM address and prints garbage.
  print(reinterpret_cast<const __FlashStringHelper*>(GlobalsClass::VERSION));
  print(F(" (build "));
  print(reinterpret_cast<const __FlashStringHelper*>(GlobalsClass::BUILD_ID));
  println(')');
  print(F("Library: "));
  print(Model1.getVersionMajor());
  print('.');
  print(Model1.getVersionMinor());
  print('.');
  println(Model1.getVersionRevision());
  println();
  println(F("Developed by:"));
  println(F(" Ven Reddy, Marcel Erz (RetroStack)"));
  println();
  println(F("Repository:"));
  print(' ');
  println(Text::repositoryHost());
  print(' ');
  println(Text::repositoryName());
  println();

  // What a support request needs to say about this unit. The display's
  // driver tells the images apart; its size joins it where there is room.
  const char* displayName = M1Shield.getDisplayProvider().name();
  char size[12];
  snprintf_P(size, sizeof(size), PSTR("%ux%u"), M1Shield.getScreenWidth(),
             M1Shield.getScreenHeight());
  print(F("Display: "));
  print(displayName);
  if (ConsoleFit::displaySizeFits(ConsoleFit::columns(M1Shield.getScreenWidth()),
                                  (uint8_t)strlen(displayName), (uint8_t)strlen(size))) {
    print(F(" ("));
    print(size);
    print(')');
  }
  println();
  print(F("Board: "));
  print(Globals.getBoardRevisionString());
  print(F("   DRAM: "));
  if (Globals.getDRAMSizeKB() == 0) {
    println(F("not set"));
  } else {
    print(Globals.getDRAMSizeKB());
    println(F("KB"));
  }
  println();

  // The gap between the top of the heap and the stack, now. Blocks that were
  // freed below the top of the heap count as used, so "used" is an upper
  // bound.
  println(F("Memory:"));
  const uint16_t freeMem = freeRamBytes();
  print(F(" Free, heap to stack: "));
  print(freeMem);
  println(F(" bytes"));

  const uint16_t usedMem = MEGA_SRAM_BYTES - freeMem;
  print(F(" Used, at most: "));
  print(usedMem);
  println(F(" bytes"));

  float percentUsed = (float)usedMem / MEGA_SRAM_BYTES * 100.0;
  print(F(" Usage, at most: "));
  print(percentUsed, 1);
  println(F("%"));

  // In place of an empty line and the one-line prompt: the page is as long
  // as it was.
  printWrapped(*this, F("RIGHT: report to the serial port. Any other button: main menu."));
}

Screen* AboutConsole::actionTaken(ActionTaken action, int8_t offsetX, int8_t offsetY) {
  if (isJoystickRepeat(action, _joystickRepeat)) {
    return nullptr;  // a joystick held to one side sends the report once per interval
  }
  if (action & RIGHT_ANY) {
    // Everything on this page and what the tests said, as text that can be
    // pasted into a support request.
    logSystemReport();
    if (isSmallDisplay()) {
      println(F("Report sent."));  // a notification is not drawn there
    } else {
      notifyF(F("Report sent"));
    }
    return nullptr;
  }
  if (action & BUTTON_ANY) {
    return makeScreen<MainMenu>();
  }

  return nullptr;
}
