#include "./FreeRam.h"

// avr-libc declares __heap_start as `char` (the linker symbol's address is
// what matters) and __brkval as `char*`, which is null until the first
// allocation. Declared here, not in heapTop(): in a function of the unnamed
// namespace below they would name variables of that namespace, not the
// linker's.
extern char __heap_start;
extern char* __brkval;

namespace {

const uint8_t RAM_PAINT = 0xA5;  // what the gap is filled with at the start

// The first byte above the heap, where the gap between it and the stack
// begins.
inline char* heapTop() {
  return __brkval != nullptr ? __brkval : &__heap_start;
}

}  // namespace

// The gap between the heap and the stack filled with a pattern, at the
// start, so that the report can say how close the two have come since
// (minFreeRamBytes). It stops 64 bytes below this function's own frame:
// above that the stack is in use.
void paintFreeRam() {
  char here;
  uint8_t* const to = (uint8_t*)(&here - 64);
  for (uint8_t* p = (uint8_t*)heapTop(); p < to; p++) {
    *p = RAM_PAINT;
  }
}

// The room that neither the heap nor the stack has used since
// paintFreeRam(): the longest run of the pattern that neither has written
// over. A lower bound of the least room there has been, and often well
// below it: the heap's highest point and the stack's deepest need not have
// come at the same moment. (A byte of either that happens to be the pattern
// may join a run.)
uint16_t minFreeRamBytes() {
  char here;
  uint16_t longest = 0;
  uint16_t run = 0;
  for (const uint8_t* p = (const uint8_t*)heapTop(); p < (const uint8_t*)&here; p++) {
    run = *p == RAM_PAINT ? (uint16_t)(run + 1) : 0;
    longest = run > longest ? run : longest;
  }
  return longest;
}

uint16_t freeRamBytes() {
  char top;
  return (uint16_t)(&top - heapTop());
}
