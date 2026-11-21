#ifndef FLASH_DATA_H
#define FLASH_DATA_H

// Access to tables kept in flash, for headers that the host tests compile
// too.
//
// On the Mega a table marked PROGMEM stays in flash and is read with the
// pgm_read and _P functions; without the mark it would be copied into RAM
// at start-up. The host has one memory, so there the mark is empty and the
// functions read plain memory.

#ifdef __AVR__

#include <avr/pgmspace.h>

#else

#include <stdint.h>
#include <string.h>

#ifndef PROGMEM
#define PROGMEM
#endif

inline uint8_t pgm_read_byte(const void* address) {
  return *(const uint8_t*)address;
}

inline char* strcpy_P(char* to, const char* from) {
  return strcpy(to, from);
}

inline char* strncpy_P(char* to, const char* from, size_t size) {
  return strncpy(to, from, size);
}

inline void* memcpy_P(void* to, const void* from, size_t size) {
  return memcpy(to, from, size);
}

#endif  // __AVR__

#endif  // FLASH_DATA_H
