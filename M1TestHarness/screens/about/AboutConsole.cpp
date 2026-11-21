#include "./AboutConsole.h"

#include <Arduino.h>
#include <M1Shield.h>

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
  setTitleF(F("About"));

  // Every button leaves this screen, not only MENU.
  const __FlashStringHelper* buttons[] = {F("Any:Back")};
  setButtonItemsF(buttons, countOf(buttons));
}

void AboutConsole::_executeOnce() {
  // Display information about the test harness
  println(Text::productName());
  print(F("Version: "));
  // VERSION lives in PROGMEM. Passing it to Print::println(const char*)
  // dereferences the flash offset as a RAM address and prints garbage.
  println(reinterpret_cast<const __FlashStringHelper*>(GlobalsClass::VERSION));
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

  // What a support request needs to say about this unit.
  print(F("Display: "));
  print(M1Shield.getScreenWidth());
  print('x');
  println(M1Shield.getScreenHeight());
  print(F("Board: "));
  print(Globals.getBoardRevisionString());
  print(F("   DRAM: "));
  print(Globals.getDRAMSizeKB());
  println(F("KB"));
  println();

  // The gap between the top of the heap and the stack, now. Blocks that were
  // freed below the top of the heap count as used, so "used" is an upper
  // bound.
  println(F("Memory:"));
  int freeMem = _freeMemory();
  print(F(" Free, heap to stack: "));
  print(freeMem);
  println(F(" bytes"));

  int usedMem = MEGA_SRAM_BYTES - freeMem;
  print(F(" Used, at most: "));
  print(usedMem);
  println(F(" bytes"));

  float percentUsed = (float)usedMem / MEGA_SRAM_BYTES * 100.0;
  print(F(" Usage, at most: "));
  print(percentUsed, 1);
  println(F("%"));

  println();
  println(Text::pressForMainMenu());
}

int AboutConsole::_freeMemory() {
  // Gap between the top of the heap and the current stack pointer.
  // avr-libc declares __heap_start as `char` (the linker symbol's address is
  // what matters) and __brkval as `char *`; declaring __heap_start as
  // `char *` here read the first bytes of the heap as a pointer instead of
  // taking its address.
  char top;
  extern char __heap_start;
  extern char* __brkval;

  return &top - (__brkval ? __brkval : &__heap_start);
}

Screen* AboutConsole::actionTaken(ActionTaken action, int8_t offsetX, int8_t offsetY) {
  if (action & BUTTON_ANY) {
    return makeScreen<MainMenu>();
  }

  return nullptr;
}
