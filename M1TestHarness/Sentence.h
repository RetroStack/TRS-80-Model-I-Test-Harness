#ifndef SENTENCE_H
#define SENTENCE_H

// A sentence put together from parts - packed texts, texts in flash or in
// RAM, and numbers - that printWrapped() (Texts.h) breaks into lines as
// one: "NEXT: ", a test's name, " (RIGHT): decides ", 12 and " faults". The
// parts are read where they are, a character at a time, and nothing is
// copied: Diagnosis prints its sentences while Ledger::read() is deep in the
// stack, where a line put together in a buffer once cost the 128x64 images
// their margin (1.6.1).
//
// No Arduino dependency (FlashData.h stands in for flash access on the
// host): test/test_packed_text reads sentences through this.

#include <stdint.h>

#include "./FlashData.h"
#include "./PackedText.h"

class __FlashStringHelper;

class Sentence {
 public:
  // Parts beyond these are left out.
  static const uint8_t PARTS = 5;

  enum Kind : uint8_t { FLASH, RAM, PACKED, NUMBER };

  struct Part {
    union {
      const void* text;
      uint32_t number;
    };
    Kind kind;
  };

  Sentence() : _count(0) {}

  Sentence& add(PackedText text) {
    return _addText(PACKED, text);
  }
  Sentence& add(const __FlashStringHelper* text) {
    return _addText(FLASH, text);
  }
  Sentence& add(const char* text) {
    return _addText(RAM, text);
  }
  Sentence& add(uint32_t number) {
    return _addNumber(number);
  }

  uint8_t count() const {
    return _count;
  }
  const Part& part(uint8_t index) const {
    return _parts[index];
  }

 private:
  // Not inlined, nor is _addNumber(): a sentence is put together in many
  // places, a part at a time.
  __attribute__((noinline)) Sentence& _addText(Kind kind, const void* text) {
    if (_count < PARTS) {
      Part& part = _parts[_count++];
      part.kind = kind;
      part.text = text;
    }
    return *this;
  }
  __attribute__((noinline)) Sentence& _addNumber(uint32_t number) {
    if (_count < PARTS) {
      Part& part = _parts[_count++];
      part.kind = NUMBER;
      part.number = number;
    }
    return *this;
  }

  Part _parts[PARTS];
  uint8_t _count;
};

// A text read forward a character at a time: one text in flash, in RAM or
// packed, or a sentence of them. next() is the next character; '\0' at the
// end, and again after it. What printWrapped() breaks into lines: one kind
// of reader for them all, so that the line breaker is in the firmware once.
class SentenceReader {
 public:
  // One text, of the kind given.
  SentenceReader(const void* text, Sentence::Kind kind)
      : _plain((const char*)text),
        _packed((PackedText)text),
        _sentence(nullptr),
        _part(0),
        _kind(kind) {}

  // A sentence: the reader starts on an empty text and takes up the parts
  // in turn.
  explicit SentenceReader(const Sentence& sentence)
      : _plain(""), _packed(nullptr), _sentence(&sentence), _part(0), _kind(Sentence::RAM) {}

  // Not inlined: one copy for every reader.
  __attribute__((noinline)) char next() {
    for (;;) {
      char c;
      if (_kind == Sentence::PACKED) {
        c = _packed.next();
      } else {
        c = _kind == Sentence::FLASH ? (char)pgm_read_byte(_plain) : *_plain;
        if (c != '\0') {
          _plain++;
        }
      }
      if (c != '\0' || _sentence == nullptr || _part >= _sentence->count()) {
        return c;
      }
      _begin(_sentence->part(_part++));
    }
  }

 private:
  // A number is read as its digits, which it is written into here.
  void _begin(const Sentence::Part& part) {
    _kind = part.kind;
    if (_kind == Sentence::PACKED) {
      _packed = TextReader((PackedText)part.text);
    } else if (_kind != Sentence::NUMBER) {
      _plain = (const char*)part.text;
    } else {
      char* at = _digits + sizeof(_digits) - 1;
      *at = '\0';
      uint32_t number = part.number;
      do {
        *--at = (char)('0' + number % 10);
        number /= 10;
      } while (number != 0);
      _plain = at;
      _kind = Sentence::RAM;
    }
  }

  const char* _plain;
  TextReader _packed;
  const Sentence* _sentence;
  uint8_t _part;  // the next part of the sentence
  Sentence::Kind _kind;
  char _digits[11];  // a number's, up to 4294967295
};

#endif  // SENTENCE_H
