#ifndef SYSTEM_REPORT_H
#define SYSTEM_REPORT_H

#include <avr/io.h>
#include <stdint.h>

// Writes what a support request needs to the serial log, between a
// "Report: BEGIN" and a "Report: END" line: the firmware, how it was built,
// the display, what is set, and what the tests said when they last ran.
// Nothing is read from the Model I for it. About sends it on RIGHT.
// Defined in SystemReport.cpp.
void logSystemReport();

// Whether this start was not a reset - a jump to address 0, a program that
// ran away - and whether the bus was held when it came: what
// releaseBusAtStart() (M1TestHarness.ino) read before it let the bus go,
// kept in GPIOR0, which nothing else writes and only a reset clears. No byte
// of static RAM.
const uint8_t STARTED_WITHOUT_RESET = 1;
const uint8_t BUS_HELD_AT_START = 2;
inline bool startedWithoutReset() {
  return (GPIOR0 & STARTED_WITHOUT_RESET) != 0;
}
inline bool busHeldAtStart() {
  return (GPIOR0 & BUS_HELD_AT_START) != 0;
}

#endif  // SYSTEM_REPORT_H
