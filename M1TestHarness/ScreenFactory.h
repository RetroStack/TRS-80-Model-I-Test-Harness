#ifndef SCREEN_FACTORY_H
#define SCREEN_FACTORY_H

// makeScreen<T>(): the only way this sketch creates a screen.
//
// On AVR a plain `new` that runs out of memory does not throw and does not
// stop: it returns null and the constructor then runs on address 0. That is
// the register file and, a few bytes up, the I/O registers - the ports that
// drive the Model I bus. The nothrow form is the one the compiler checks: on
// a failed allocation the constructor is skipped and the result is null.
//
// A null result is safe to hand back to the library. A menu or actionTaken()
// that returns null simply stays on the current screen. So when memory runs
// out, a screen does not open and one line is logged, with the size the
// screen asked for and the room there was.
//
// Where opening a screen comes with a side effect (stopping the signal
// controller, switching the LED off), create the screen first and apply the
// side effect only if that worked.

#include <Arduino.h>

#include <new>

// One line on the serial port, written without the logger: its formatting
// needs several hundred bytes of stack, which is the wrong thing to ask for
// at the moment memory has run out. Defined in ScreenFactory.cpp.
void reportScreenAllocationFailure(size_t size);

// `size` bytes from the nothrow `new`, or - with that line on the serial
// port - null. One function for every kind of screen: the template below
// only constructs. Defined in ScreenFactory.cpp.
void* allocateScreen(size_t size);

template <typename T, typename... Args>
T* makeScreen(Args&&... args) {
  void* memory = allocateScreen(sizeof(T));
  return memory != nullptr ? new (memory) T(static_cast<Args&&>(args)...) : nullptr;
}

#endif  // SCREEN_FACTORY_H
