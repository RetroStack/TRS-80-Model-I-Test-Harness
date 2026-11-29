#ifndef FLASH_DATA_H
#define FLASH_DATA_H

// Access to tables kept in flash, for headers that the host tests compile
// too.
//
// On the Mega a table marked PROGMEM stays in flash and is read with the
// pgm_read and _P functions; without the mark it would be copied into RAM
// at start-up. The host has one memory, so there the mark is empty and the
// functions read plain memory.
//
// PROGMEM data has to lie in the first 64 KB of flash, since those
// functions take a 16-bit address (scripts/size_check.sh). A table too big
// for that room is marked FAR_FLASH instead: it goes after the code, and is
// read with the _far and _PF functions from the 32-bit address
// pgm_get_far_address() gives (a uint_farptr_t).

#ifdef __AVR__

#include <avr/pgmspace.h>

// .fini7: the linker puts it inside .text, after all the code (avr6.x).
// What is there would run after main() returned, which it never does.
#define FAR_FLASH __attribute__((section(".fini7")))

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

inline uint16_t pgm_read_word(const void* address) {
  uint16_t value;
  memcpy(&value, address, sizeof(value));
  return value;
}

inline uint32_t pgm_read_dword(const void* address) {
  uint32_t value;
  memcpy(&value, address, sizeof(value));
  return value;
}

inline float pgm_read_float(const void* address) {
  float value;
  memcpy(&value, address, sizeof(value));
  return value;
}

inline const void* pgm_read_ptr(const void* address) {
  const void* value;
  memcpy(&value, address, sizeof(value));
  return value;
}

#define FAR_FLASH

typedef uintptr_t uint_farptr_t;

#define pgm_get_far_address(var) ((uint_farptr_t)(var))

inline uint8_t pgm_read_byte_far(uint_farptr_t address) {
  return *(const uint8_t*)address;
}

inline void* memcpy_PF(void* to, uint_farptr_t from, size_t size) {
  return memcpy(to, (const void*)from, size);
}

#endif  // __AVR__

#endif  // FLASH_DATA_H
