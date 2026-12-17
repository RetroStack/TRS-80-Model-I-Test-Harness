#ifndef QR_CODE_H
#define QR_CODE_H

// QR codes for the harness's links (ISO/IEC 18004): a byte segment at error
// correction level L, versions 1 to 6 - 21 to 41 modules a side, up to 134
// bytes. That holds the link to the guide (31 bytes, version 2) and the
// board map's links (91 to 116 bytes, versions 5 and 6); the panels could not
// show a larger one at a size a phone reads.
//
// The mask is the one the standard's four penalty rules score lowest; the
// way rule 3 is counted follows Project Nayuki's QR Code generator (MIT,
// THIRD_PARTY_NOTICES.md). Every other part is written from the standard.
//
// The symbol is computed into a Matrix the caller holds - 211 bytes of bits -
// with 172 bytes of codewords on the stack while it is made. Nothing is
// drawn here (QrPicture draws). Pure arithmetic without an Arduino
// dependency, for the host tests in test/test_qr_code; its tables are in
// flash (FlashData.h).

#include <stdint.h>
#include <string.h>

#include "./FlashData.h"

namespace QrCode {

const uint8_t MAX_VERSION = 6;
const uint8_t MAX_SIZE = 17 + 4 * MAX_VERSION;  // 41 modules a side
const uint16_t MATRIX_BYTES = ((uint16_t)MAX_SIZE * MAX_SIZE + 7) / 8;
const uint8_t MAX_CODEWORDS = 172;  // version 6
const uint8_t MAX_EC = 26;          // codewords of error correction in a block, version 5
const uint8_t MASK_AUTO = 0xFF;     // encode(): choose the mask by penalty

// Level L, versions 1 to 6: all codewords, error correction codewords per
// block, and blocks (all of the same length at level L up to version 6).
const uint8_t TOTAL_CODEWORDS[MAX_VERSION] PROGMEM = {26, 44, 70, 100, 134, 172};
const uint8_t EC_PER_BLOCK[MAX_VERSION] PROGMEM = {7, 10, 15, 20, 26, 18};
const uint8_t BLOCKS[MAX_VERSION] PROGMEM = {1, 1, 1, 1, 1, 2};

inline uint8_t sizeOf(uint8_t version) {
  return (uint8_t)(17 + 4 * version);
}

inline uint8_t dataCodewords(uint8_t version) {
  return (uint8_t)(pgm_read_byte(&TOTAL_CODEWORDS[version - 1]) -
                   pgm_read_byte(&EC_PER_BLOCK[version - 1]) * pgm_read_byte(&BLOCKS[version - 1]));
}

// How many bytes a version holds: four bits of mode and eight of count come
// before them.
inline uint8_t capacity(uint8_t version) {
  return (uint8_t)(dataCodewords(version) - 2);
}

// The smallest version that holds this many bytes, or 0 if none does.
inline uint8_t versionFor(uint16_t length) {
  for (uint8_t version = 1; version <= MAX_VERSION; version++) {
    if (length <= capacity(version)) {
      return version;
    }
  }
  return 0;
}

// A symbol: version, side and mask, and one bit a module (1 dark), row by
// row from the top left, without the quiet zone.
struct Matrix {
  uint8_t version;
  uint8_t size;
  uint8_t mask;
  uint8_t bits[MATRIX_BYTES];

  bool dark(uint8_t x, uint8_t y) const {
    const uint16_t i = (uint16_t)y * size + x;
    return (bits[i >> 3] >> (7 - (i & 7))) & 1;
  }

  void set(uint8_t x, uint8_t y, bool on) {
    const uint16_t i = (uint16_t)y * size + x;
    const uint8_t bit = (uint8_t)(0x80 >> (i & 7));
    if (on) {
      bits[i >> 3] |= bit;
    } else {
      bits[i >> 3] = (uint8_t)(bits[i >> 3] & ~bit);
    }
  }

  // Not inlined: applyMask() would hold a copy for each of the eight masks.
  __attribute__((noinline)) void flip(uint8_t x, uint8_t y) {
    const uint16_t i = (uint16_t)y * size + x;
    bits[i >> 3] ^= (uint8_t)(0x80 >> (i & 7));
  }
};

namespace Internal {

// Multiplication in GF(2^8) modulo x^8 + x^4 + x^3 + x^2 + 1, the field of
// the standard's Reed-Solomon code.
inline uint8_t multiply(uint8_t a, uint8_t b) {
  uint8_t product = 0;
  for (int8_t i = 7; i >= 0; i--) {
    product = (uint8_t)((product << 1) ^ ((product >> 7) * 0x1D));
    if ((b >> i) & 1) {
      product ^= a;
    }
  }
  return product;
}

// The generator polynomial of degree n, its leading 1 left out: the product
// of (x - 2^i) for i below n, highest power first.
__attribute__((noinline)) inline void divisor(uint8_t n, uint8_t* out) {
  memset(out, 0, n);
  out[n - 1] = 1;
  uint8_t root = 1;
  for (uint8_t i = 0; i < n; i++) {
    for (uint8_t j = 0; j < n; j++) {
      out[j] = multiply(out[j], root);
      if (j + 1 < n) {
        out[j] ^= out[j + 1];
      }
    }
    root = multiply(root, 0x02);
  }
}

// The error correction codewords of one block: the remainder of the data
// times x^n, divided by the generator.
__attribute__((noinline)) inline void remainder(const uint8_t* data, uint8_t length,
                                                const uint8_t* generator, uint8_t n, uint8_t* out) {
  memset(out, 0, n);
  for (uint8_t i = 0; i < length; i++) {
    const uint8_t factor = (uint8_t)(data[i] ^ out[0]);
    memmove(out, out + 1, (size_t)(n - 1));
    out[n - 1] = 0;
    for (uint8_t j = 0; j < n; j++) {
      out[j] ^= multiply(generator[j], factor);
    }
  }
}

// Whether a module belongs to a pattern rather than to the data: the three
// finders with their separators and the format information beside them
// (and the dark module), the timing row and column, and from version 2 the
// one alignment pattern, centred 7 modules in from the bottom right. No
// version below 7 has version information.
inline bool isFunction(uint8_t version, uint8_t x, uint8_t y) {
  const uint8_t size = sizeOf(version);
  if (x <= 8 && y <= 8) {
    return true;
  }
  if (x >= size - 8 && y <= 8) {
    return true;
  }
  if (x <= 8 && y >= size - 8) {
    return true;
  }
  if (x == 6 || y == 6) {
    return true;
  }
  if (version >= 2) {
    const uint8_t centre = (uint8_t)(size - 7);
    const uint8_t dx = x > centre ? (uint8_t)(x - centre) : (uint8_t)(centre - x);
    const uint8_t dy = y > centre ? (uint8_t)(y - centre) : (uint8_t)(centre - y);
    if (dx <= 2 && dy <= 2) {
      return true;
    }
  }
  return false;
}

// The eight masks: whether the module at column x, row y is inverted.
inline bool masked(uint8_t mask, uint8_t x, uint8_t y) {
  const uint16_t product = (uint16_t)x * y;
  if (mask == 0) {
    return (x + y) % 2 == 0;
  }
  if (mask == 1) {
    return y % 2 == 0;
  }
  if (mask == 2) {
    return x % 3 == 0;
  }
  if (mask == 3) {
    return (x + y) % 3 == 0;
  }
  if (mask == 4) {
    return (y / 2 + x / 3) % 2 == 0;
  }
  if (mask == 5) {
    return product % 2 + product % 3 == 0;
  }
  if (mask == 6) {
    return (product % 2 + product % 3) % 2 == 0;
  }
  return ((x + y) % 2 + product % 3) % 2 == 0;
}

inline void applyMask(Matrix& m, uint8_t mask) {
  for (uint8_t y = 0; y < m.size; y++) {
    for (uint8_t x = 0; x < m.size; x++) {
      if (!isFunction(m.version, x, y) && masked(mask, x, y)) {
        m.flip(x, y);
      }
    }
  }
}

// The format information: level L (01) and the mask, with its BCH code,
// twice - around the top left finder, and split between the other two.
inline void drawFormat(Matrix& m, uint8_t mask) {
  const uint16_t data = (uint16_t)((1 << 3) | mask);
  uint16_t rest = data;
  for (uint8_t i = 0; i < 10; i++) {
    rest = (uint16_t)((rest << 1) ^ ((rest >> 9) * 0x537));
  }
  const uint16_t bits = (uint16_t)(((data << 10) | rest) ^ 0x5412);
  const uint8_t size = m.size;
  for (uint8_t i = 0; i <= 5; i++) {
    m.set(8, i, (bits >> i) & 1);
  }
  m.set(8, 7, (bits >> 6) & 1);
  m.set(8, 8, (bits >> 7) & 1);
  m.set(7, 8, (bits >> 8) & 1);
  for (uint8_t i = 9; i < 15; i++) {
    m.set((uint8_t)(14 - i), 8, (bits >> i) & 1);
  }
  for (uint8_t i = 0; i < 8; i++) {
    m.set((uint8_t)(size - 1 - i), 8, (bits >> i) & 1);
  }
  for (uint8_t i = 8; i < 15; i++) {
    m.set(8, (uint8_t)(size - 15 + i), (bits >> i) & 1);
  }
  m.set(8, (uint8_t)(size - 8), true);  // the dark module
}

inline void drawFinder(Matrix& m, int8_t cx, int8_t cy) {
  for (int8_t dy = -4; dy <= 4; dy++) {
    for (int8_t dx = -4; dx <= 4; dx++) {
      const int8_t x = (int8_t)(cx + dx);
      const int8_t y = (int8_t)(cy + dy);
      if (x < 0 || y < 0 || x >= m.size || y >= m.size) {
        continue;
      }
      const int8_t ax = dx < 0 ? (int8_t)-dx : dx;
      const int8_t ay = dy < 0 ? (int8_t)-dy : dy;
      const int8_t distance = ax > ay ? ax : ay;
      m.set((uint8_t)x, (uint8_t)y, distance != 2 && distance != 4);
    }
  }
}

inline void drawPatterns(Matrix& m) {
  const uint8_t size = m.size;
  for (uint8_t i = 0; i < size; i++) {
    m.set(6, i, i % 2 == 0);
    m.set(i, 6, i % 2 == 0);
  }
  drawFinder(m, 3, 3);
  drawFinder(m, (int8_t)(size - 4), 3);
  drawFinder(m, 3, (int8_t)(size - 4));
  if (m.version >= 2) {
    const uint8_t centre = (uint8_t)(size - 7);
    for (int8_t dy = -2; dy <= 2; dy++) {
      for (int8_t dx = -2; dx <= 2; dx++) {
        const int8_t ax = dx < 0 ? (int8_t)-dx : dx;
        const int8_t ay = dy < 0 ? (int8_t)-dy : dy;
        m.set((uint8_t)(centre + dx), (uint8_t)(centre + dy), (ax > ay ? ax : ay) != 1);
      }
    }
  }
  drawFormat(m, 0);  // reserves the area; the mask's own is drawn later
}

// The codeword that comes k-th in the symbol: the blocks' data codewords
// interleaved, then their error correction codewords. They are kept block
// after block - all data, then all error correction.
inline uint8_t interleaved(const uint8_t* codewords, uint8_t version, uint16_t k) {
  const uint8_t blocks = pgm_read_byte(&BLOCKS[version - 1]);
  const uint8_t ec = pgm_read_byte(&EC_PER_BLOCK[version - 1]);
  const uint8_t data = dataCodewords(version);
  const uint8_t perBlock = (uint8_t)(data / blocks);
  if (k < data) {
    return codewords[(k % blocks) * perBlock + k / blocks];
  }
  const uint16_t j = (uint16_t)(k - data);
  return codewords[data + (j % blocks) * ec + j / blocks];
}

// The codewords into the modules that are not patterns: two columns at a
// time from the right, up and down in turn, skipping the timing column.
__attribute__((noinline)) inline void placeData(Matrix& m, const uint8_t* codewords) {
  const uint8_t size = m.size;
  const uint16_t bitCount = (uint16_t)pgm_read_byte(&TOTAL_CODEWORDS[m.version - 1]) * 8;
  uint16_t i = 0;
  for (int16_t right = size - 1; right >= 1; right -= 2) {
    if (right == 6) {
      right = 5;
    }
    for (uint8_t vert = 0; vert < size; vert++) {
      for (uint8_t j = 0; j < 2; j++) {
        const uint8_t x = (uint8_t)(right - j);
        const bool upward = ((right + 1) & 2) == 0;
        const uint8_t y = upward ? (uint8_t)(size - 1 - vert) : vert;
        if (!isFunction(m.version, x, y) && i < bitCount) {
          const uint8_t codeword = interleaved(codewords, m.version, (uint16_t)(i >> 3));
          m.set(x, y, (codeword >> (7 - (i & 7))) & 1);
          i++;
        }
      }
    }
  }
}

// Rule 3's finder-like patterns, counted over the lengths of the last
// seven runs of a row or column (newest first); the light border beyond the
// symbol counts as a long light run.
struct Runs {
  uint8_t size;
  uint8_t history[7];

  void add(uint8_t length) {
    if (history[0] == 0) {
      length = (uint8_t)(length + size);  // the border before the first run
    }
    memmove(history + 1, history, 6);
    history[0] = length;
  }

  uint8_t patterns() const {
    const uint8_t n = history[1];
    const bool core =
        n > 0 && history[2] == n && history[3] == n * 3 && history[4] == n && history[5] == n;
    return (uint8_t)((core && history[0] >= n * 4 && history[6] >= n ? 1 : 0) +
                     (core && history[6] >= n * 4 && history[0] >= n ? 1 : 0));
  }

  uint8_t finish(bool dark, uint8_t length) {
    if (dark) {
      add(length);
      length = 0;
    }
    add((uint8_t)(length + size));  // the border after the last run
    return patterns();
  }
};

// The four penalty rules: runs of five or more alike, 2x2 blocks alike,
// finder-like patterns, and the share of dark modules away from half.
inline uint16_t penalty(const Matrix& m) {
  const uint8_t size = m.size;
  uint16_t result = 0;
  for (uint8_t pass = 0; pass < 2; pass++) {  // rows, then columns
    for (uint8_t a = 0; a < size; a++) {
      Runs runs;
      memset(&runs, 0, sizeof(runs));
      runs.size = size;
      bool colour = false;
      uint8_t length = 0;
      for (uint8_t b = 0; b < size; b++) {
        const bool dark = pass == 0 ? m.dark(b, a) : m.dark(a, b);
        if (dark == colour) {
          length++;
          if (length == 5) {
            result = (uint16_t)(result + 3);
          } else if (length > 5) {
            result++;
          }
        } else {
          runs.add(length);
          if (!colour) {
            result = (uint16_t)(result + runs.patterns() * 40);
          }
          colour = dark;
          length = 1;
        }
      }
      result = (uint16_t)(result + runs.finish(colour, length) * 40);
    }
  }
  uint16_t darkCount = 0;
  for (uint8_t y = 0; y < size; y++) {
    for (uint8_t x = 0; x < size; x++) {
      const bool dark = m.dark(x, y);
      darkCount = (uint16_t)(darkCount + (dark ? 1 : 0));
      if (x + 1 < size && y + 1 < size && dark == m.dark((uint8_t)(x + 1), y) &&
          dark == m.dark(x, (uint8_t)(y + 1)) &&
          dark == m.dark((uint8_t)(x + 1), (uint8_t)(y + 1))) {
        result = (uint16_t)(result + 3);
      }
    }
  }
  const uint32_t total = (uint32_t)size * size;
  const int32_t away = (int32_t)darkCount * 20 - (int32_t)total * 10;
  const uint32_t distance = (uint32_t)(away < 0 ? -away : away);
  const uint32_t steps = (distance + total - 1) / total - 1;
  return (uint16_t)(result + steps * 10);
}

}  // namespace Internal

// The symbol for these bytes, into out, with this mask or (MASK_AUTO) the
// one the penalty rules choose. False, and out untouched, if they do not
// fit version 6.
inline bool encode(const char* text, uint16_t length, Matrix& out, uint8_t mask = MASK_AUTO) {
  const uint8_t version = versionFor(length);
  if (version == 0) {
    return false;
  }
  uint8_t codewords[MAX_CODEWORDS];
  memset(codewords, 0, sizeof(codewords));
  const uint8_t data = dataCodewords(version);

  // Mode 0100, an 8-bit count, the bytes, up to four bits of terminator,
  // then 0xEC and 0x11 in turn to fill.
  uint16_t bit = 0;
  const uint16_t room = (uint16_t)data * 8;
  struct Writer {
    uint8_t* codewords;
    uint16_t* bit;
    void put(uint16_t value, uint8_t count) {
      for (int8_t i = (int8_t)(count - 1); i >= 0; i--) {
        if ((value >> i) & 1) {
          codewords[*bit >> 3] |= (uint8_t)(0x80 >> (*bit & 7));
        }
        (*bit)++;
      }
    }
  } writer = {codewords, &bit};
  writer.put(0x4, 4);
  writer.put(length, 8);
  for (uint16_t i = 0; i < length; i++) {
    writer.put((uint8_t)text[i], 8);
  }
  writer.put(0, (uint8_t)(room - bit < 4 ? room - bit : 4));
  bit = (uint16_t)((bit + 7) & ~7);
  const uint8_t pads = (uint8_t)((room - bit) / 8);
  for (uint8_t i = 0; i < pads; i++) {
    writer.put(i % 2 == 0 ? 0xEC : 0x11, 8);
  }

  const uint8_t blocks = pgm_read_byte(&BLOCKS[version - 1]);
  const uint8_t ec = pgm_read_byte(&EC_PER_BLOCK[version - 1]);
  const uint8_t perBlock = (uint8_t)(data / blocks);
  uint8_t generator[MAX_EC];
  Internal::divisor(ec, generator);
  for (uint8_t b = 0; b < blocks; b++) {
    Internal::remainder(codewords + b * perBlock, perBlock, generator, ec,
                        codewords + data + b * ec);
  }

  out.version = version;
  out.size = sizeOf(version);
  memset(out.bits, 0, sizeof(out.bits));
  Internal::drawPatterns(out);
  Internal::placeData(out, codewords);

  if (mask > 7) {
    uint16_t best = 0xFFFF;
    for (uint8_t m = 0; m < 8; m++) {
      Internal::applyMask(out, m);
      Internal::drawFormat(out, m);
      const uint16_t score = Internal::penalty(out);
      if (score < best) {
        best = score;
        mask = m;
      }
      Internal::applyMask(out, m);  // undone: a mask is its own inverse
    }
  }
  Internal::applyMask(out, mask);
  Internal::drawFormat(out, mask);
  out.mask = mask;
  return true;
}

}  // namespace QrCode

#endif  // QR_CODE_H
