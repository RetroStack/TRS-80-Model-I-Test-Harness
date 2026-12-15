#ifndef FREE_RAM_H
#define FREE_RAM_H

// How much RAM is free between the heap and the stack: for the boot line,
// About, the report and a screen that could not be opened. Defined in
// FreeRam.cpp.

#include <stdint.h>

// Fills the gap between the heap and the stack with a pattern, so that
// minFreeRamBytes() can say how close the two have come since. Once, first
// thing in setup(): the low-water mark counts from there.
void paintFreeRam();

// The least free there has been since paintFreeRam(), as far as its pattern
// can tell (FreeRam.cpp): the report's minFree=.
uint16_t minFreeRamBytes();

// The RAM that is free right now: the gap between the top of the heap and the
// stack. Memory that was freed below the top of the heap is not in it, so
// this is the least that is free, and the figure that matters: it is what a
// deeper call or a larger screen has left.
uint16_t freeRamBytes();

#endif  // FREE_RAM_H
