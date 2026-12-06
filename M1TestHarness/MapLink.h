#ifndef MAP_LINK_H
#define MAP_LINK_H

// The link that opens one board of the parts ledger on RetroStack's site,
// every part coloured by its state:
//
//   https://retrostack.github.io/h/?v=1&b=<board>&p=<parts>&s=<states>
//
//   b  the board: g the Rev G main board, k the ALPS keyboard, i the
//      Expansion Interface (Rev D). Permanent once a link has been out.
//   p  the board's parts in the ledger's order, as runs joined by ".":
//      J4.Q1-6.R50-51.R58.Y1.Z1-76. A run is a prefix of capitals and a
//      number, and a last number where it covers more than one part. The
//      link names its own parts, so the ledger can change without the site.
//   s  the parts' states (Diagnosis::PartState, 0-7) in the same order, two
//      to a character of base64url: state[2i] * 8 + state[2i + 1]. An odd
//      count ends with 7 in the last character's low three bits.
//
// The site's decoder (retrostack-web, harnessLink.ts) reads the same
// format, and both repositories test it with the same three links
// (test/test_map_link).
//
// Built a part at a time, in two passes over the board's parts: their
// references, then their states. No Arduino dependency.

#include <stdint.h>

#include "./FlashData.h"

namespace MapLink {

const char PREFIX[] PROGMEM = "https://retrostack.github.io/h/?v=1&b=";
const char MAIN_BOARD = 'g';
const char KEYBOARD = 'k';
const char EXPANSION_INTERFACE = 'i';
const uint8_t PAD = 7;  // the low half of the last character, for an odd count
const uint8_t PREFIX_MAX = 3;

// A value 0-63 as base64url: A-Z, a-z, 0-9, '-', '_' - by arithmetic, no
// table (a table of the compiler's would sit in RAM).
inline char base64url(uint8_t value) {
  value = (uint8_t)(value & 63);
  if (value < 26) {
    return (char)('A' + value);
  }
  if (value < 52) {
    return (char)('a' + (value - 26));
  }
  if (value < 62) {
    return (char)('0' + (value - 52));
  }
  return value == 62 ? '-' : '_';
}

class Builder {
 public:
  Builder(char* out, uint16_t size)
      : _out(out),
        _size(size),
        _used(0),
        _fits(size != 0),
        _first(0),
        _last(0),
        _open(false),
        _parts(0),
        _pending(0),
        _half(false) {
    _prefix[0] = '\0';
    if (size != 0) {
      out[0] = '\0';
    }
  }

  void begin(char board) {
    for (const char* p = PREFIX; pgm_read_byte(p) != '\0'; p++) {
      _put((char)pgm_read_byte(p));
    }
    _put(board);
    _put('&');
    _put('p');
    _put('=');
  }

  // The next part's reference, in the ledger's order.
  void part(const char* ref) {
    char prefix[PREFIX_MAX + 1];
    uint16_t number = 0;
    if (!_split(ref, prefix, number)) {
      _closeRun();
      _separate();
      for (; *ref != '\0'; ref++) {
        _put(*ref);
      }
      return;
    }
    if (_open && _samePrefix(prefix) && number == (uint16_t)(_last + 1)) {
      _last = number;
      return;
    }
    _closeRun();
    _separate();
    uint8_t i = 0;
    for (; prefix[i] != '\0'; i++) {
      _prefix[i] = prefix[i];
      _put(prefix[i]);
    }
    _prefix[i] = '\0';
    _number(number);
    _first = number;
    _last = number;
    _open = true;
  }

  // The parts are all named: their states follow.
  void states() {
    _closeRun();
    _put('&');
    _put('s');
    _put('=');
  }

  void state(uint8_t value) {
    value = (uint8_t)(value & 7);
    if (_half) {
      _put(base64url((uint8_t)(_pending * 8 + value)));
    } else {
      _pending = value;
    }
    _half = !_half;
  }

  // Ends the link. False when it did not fit: the buffer then holds an
  // empty string.
  bool end() {
    if (_half) {
      state(PAD);
    }
    if (!_fits || _used >= _size) {
      if (_size != 0) {
        _out[0] = '\0';
      }
      return false;
    }
    _out[_used] = '\0';
    return true;
  }

 private:
  char* _out;
  uint16_t _size;
  uint16_t _used;
  bool _fits;
  char _prefix[PREFIX_MAX + 1];  // of the run that is open
  uint16_t _first;
  uint16_t _last;
  bool _open;
  uint16_t _parts;  // tokens written to p
  uint8_t _pending;
  bool _half;

  void _put(char c) {
    if (_used + 1 < _size) {
      _out[_used++] = c;
    } else {
      _fits = false;
    }
  }

  void _number(uint16_t value) {
    char digits[6];
    uint8_t count = 0;
    do {
      digits[count++] = (char)('0' + value % 10);
      value = (uint16_t)(value / 10);
    } while (value != 0);
    while (count != 0) {
      _put(digits[--count]);
    }
  }

  void _separate() {
    if (_parts != 0) {
      _put('.');
    }
    _parts++;
  }

  void _closeRun() {
    if (_open && _last != _first) {
      _put('-');
      _number(_last);
    }
    _open = false;
  }

  bool _samePrefix(const char* prefix) const {
    uint8_t i = 0;
    for (; prefix[i] != '\0' && _prefix[i] != '\0'; i++) {
      if (prefix[i] != _prefix[i]) {
        return false;
      }
    }
    return prefix[i] == _prefix[i];
  }

  // A reference as the format has it: capitals, then a number without a
  // leading zero. False for anything else.
  static bool _split(const char* ref, char* prefix, uint16_t& number) {
    uint8_t letters = 0;
    while (ref[letters] >= 'A' && ref[letters] <= 'Z') {
      if (letters == PREFIX_MAX) {
        return false;
      }
      prefix[letters] = ref[letters];
      letters++;
    }
    prefix[letters] = '\0';
    const char* digits = ref + letters;
    if (letters == 0 || *digits == '\0' || (digits[0] == '0' && digits[1] != '\0')) {
      return false;
    }
    uint32_t value = 0;
    for (; *digits != '\0'; digits++) {
      if (*digits < '0' || *digits > '9') {
        return false;
      }
      value = value * 10 + (uint32_t)(*digits - '0');
      if (value > 0xFFFF) {
        return false;
      }
    }
    number = (uint16_t)value;
    return true;
  }
};

}  // namespace MapLink

#endif  // MAP_LINK_H
