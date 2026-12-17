#ifndef PACKED_TEXT_H
#define PACKED_TEXT_H

// Texts stored packed, and read back a character at a time as they are
// printed.
//
// TX("Bus Check: RESULT PASS") stands where F("...") stood. The text itself
// is not stored where it is written: scripts/texts/gen_texts.py collects
// every TX() of M1TestHarness and writes them, packed, into PackedTexts.h and
// PackedTexts.cpp. TX() finds its text there by a hash of the literal, which
// the compiler works out; a text that is not there - new, or changed since
// the generator last ran - does not compile.
//
// Packed is byte pairs and phrases. A byte is a character, a pair, the 0
// that ends the text, or PHRASE before the number of a phrase. The pairs are
// the bytes 128 to 255 and the control characters but '\n', which no text
// holds: each two bytes, characters or pairs themselves (PAIRS). A phrase,
// numbered 1 to PHRASE_LIMIT, is a run of characters and pairs that several
// texts share (PHRASES); it holds no other phrase. Both are the ones that
// save the most over the texts of the firmware, worked out once and kept
// (scripts/texts/pairs.txt and phrases.txt), so that a text that changes
// changes only its own bytes. A text takes about half its length, and the
// same text written twice is stored once.
//
// What a packed text cannot be: an argument for %S (vsnprintf reads that from
// flash as it is), or a text handed to the library, which reads it itself.
// Those stay F().
//
// No Arduino dependency: test/test_packed_text unpacks every text.

#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

#include "./FlashData.h"

// A packed text in flash. A pointer to a type that is never defined, so that
// it cannot be passed where a flash string is expected.
struct PackedTextTag;
typedef const PackedTextTag* PackedText;

namespace PackedTexts {

// The pairs, two bytes each, by slot: a control character is its own slot,
// a byte from 128 on is slot byte - 96 (PackedTexts.cpp, generated). Slots 0
// and '\n' are not pairs.
const uint8_t SLOTS = 160;
extern const uint8_t PAIRS[SLOTS * 2] PROGMEM;

inline bool isPair(uint8_t code) {
  return code >= 0x80 || (code < 0x20 && code != '\n');
}

inline uint8_t slotOf(uint8_t code) {
  return code >= 0x80 ? (uint8_t)(code - 0x60) : code;
}

// How many bytes a reader keeps for later, at most: the generator chooses no
// pair that nests deeper.
const uint8_t DEPTH = 3;

// The byte before a phrase's number: neither a character a text may hold nor
// a pair. PHRASES holds the phrases one after another, with nothing between
// them: a phrase ends where the next begins. Where phrase `number` begins is
// phraseAt(number), from 1 to one past the last, which is where the last
// ends: the low byte of each in PHRASE_LOW (number 1 first), and the high
// byte the count of PHRASE_PAGES - the first number of each 256 bytes from
// the second on, then PHRASE_PAGES_END - that are `number` or below
// (PackedTexts.cpp, generated). Numbers 1 to PHRASE_LIMIT: one past the last
// stays below the end.
const uint8_t PHRASE = 0x7F;
const uint8_t PHRASE_PAGES_END = 0xFF;
const uint8_t PHRASE_LIMIT = PHRASE_PAGES_END - 2;
extern const uint8_t PHRASES[] PROGMEM;
extern const uint8_t PHRASE_LOW[] PROGMEM;
extern const uint8_t PHRASE_PAGES[] PROGMEM;

inline const uint8_t* phraseAt(uint8_t number) {
  uint8_t high = 0;
  while (number >= pgm_read_byte(&PHRASE_PAGES[high])) {
    high++;
  }
  return &PHRASES[(uint16_t)((uint16_t)high << 8 | pgm_read_byte(&PHRASE_LOW[number - 1]))];
}

// The hash of a literal: the bytes as the digits of a number to the base
// HASH_BASE, modulo 2^32, plus the length times HASH_LENGTH. Worked out on
// halves of the text, so that the compiler's recursion is as deep as the
// logarithm of the length; gen_texts.py works out the same.
const uint32_t HASH_BASE = 0x01000193u;
const uint32_t HASH_LENGTH = 0x9E3779B9u;

constexpr uint32_t power(size_t exponent) {
  return exponent == 0   ? 1u
         : exponent == 1 ? HASH_BASE
                         : power(exponent / 2) * power(exponent - exponent / 2);
}

constexpr uint32_t hashOf(const char* text, size_t from, size_t to) {
  return to - from == 0 ? 0u
         : to - from == 1
             ? (uint32_t)(uint8_t)text[from]
             : hashOf(text, from, from + (to - from) / 2) * power(to - from - (to - from) / 2) +
                   hashOf(text, from + (to - from) / 2, to);
}

template <size_t N>
constexpr uint32_t textHash(const char (&text)[N]) {
  return hashOf(text, 0, N - 1) + (uint32_t)(N - 1) * HASH_LENGTH;
}

// Of<hash>::text(): the packed text of a hash, specialised for every text in
// PackedTexts.h. "Incomplete type PackedTexts::Of<...>" means a TX() text
// that is not in there: run python3 -B scripts/texts/gen_texts.py.
template <uint32_t HASH>
struct Of;

}  // namespace PackedTexts

#define TX(literal) (::PackedTexts::Of<::PackedTexts::textHash(literal)>::text())

// Reads a packed text forward, a character at a time.
class TextReader {
 public:
  explicit TextReader(PackedText text)
      : _at(reinterpret_cast<const uint8_t*>(text)), _resume(nullptr), _end(nullptr), _depth(0) {}

  // The next character; '\0' at the end, and again after it. Not inlined:
  // one copy for every reader.
  __attribute__((noinline)) char next() {
    uint8_t code;
    if (_depth != 0) {
      code = _kept[--_depth];
    } else {
      const uint8_t* at = _at;
      for (;;) {
        if (at == _end) {  // the end of a phrase
          at = _resume;
          _end = nullptr;
        }
        code = pgm_read_byte(at);
        if (code != PackedTexts::PHRASE) {
          break;
        }
        const uint8_t number = pgm_read_byte(at + 1);
        _resume = at + 2;  // after the phrase's number
        at = PackedTexts::phraseAt(number);
        _end = PackedTexts::phraseAt((uint8_t)(number + 1));
      }
      if (code == 0) {
        _at = at;
        return '\0';
      }
      _at = at + 1;
    }
    while (PackedTexts::isPair(code)) {
      const uint8_t* pair = &PackedTexts::PAIRS[(uint16_t)PackedTexts::slotOf(code) * 2];
      _kept[_depth++] = pgm_read_byte(pair + 1);
      code = pgm_read_byte(pair);
    }
    return (char)code;
  }

 private:
  const uint8_t* _at;
  const uint8_t* _resume;             // in a phrase: where the text goes on after it
  const uint8_t* _end;                // in a phrase: where it ends; else null
  uint8_t _kept[PackedTexts::DEPTH];  // the second bytes of pairs, for later
  uint8_t _depth;
};

// A packed text into `out`, cut to `size` - 1 characters and ended. Host
// tests only.
inline void unpackText(PackedText text, char* out, size_t size) {
  TextReader reader(text);
  size_t length = 0;
  char c = reader.next();
  while (length + 1 < size && c != '\0') {
    out[length++] = c;
    c = reader.next();
  }
  out[length] = '\0';
}

// A packed format formatted as vsnprintf() formats one, into `out`, cut to
// `size` - 1 characters and ended. The format is read a character at a time
// and each conversion is handed to arguments(at, room, spec, isLong), which
// formats it at `at` - as VaArguments does, with vsnprintf() - so that no
// copy of the format is needed: the serial log formats a packed format into
// its one line, as it does one in flash.
//
// A conversion is '%', '-' or '0', a width, 'l' and its letter, as the
// log's formats write them (docs/conventions.md, 3.3); "%%" is a '%'.
//
// Not inlined: beside a line buffer, the reader and the conversion's locals
// would be out of reach of the AVR's short loads and stores.
template <typename Arguments>
__attribute__((noinline)) void formatPacked(char* out, size_t size, PackedText format,
                                            Arguments& arguments) {
  TextReader reader(format);
  char* at = out;
  char* const last = out + size - 1;  // where the 0 goes when the line is full
  char c;
  while (at < last && (c = reader.next()) != '\0') {
    if (c != '%') {
      *at++ = c;
      continue;
    }
    char spec[7];  // '%', at most five more - the letter among them - and the 0
    char* end = spec;
    *end++ = '%';
    do {
      c = reader.next();
      *end++ = c;
    } while (end < spec + 6 && (c == '-' || c == 'l' || (uint8_t)(c - '0') <= 9));
    if (c == '\0') {
      break;
    }
    if (c == '%') {
      *at++ = '%';
      continue;
    }
#ifndef __AVR__
    if (c == 'S') {
      end[-1] = 's';  // the host reads a text "in flash" where it is
    }
#endif
    *end = '\0';
    const int written = arguments(at, (size_t)(last + 1 - at), spec, c, end[-2] == 'l');
    if (written > 0) {
      at = written < last - at ? at + written : last;
    }
  }
  *at = '\0';
}

// The arguments of a format as formatPacked() takes them, from a va_list:
// each conversion formatted by vsnprintf() from the next argument, which is
// then stepped over by the type its letter and an 'l' say.
struct VaArguments {
  va_list* args;

  int operator()(char* at, size_t room, const char* spec, char conversion, bool isLong) {
    va_list next;
    va_copy(next, *args);
    const int written = vsnprintf(at, room, spec, next);
    va_end(next);
    if (conversion == 's' || conversion == 'S') {
      (void)va_arg(*args, const char*);
    } else if (isLong) {
      (void)va_arg(*args, long);
    } else {
      (void)va_arg(*args, int);
    }
    return written;
  }
};

// A packed format formatted into `out` as snprintf() formats one, cut to
// `size` - 1 characters and ended (formatPacked()). Not inlined: one copy
// for every caller.
__attribute__((noinline)) inline void formatText(char* out, size_t size, PackedText format, ...) {
  va_list args;
  va_start(args, format);
  VaArguments arguments = {&args};
  formatPacked(out, size, format, arguments);
  va_end(args);
}

#endif  // PACKED_TEXT_H
