#include "./AboutConsole.h"

#include <Arduino.h>

#include "../../ScreenFactory.h"
#include "../../globals.h"
#include "../MainMenu.h"

namespace {

// The processor's SRAM, from its own header: 8192 bytes on the ATmega2560.
constexpr uint16_t MEGA_SRAM_BYTES = RAMEND - RAMSTART + 1;

}  // namespace

AboutConsole::AboutConsole() : ConsoleScreen() {
  setTitleF(F("About"));

}

void AboutConsole::_executeOnce() {
  // Display information about the test harness
  println(F("TRS-80 Model 1 Test Harness"));
  print(F("Version: "));
  // VERSION lives in PROGMEM. Passing it to Print::println(const char*)
  // dereferences the flash offset as a RAM address and prints garbage.
  println(reinterpret_cast<const __FlashStringHelper *>(GlobalsClass::VERSION));
  println();
  println(F("Developed by:"));
  println(F(" Ven Reddy, Marcel Erz (RetroStack)"));
  println();
  println(F("Repository: github.com/RetroStack"));
  println();

  // Display memory usage
  println();
  println(F("Memory:"));
  int freeMem = _freeMemory();
  print(F(" Free RAM: "));
  print(freeMem);
  println(F(" bytes"));

  int usedMem = MEGA_SRAM_BYTES - freeMem;
  print(F(" Used RAM: "));
  print(usedMem);
  println(F(" bytes"));

  float percentUsed = (float)usedMem / MEGA_SRAM_BYTES * 100.0;
  print(F(" RAM Usage: "));
  print(percentUsed, 1);
  println(F("%"));

  println();
  println(F("Press any key to return..."));
}

int AboutConsole::_freeMemory() {
  // Gap between the top of the heap and the current stack pointer.
  // avr-libc declares __heap_start as `char` (the linker symbol's address is
  // what matters) and __brkval as `char *`; declaring __heap_start as
  // `char *` here read the first bytes of the heap as a pointer instead of
  // taking its address.
  char top;
  extern char __heap_start;
  extern char *__brkval;

  return &top - (__brkval ? __brkval : &__heap_start);
}

Screen *AboutConsole::actionTaken(ActionTaken action, int8_t offsetX, int8_t offsetY) {
  if (action & BUTTON_ANY) {
    return makeScreen<MainMenu>();
  }

  return nullptr;
}
