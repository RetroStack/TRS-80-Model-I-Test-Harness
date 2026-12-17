// The packed texts (PackedText.h, scripts/texts/gen_texts.py): every text the
// firmware has unpacks to what it was written as, the compiler's hash of a
// literal is the generator's, and a packed text breaks into the same lines as
// the text itself on every width of panel.
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <unity.h>

#include "PackedTexts.cpp"  // the packed texts, as the firmware has them
#include "Panels.h"
#include "Sentence.h"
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

namespace {

const uint8_t PHRASE_COUNT =
    (uint8_t)(sizeof(PackedTexts::PHRASE_LOW) / sizeof(PackedTexts::PHRASE_LOW[0]) - 1);

// What a reader of packed bytes gives, to its end; and the end again after it.
void readPacked(const uint8_t* packed, char* out, size_t size) {
  TextReader reader(reinterpret_cast<PackedText>(packed));
  size_t length = 0;
  for (char c = reader.next(); c != '\0' && length + 1 < size; c = reader.next()) {
    out[length++] = c;
  }
  out[length] = '\0';
  TEST_ASSERT_EQUAL_CHAR('\0', reader.next());
}

// A phrase read on its own: a text that is the phrase alone.
void readPhrase(uint8_t number, char* out, size_t size) {
  const uint8_t alone[] = {PackedTexts::PHRASE, number, 0};
  readPacked(alone, out, size);
}

}  // namespace

// A phrase reads in place wherever it stands in a text - first, last, between
// characters, beside another - as it reads on its own, and the text goes on
// after it; a reader copied in the middle of a phrase reads the rest. The
// texts of the firmware hold phrases.
void test_a_phrase_reads_in_place_wherever_it_stands() {
  const uint8_t P = PackedTexts::PHRASE;
  TEST_ASSERT_GREATER_OR_EQUAL_UINT8(2, PHRASE_COUNT);
  char one[100];
  char two[100];
  readPhrase(1, one, sizeof(one));
  readPhrase(2, two, sizeof(two));
  TEST_ASSERT_GREATER_OR_EQUAL_UINT32(3, strlen(one));  // a phrase saves only from three on
  char expected[300];
  char out[300];
  for (uint8_t number = 1; number <= PHRASE_COUNT; number++) {
    char phrase[100];
    readPhrase(number, phrase, sizeof(phrase));
    const uint8_t between[] = {'[', P, number, ']', 0};
    snprintf(expected, sizeof(expected), "[%s]", phrase);
    readPacked(between, out, sizeof(out));
    TEST_ASSERT_EQUAL_STRING(expected, out);
  }
  const uint8_t alone[] = {P, 1, 0};
  readPacked(alone, out, sizeof(out));
  TEST_ASSERT_EQUAL_STRING(one, out);
  const uint8_t inARow[] = {P, 1, P, 2, 0};
  snprintf(expected, sizeof(expected), "%s%s", one, two);
  readPacked(inARow, out, sizeof(out));
  TEST_ASSERT_EQUAL_STRING(expected, out);
  const uint8_t around[] = {P, 2, '|', P, 1, '.', 0};
  snprintf(expected, sizeof(expected), "%s|%s.", two, one);
  readPacked(around, out, sizeof(out));
  TEST_ASSERT_EQUAL_STRING(expected, out);

  snprintf(expected, sizeof(expected), "%s%s", one, two);
  for (size_t read = 0; read <= strlen(expected); read++) {
    TextReader reader(reinterpret_cast<PackedText>(inARow));
    for (size_t i = 0; i < read; i++) {
      TEST_ASSERT_EQUAL_CHAR(expected[i], reader.next());
    }
    TextReader copy = reader;
    for (size_t i = read; i <= strlen(expected); i++) {
      TEST_ASSERT_EQUAL_CHAR(expected[i], copy.next());
      TEST_ASSERT_EQUAL_CHAR(expected[i], reader.next());
    }
  }

  uint16_t holding = 0;
  for (uint16_t i = 0; i < COUNT; i++) {
    for (const uint8_t* at = PLAIN_TEXTS[i].packed; *at != 0; at++) {
      if (*at == P) {
        holding++;
        break;
      }
    }
  }
  TEST_ASSERT_GREATER_THAN_UINT16(COUNT / 4, holding);
}

// The phrases lie end to end in PHRASES, with nothing between them, and
// phraseAt() finds each on its page of 256 bytes: phrase 1 begins at the
// start, one past the last is the end, and each phrase between is 3 to 24
// bytes (gen_texts.py's PHRASE_LONGEST) of characters and pairs - no 0 and no
// PHRASE in it. The page list has an entry for every page after the first,
// in order, and then its end. The firmware's phrases fill more than one page,
// so the high byte is used.
void test_the_phrases_lie_end_to_end_each_found_on_its_page() {
  const uint8_t* const phrases = PackedTexts::PHRASES;
  const size_t bytes = sizeof(PackedTexts::PHRASES);
  const size_t pages = sizeof(PackedTexts::PHRASE_PAGES);
  TEST_ASSERT_GREATER_THAN_UINT32(256, bytes);
  TEST_ASSERT_LESS_OR_EQUAL_UINT8(PackedTexts::PHRASE_LIMIT, PHRASE_COUNT);
  TEST_ASSERT_EQUAL_UINT32(bytes / 256 + 1, pages);
  TEST_ASSERT_EQUAL_UINT8(PackedTexts::PHRASE_PAGES_END, PackedTexts::PHRASE_PAGES[pages - 1]);
  for (size_t page = 1; page < pages; page++) {
    TEST_ASSERT_LESS_THAN_UINT8(PackedTexts::PHRASE_PAGES[page],
                                PackedTexts::PHRASE_PAGES[page - 1]);
  }
  TEST_ASSERT_EQUAL_PTR(phrases, PackedTexts::phraseAt(1));
  TEST_ASSERT_EQUAL_PTR(phrases + bytes, PackedTexts::phraseAt((uint8_t)(PHRASE_COUNT + 1)));
  for (uint8_t number = 1; number <= PHRASE_COUNT; number++) {
    const uint8_t* const begin = PackedTexts::phraseAt(number);
    const uint8_t* const end = PackedTexts::phraseAt((uint8_t)(number + 1));
    TEST_ASSERT_GREATER_OR_EQUAL_INT32(3, end - begin);
    TEST_ASSERT_LESS_OR_EQUAL_INT32(24, end - begin);
    for (const uint8_t* at = begin; at < end; at++) {
      TEST_ASSERT_NOT_EQUAL_UINT8(0, *at);
      TEST_ASSERT_NOT_EQUAL_UINT8(PackedTexts::PHRASE, *at);
    }
  }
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

namespace {

// The format as the host's vsnprintf() takes it: "%S" is a text in flash on
// the AVR, where the host has no flash.
void hostFormat(const char* text, char* out, size_t size) {
  size_t length = 0;
  for (const char* c = text; *c != '\0' && length + 1 < size; c++) {
    out[length++] = (*c == 'S' && c > text && c[-1] == '%') ? 's' : *c;
  }
  out[length] = '\0';
}

// formatPacked() on a packed format, and vsnprintf() on the text it was
// written as, with the same arguments, into `size` bytes: the same line.
void requireAsVsnprintf(const PlainText& entry, size_t size, ...) {
  char packed[300];
  char plain[300];
  char format[501];
  hostFormat(entry.text, format, sizeof(format));
  va_list one;
  va_list two;
  va_start(one, size);
  va_copy(two, one);
  VaArguments arguments = {&one};
  formatPacked(packed, size, packedOf(entry), arguments);
  vsnprintf(plain, size, format, two);
  va_end(two);
  va_end(one);
  TEST_ASSERT_EQUAL_STRING_MESSAGE(plain, packed, entry.text);
}

// The conversions of a text, by kind: 'u' for an unsigned int, 'l' for an
// unsigned long, 's' for a text; 0 for one of another kind.
uint8_t conversionsOf(const char* text, char* kinds, uint8_t room) {
  uint8_t count = 0;
  for (const char* c = strchr(text, '%'); c != nullptr; c = strchr(c + 1, '%')) {
    const char* letter = c + 1;
    bool isLong = false;
    while (*letter == '-' || *letter == 'l' || (*letter >= '0' && *letter <= '9')) {
      isLong = isLong || *letter == 'l';
      letter++;
    }
    char kind = 0;
    if (*letter == 's' || *letter == 'S') {
      kind = 's';
    } else if (*letter == 'u' || *letter == 'X' || *letter == 'x') {
      kind = isLong ? 'l' : 'u';
    }
    if (count < room) {
      kinds[count] = kind;
    }
    count++;
    c = letter;
  }
  return count;
}

}  // namespace

// Every format of the firmware whose conversions are all of one kind, with
// up to six arguments, formats as vsnprintf() formats its text - and cut
// short alike, in a line of 20 bytes.
void test_every_format_formats_as_vsnprintf() {
  uint16_t checked = 0;
  for (uint16_t i = 0; i < COUNT; i++) {
    char kinds[8];
    const uint8_t count = conversionsOf(PLAIN_TEXTS[i].text, kinds, sizeof(kinds));
    if (count == 0 || count > 6) {
      continue;
    }
    bool same = true;
    for (uint8_t k = 1; k < count; k++) {
      same = same && kinds[k] == kinds[0];
    }
    if (!same || kinds[0] == 0) {
      continue;
    }
    static const size_t SIZES[] = {255, 20};
    for (size_t size : SIZES) {
      if (kinds[0] == 'u') {
        requireAsVsnprintf(PLAIN_TEXTS[i], size, 0u, 7u, 0xBEEFu, 65535u, 42u, 0x12u);
      } else if (kinds[0] == 'l') {
        requireAsVsnprintf(PLAIN_TEXTS[i], size, 0ul, 70000ul, 0xDEADBEEFul, 1ul, 99ul, 4ul);
      } else {
        requireAsVsnprintf(PLAIN_TEXTS[i], size, "DRAM", "", "a longer text, with a comma", "Z19",
                           "x", "EI RAM");
      }
    }
    checked++;
  }
  TEST_ASSERT_GREATER_THAN_UINT16(20, checked);
}

// A line longer than the buffer is cut where vsnprintf() cuts it, in a
// conversion as in the text around it.
void test_a_long_line_is_cut_as_vsnprintf_cuts_it() {
  char longText[300];
  memset(longText, 'w', sizeof(longText) - 1);
  longText[sizeof(longText) - 1] = '\0';
  for (uint16_t i = 0; i < COUNT; i++) {
    char kinds[8];
    if (conversionsOf(PLAIN_TEXTS[i].text, kinds, sizeof(kinds)) == 1 && kinds[0] == 's') {
      for (size_t size = 1; size <= 255; size += 37) {
        requireAsVsnprintf(PLAIN_TEXTS[i], size, longText);
      }
      requireAsVsnprintf(PLAIN_TEXTS[i], 255, longText);
      return;
    }
  }
  TEST_FAIL_MESSAGE("no format with one text in it");
}

namespace {

// What a reader gives, to its end.
void readAll(SentenceReader& reader, char* out, size_t size) {
  size_t length = 0;
  for (char c = reader.next(); c != '\0' && length + 1 < size; c = reader.next()) {
    out[length++] = c;
  }
  out[length] = '\0';
}

const __FlashStringHelper* flash(const char* text) {
  return reinterpret_cast<const __FlashStringHelper*>(text);  // the host has one memory
}

}  // namespace

// A sentence is read as one text, its parts where they are - packed, in
// flash, in RAM - and its numbers as their digits (Sentence.h): Diagnosis's
// "NEXT:" line, put together from five parts with nothing copied.
void test_a_sentence_reads_its_parts_as_one_text() {
  char part[] = "Z19";
  Sentence sentence;
  sentence.add(TX("NEXT: "))
      .add(flash("ROM Detection"))
      .add(TX(" (RIGHT): decides "))
      .add((uint32_t)12)
      .add(TX(" faults"));
  SentenceReader reader(sentence);
  char out[80];
  readAll(reader, out, sizeof(out));
  TEST_ASSERT_EQUAL_STRING("NEXT: ROM Detection (RIGHT): decides 12 faults", out);
  TEST_ASSERT_EQUAL_CHAR('\0', reader.next());  // and the end again

  Sentence ram;
  ram.add(TX("Now at ")).add(part).add(TX(": it went with the chip."));
  SentenceReader again(ram);
  readAll(again, out, sizeof(out));
  TEST_ASSERT_EQUAL_STRING("Now at Z19: it went with the chip.", out);
}

// A number is its digits, from 0 to the largest count a RAM suite keeps; a
// part beyond Sentence::PARTS is left out, not written past the end.
void test_a_sentences_numbers_and_its_last_part() {
  const uint32_t numbers[] = {0, 7, 10, 65535, 4294967295u};
  const char* const digits[] = {"0", "7", "10", "65535", "4294967295"};
  for (uint8_t i = 0; i < 5; i++) {
    Sentence sentence;
    sentence.add(numbers[i]);
    SentenceReader reader(sentence);
    char out[16];
    readAll(reader, out, sizeof(out));
    TEST_ASSERT_EQUAL_STRING(digits[i], out);
  }
  Sentence full;
  for (uint8_t i = 0; i < Sentence::PARTS + 1; i++) {
    full.add((uint32_t)i);
  }
  TEST_ASSERT_EQUAL_UINT8(Sentence::PARTS, full.count());
  SentenceReader reader(full);
  char out[16];
  readAll(reader, out, sizeof(out));
  TEST_ASSERT_EQUAL_STRING("01234", out);
  // An empty sentence is an empty text.
  Sentence none;
  SentenceReader empty(none);
  TEST_ASSERT_EQUAL_CHAR('\0', empty.next());
}

// One text of each kind reads as it is.
void test_a_reader_of_one_text_reads_it_whole() {
  char out[40];
  SentenceReader packed(TX("Did not pass:"), Sentence::PACKED);
  readAll(packed, out, sizeof(out));
  TEST_ASSERT_EQUAL_STRING("Did not pass:", out);
  SentenceReader inFlash("Rev G", Sentence::FLASH);
  readAll(inFlash, out, sizeof(out));
  TEST_ASSERT_EQUAL_STRING("Rev G", out);
  SentenceReader inRam("Z19 with Z18 (4116)", Sentence::RAM);
  readAll(inRam, out, sizeof(out));
  TEST_ASSERT_EQUAL_STRING("Z19 with Z18 (4116)", out);
}

// Diagnosis's sentences break between their words on every panel, as the
// text they read as: "NEXT: ROM Detection (RIGHT): decides 12 faults" was
// printed in parts and broke at the character on 21 columns ("NEXT: ROM
// Detection (|RIGHT): decides 12 fa|ults").
void test_diagnosis_sentences_wrap_as_their_text_on_every_panel() {
  char with[] = "Z18";
  char offer[] = "Z19 with Z18 (4116)";
  for (uint8_t i = 0; i < Panels::COUNT; i++) {
    const uint8_t columns = (uint8_t)((Panels::ALL[i].width - 2) / 6);
    Sentence next;
    next.add(TX("NEXT: "))
        .add(flash("ROM Detection"))
        .add(TX(" (RIGHT): decides "))
        .add((uint32_t)12)
        .add(TX(" faults"));
    SentenceReader nextReader(next);
    requireSameLines(nextReader, "NEXT: ROM Detection (RIGHT): decides 12 faults", columns, 0);
    Sentence swap;
    swap.add(TX("SELECT: swap ")).add(offer);
    SentenceReader swapReader(swap);
    requireSameLines(swapReader, "SELECT: swap Z19 with Z18 (4116)", columns, 0);
    Sentence followed;
    followed.add(TX("Now at ")).add(with).add(TX(": it went with the chip."));
    SentenceReader followedReader(followed);
    requireSameLines(followedReader, "Now at Z18: it went with the chip.", columns, 2);
  }
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_the_compilers_hash_is_the_generators);
  RUN_TEST(test_every_text_unpacks_to_what_it_was_written_as);
  RUN_TEST(test_every_text_is_stored_shorter_and_once);
  RUN_TEST(test_a_reader_gives_the_end_again_after_the_end);
  RUN_TEST(test_a_phrase_reads_in_place_wherever_it_stands);
  RUN_TEST(test_the_phrases_lie_end_to_end_each_found_on_its_page);
  RUN_TEST(test_every_text_wraps_as_the_text_itself);
  RUN_TEST(test_the_window_breaks_awkward_texts_as_firstLineOf);
  RUN_TEST(test_every_format_formats_as_vsnprintf);
  RUN_TEST(test_a_long_line_is_cut_as_vsnprintf_cuts_it);
  RUN_TEST(test_a_sentence_reads_its_parts_as_one_text);
  RUN_TEST(test_a_sentences_numbers_and_its_last_part);
  RUN_TEST(test_a_reader_of_one_text_reads_it_whole);
  RUN_TEST(test_diagnosis_sentences_wrap_as_their_text_on_every_panel);
  return UNITY_END();
}
