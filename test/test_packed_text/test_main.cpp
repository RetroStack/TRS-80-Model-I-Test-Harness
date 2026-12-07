// The packed texts (PackedText.h, scripts/texts/gen_texts.py): every text the
// firmware has unpacks to what it was written as, the compiler's hash of a
// literal is the generator's, and a packed text breaks into the same lines as
// the text itself on every width of panel.
#include <stdint.h>
#include <string.h>
#include <unity.h>

#include "PackedTexts.cpp"  // the packed texts, as the firmware has them
#include "TextWrap.h"
#include "texts.h"

void setUp() {}
void tearDown() {}

namespace {

const uint16_t COUNT = sizeof(PLAIN_TEXTS) / sizeof(PLAIN_TEXTS[0]);

PackedText packedOf(const PlainText& entry) {
  return reinterpret_cast<PackedText>(entry.packed);
}

// A text in RAM, read as TextWrap::Window reads a packed one.
struct RamSource {
  const char* at;
  char next() {
    return *at != '\0' ? *at++ : '\0';
  }
};

// Breaks `text` for `columns` after `indent` both ways - through a Window
// over `source`, as printWrapped() does, and with firstLineOf() on the text
// itself - and requires the same lines.
template <typename Source>
void requireSameLines(Source& source, const char* text, uint8_t columns, uint8_t indent) {
  char piece[81];  // ConsoleFit::MAX_COLUMNS + 1, as printWrapped() has it
  TextWrap::Window<Source> window(source, piece + indent, (uint8_t)(sizeof(piece) - indent));
  const char* at = text;
  for (uint16_t lines = 0; window(0) != '\0'; lines++) {
    TEST_ASSERT_LESS_THAN_UINT16_MESSAGE(600, lines, text);
    TEST_ASSERT_NOT_EQUAL_MESSAGE('\0', *at, text);
    const TextWrap::Line packed = TextWrap::firstLineAt(window, columns);
    const TextWrap::Line plain = TextWrap::firstLineOf(at, columns, TextWrap::ramChar);
    TEST_ASSERT_EQUAL_UINT8_MESSAGE(plain.length, packed.length, text);
    TEST_ASSERT_EQUAL_UINT8_MESSAGE(plain.next, packed.next, text);
    if (plain.length > 0) {  // Unity refuses to compare nothing
      TEST_ASSERT_EQUAL_MEMORY_MESSAGE(at, piece + indent, plain.length, text);
    }
    window.advance(packed.next);
    at += plain.next;
  }
  TEST_ASSERT_EQUAL_CHAR_MESSAGE('\0', *at, text);
}

}  // namespace

// The hash the compiler works out for TX() is the generator's.
void test_the_compilers_hash_is_the_generators() {
  static_assert(PackedTexts::textHash("Bus Check") == 0xA8E0E991u, "gen_texts.py: 0xA8E0E991");
  static_assert(PackedTexts::textHash("") == 0u, "gen_texts.py: 0");
  static_assert(PackedTexts::textHash("a") == 0x9E377A1Au, "gen_texts.py: 0x9E377A1A");
  static_assert(PackedTexts::textHash("The Model I is off.") == 0xF5471C23u,
                "gen_texts.py: 0xF5471C23");
  for (uint16_t i = 0; i < COUNT; i++) {
    const char* text = PLAIN_TEXTS[i].text;
    const size_t length = strlen(text);
    const uint32_t hash =
        PackedTexts::hashOf(text, 0, length) + (uint32_t)length * PackedTexts::HASH_LENGTH;
    TEST_ASSERT_EQUAL_HEX32_MESSAGE(PLAIN_TEXTS[i].hash, hash, text);
  }
}

// Every text unpacks to what it was written as, read whole or cut short.
void test_every_text_unpacks_to_what_it_was_written_as() {
  TEST_ASSERT_GREATER_THAN_UINT16(0, COUNT);
  for (uint16_t i = 0; i < COUNT; i++) {
    char out[501];
    unpackText(packedOf(PLAIN_TEXTS[i]), out, sizeof(out));
    TEST_ASSERT_EQUAL_STRING(PLAIN_TEXTS[i].text, out);

    char cut[8];
    unpackText(packedOf(PLAIN_TEXTS[i]), cut, sizeof(cut));
    TEST_ASSERT_EQUAL_INT(0, strncmp(PLAIN_TEXTS[i].text, cut, sizeof(cut) - 1));
    TEST_ASSERT_EQUAL_CHAR('\0', cut[sizeof(cut) - 1]);
  }
}

// A packed text is smaller than the text, and no two texts are stored as one
// another.
void test_every_text_is_stored_shorter_and_once() {
  for (uint16_t i = 0; i < COUNT; i++) {
    const size_t stored = strlen(reinterpret_cast<const char*>(PLAIN_TEXTS[i].packed));
    TEST_ASSERT_LESS_OR_EQUAL_UINT32_MESSAGE(strlen(PLAIN_TEXTS[i].text), stored,
                                             PLAIN_TEXTS[i].text);
    if (i > 0) {
      TEST_ASSERT_LESS_THAN_HEX32(PLAIN_TEXTS[i].hash, PLAIN_TEXTS[i - 1].hash);
    }
  }
}

// After its end, a reader goes on giving the end.
void test_a_reader_gives_the_end_again_after_the_end() {
  TextReader reader(packedOf(PLAIN_TEXTS[0]));
  for (size_t i = 0; i < strlen(PLAIN_TEXTS[0].text); i++) {
    TEST_ASSERT_EQUAL_CHAR(PLAIN_TEXTS[0].text[i], reader.next());
  }
  TEST_ASSERT_EQUAL_CHAR('\0', reader.next());
  TEST_ASSERT_EQUAL_CHAR('\0', reader.next());
}

// Every text breaks into the same lines packed as plain, on every width of
// panel there is (21 to 79 columns) and with the indents the consoles use.
void test_every_text_wraps_as_the_text_itself() {
  for (uint16_t i = 0; i < COUNT; i++) {
    for (uint8_t width = 21; width <= 79; width++) {
      for (uint8_t indent = 0; indent <= 4; indent++) {
        TextReader reader(packedOf(PLAIN_TEXTS[i]));
        requireSameLines(reader, PLAIN_TEXTS[i].text, (uint8_t)(width - indent), indent);
      }
    }
  }
}

// Texts the firmware does not have, for what the window does at its edges:
// spaces that run on past the room it keeps, a line break, a word longer than
// the line, and nothing at all.
void test_the_window_breaks_awkward_texts_as_firstLineOf() {
  char spaces[200];  // a word, 120 spaces - more than the window keeps - and words
  memset(spaces, ' ', sizeof(spaces));
  memcpy(spaces, "word", 4);
  strcpy(spaces + 124, "next word after many spaces");
  const char* const TEXTS[] = {
      "",
      " ",
      "one",
      "a\nb\n\nc",
      spaces,
      "averyveryverylongwordthatisfarlongerthananyline21or79columnswouldholdatall and more",
      "ends with spaces      ",
      "  leading spaces, then words that wrap around the edge of a narrow panel twice",
  };
  for (const char* text : TEXTS) {
    for (uint8_t width = 21; width <= 79; width++) {
      for (uint8_t indent = 0; indent <= 4; indent++) {
        RamSource source = {text};
        requireSameLines(source, text, (uint8_t)(width - indent), indent);
      }
    }
  }
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_the_compilers_hash_is_the_generators);
  RUN_TEST(test_every_text_unpacks_to_what_it_was_written_as);
  RUN_TEST(test_every_text_is_stored_shorter_and_once);
  RUN_TEST(test_a_reader_gives_the_end_again_after_the_end);
  RUN_TEST(test_every_text_wraps_as_the_text_itself);
  RUN_TEST(test_the_window_breaks_awkward_texts_as_firstLineOf);
  return UNITY_END();
}
