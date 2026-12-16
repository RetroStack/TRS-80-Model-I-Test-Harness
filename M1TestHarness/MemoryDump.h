#ifndef MEMORY_DUMP_H
#define MEMORY_DUMP_H

// A part of the Model I's memory, written to the serial port as text.
//
// Sixteen bytes to the line with the address in front, and nothing else on
// the line, so that a captured dump can be turned back into the bytes by a
// program:
//
//   0000: F3 AF C3 74 06 C3 00 40 C3 00 40 E1 E9 C3 9F 06
//
// The lines go to the serial port as they are, without the prefix of a log
// line. Whoever calls this logs what the dump is, before and after it.

#include <Arduino.h>

struct MemoryDump {
  uint32_t bytes;     // how many were written
  uint16_t checksum;  // their sum, modulo 65536: for a ROM, what ROM detection shows
  bool stopped;       // MENU was held: the dump ended before its region did
};

class ContentScreen;

// Writes the addresses from `start` up to, not including, `end`. The caller
// holds the Model I's bus. MENU is looked at before every line; while it is
// held nothing more is written.
//
// With a `bar`, its progress bar is moved on before each 1 KB of the region
// (MemoryViewer::dumpPieceStarts()): a viewer's 48 KB take a quarter of a
// minute. The lines are the same with it and without.
//
// 115200 baud are about 200 lines in a second: 4 KB take 1.3 seconds.
MemoryDump dumpMemoryToSerial(uint16_t start, uint32_t end, ContentScreen* bar = nullptr);

#endif  // MEMORY_DUMP_H
