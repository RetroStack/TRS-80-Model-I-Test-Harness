// The QR encoder (QrCode.h) against symbols two other encoders agree on
// (qrcodegen and qrcode, scripts/qr/make_vectors.py): the harness's links,
// the lengths where a version ends, every mask on a one-block and a
// two-block version, and the mask the penalty rules choose.
#include <stdint.h>
#include <string.h>
#include <unity.h>

#include "QrCode.h"
#include "vectors.h"

void setUp() {}
void tearDown() {}

namespace {

const uint8_t VECTOR_COUNT = sizeof(QR_VECTORS) / sizeof(QR_VECTORS[0]);

void expectSymbol(const QrVector& vector) {
  QrCode::Matrix matrix;
  TEST_ASSERT_TRUE_MESSAGE(
      QrCode::encode(vector.text, (uint16_t)strlen(vector.text), matrix, vector.forcedMask),
      vector.text);
  TEST_ASSERT_EQUAL_UINT8_MESSAGE(vector.version, matrix.version, vector.text);
  TEST_ASSERT_EQUAL_UINT8_MESSAGE(vector.size, matrix.size, vector.text);
  TEST_ASSERT_EQUAL_UINT8_MESSAGE(vector.mask, matrix.mask, vector.text);
  const uint16_t bytes = (uint16_t)(((uint16_t)vector.size * vector.size + 7) / 8);
  TEST_ASSERT_EQUAL_HEX8_ARRAY_MESSAGE(vector.bits, matrix.bits, bytes, vector.text);
}

}  // namespace

// Under each mask the encoder forces, the symbol is the reference's, module
// for module: the codewords, the error correction, their order in two
// blocks, where they go, and the format information.
void test_every_forced_mask_gives_the_reference_symbol() {
  uint8_t checked = 0;
  for (uint8_t i = 0; i < VECTOR_COUNT; i++) {
    if (QR_VECTORS[i].forcedMask != QrCode::MASK_AUTO) {
      expectSymbol(QR_VECTORS[i]);
      checked++;
    }
  }
  TEST_ASSERT_EQUAL_UINT8(16, checked);  // eight masks on versions 2 and 6
}

// With the mask left to it, the encoder chooses the reference's.
void test_the_mask_the_penalty_rules_choose_is_the_reference_one() {
  uint8_t checked = 0;
  for (uint8_t i = 0; i < VECTOR_COUNT; i++) {
    if (QR_VECTORS[i].forcedMask == QrCode::MASK_AUTO) {
      expectSymbol(QR_VECTORS[i]);
      checked++;
    }
  }
  TEST_ASSERT_EQUAL_UINT8(13, checked);
}

// The link to the guide is version 2; the map's links are 5 and 6.
void test_the_links_take_the_versions_the_panels_are_laid_out_for() {
  TEST_ASSERT_EQUAL_UINT8(2, QrCode::versionFor(31));
  TEST_ASSERT_EQUAL_UINT8(5, QrCode::versionFor(91));
  TEST_ASSERT_EQUAL_UINT8(5, QrCode::versionFor(102));
  TEST_ASSERT_EQUAL_UINT8(6, QrCode::versionFor(116));
}

// What each version holds at level L, and nothing past version 6.
void test_each_version_holds_what_the_standard_says() {
  const uint8_t expected[QrCode::MAX_VERSION] = {17, 32, 53, 78, 106, 134};
  for (uint8_t version = 1; version <= QrCode::MAX_VERSION; version++) {
    TEST_ASSERT_EQUAL_UINT8(expected[version - 1], QrCode::capacity(version));
    TEST_ASSERT_EQUAL_UINT8(version, QrCode::versionFor(expected[version - 1]));
  }
  TEST_ASSERT_EQUAL_UINT8(2, QrCode::versionFor(18));
  TEST_ASSERT_EQUAL_UINT8(0, QrCode::versionFor(135));
}

// Too long for version 6: refused, and the matrix is left as it was.
void test_a_text_too_long_is_refused_and_writes_nothing() {
  char text[136];
  memset(text, 'C', sizeof(text));
  QrCode::Matrix matrix;
  memset(&matrix, 0x5A, sizeof(matrix));
  TEST_ASSERT_FALSE(QrCode::encode(text, 135, matrix));
  for (uint16_t i = 0; i < QrCode::MATRIX_BYTES; i++) {
    TEST_ASSERT_EQUAL_HEX8(0x5A, matrix.bits[i]);
  }
  TEST_ASSERT_EQUAL_HEX8(0x5A, matrix.version);
}

// The modules past the last one in the bit buffer stay light, so a symbol
// can be compared, or drawn, byte for byte.
void test_the_bits_past_the_symbol_stay_clear() {
  QrCode::Matrix matrix;
  memset(&matrix, 0xFF, sizeof(matrix));
  TEST_ASSERT_TRUE(QrCode::encode("https://retrostack.github.io/h/", 31, matrix));
  const uint16_t modules = (uint16_t)matrix.size * matrix.size;
  for (uint16_t i = modules; i < (uint16_t)QrCode::MATRIX_BYTES * 8; i++) {
    TEST_ASSERT_EQUAL_UINT8(0, (matrix.bits[i >> 3] >> (7 - (i & 7))) & 1);
  }
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_every_forced_mask_gives_the_reference_symbol);
  RUN_TEST(test_the_mask_the_penalty_rules_choose_is_the_reference_one);
  RUN_TEST(test_the_links_take_the_versions_the_panels_are_laid_out_for);
  RUN_TEST(test_each_version_holds_what_the_standard_says);
  RUN_TEST(test_a_text_too_long_is_refused_and_writes_nothing);
  RUN_TEST(test_the_bits_past_the_symbol_stay_clear);
  return UNITY_END();
}
