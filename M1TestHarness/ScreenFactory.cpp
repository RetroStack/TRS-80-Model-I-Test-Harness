#include "./ScreenFactory.h"

#include "./FreeRam.h"
#include "./globals.h"

namespace {

// One line, written straight to the serial port in the logger's format,
// because the logger's own formatting needs several hundred bytes of stack,
// which may not be there when an allocation has just failed. size=: what the
// screen's object needs; free=: the gap between the heap and the stack now,
// which a screen cannot take whole (the heap's blocks and the stack's next
// calls).
void reportScreenAllocationFailure(size_t size) {
  Serial.print(F("[ERR ] UI: out of memory, screen not opened size="));
  Serial.print((unsigned int)size);
  Serial.print(F(" free="));
  Serial.println(freeRamBytes());
}

}  // namespace

void* allocateScreen(size_t size) {
  void* memory = ::operator new(size, std::nothrow);
  if (memory == nullptr) {
    reportScreenAllocationFailure(size);
  }
  return memory;
}
