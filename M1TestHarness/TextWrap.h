#ifndef TEXT_WRAP_H
#define TEXT_WRAP_H

// Breaking a text into display lines between its words.
//
// The console of the library wraps at the character. A sentence that is
// split by hand into lines for one display width breaks inside a word on
// every narrower display, and the panels the harness runs on show between
// 21 and 79 characters to the line. A text that is handed over whole is
// broken here for the width there is; printWrapped() in Texts.h prints it.
//
// No Arduino dependency (FlashData.h stands in for flash access on the
// host): the host tests in test/test_text_wrap run this.

#include <stdint.h>

#include "./FlashData.h"

namespace TextWrap {

// One line of a text: `length` characters to print, and `next`, how far to
// move on in the text for the line after it. `next` skips the space or the
// line break the line ended at.
struct Line {
  uint8_t length;
  uint8_t next;
};

// The first line of a text on a display `columns` characters wide: as many
// whole words as fit. read(i) is character i of the text, from where the line
// begins; it is read up to `columns` characters ahead, then on past the
// spaces after the line, and the end is a '\0'.
//
// - A '\n' in the text ends the line there.
// - A word that is longer than the line is cut at the edge, as the console
//   would cut it.
// - The spaces a line is broken at are not printed.
//
// For a text that is not empty, `next` is at least 1.
template <typename Read>
inline Line firstLineAt(Read& read, uint8_t columns) {
  Line line;
  if (columns == 0) {
    columns = 1;
  }

  uint8_t lastSpace = 0;  // where the last space in the line is; 0: none yet
  uint8_t i = 0;
  for (;; i++) {
    const char c = read(i);
    if (c == '\0') {
      line.length = i;
      line.next = i;
      return line;
    }
    if (c == '\n') {
      line.length = i;
      line.next = (uint8_t)(i + 1);
      return line;
    }
    if (i == columns) {
      break;  // this character does not fit any more
    }
    if (c == ' ') {
      lastSpace = i;
    }
  }

  // The line is full, and text[i] is the first character that does not fit.
  if (read(i) == ' ') {
    line.length = i;  // the line ends with a whole word
  } else if (lastSpace > 0) {
    line.length = lastSpace;  // go back to the end of the last whole word
  } else {
    line.length = i;  // one word, longer than the line: cut it
    line.next = i;
    return line;
  }

  // Not printed: the spaces before the break, and those after it.
  while (line.length > 0 && read((uint8_t)(line.length - 1)) == ' ') {
    line.length--;
  }
  uint8_t next = line.length;
  while (read(next) == ' ') {
    next++;
  }
  line.next = next;
  return line;
}

// The first line of `text` (terminated) on a display `columns` characters
// wide. read(p) is the character at p: in flash or in RAM.
template <typename Read>
inline Line firstLineOf(const char* text, uint8_t columns, Read read) {
  auto at = [&](uint8_t i) { return read(text + i); };
  return firstLineAt(at, columns);
}

// How many lines `text` takes on a display `columns` characters wide.
template <typename Read>
inline uint8_t lineCountOf(const char* text, uint8_t columns, Read read) {
  uint8_t lines = 0;
  for (uint16_t at = 0; read(text + at) != '\0'; lines++) {
    at = (uint16_t)(at + firstLineOf(text + at, columns, read).next);
  }
  return lines;
}

// Where line `line` of `text` begins, counted from 0: the end of the text
// when it has fewer lines.
template <typename Read>
inline uint16_t offsetOfLineOf(const char* text, uint8_t columns, uint8_t line, Read read) {
  uint16_t at = 0;
  for (uint8_t i = 0; i < line && read(text + at) != '\0'; i++) {
    at = (uint16_t)(at + firstLineOf(text + at, columns, read).next);
  }
  return at;
}

// A text that is read forward, a character at a time - source.next(), '\0'
// at the end and after it - as firstLineAt() reads it: by offset from where
// the line being broken begins. The characters read are kept in `chars`,
// `room` of them from where the line begins; printWrapped() makes that the
// line's place in what it prints, so they are printed from there.
//
// firstLineAt() reads up to `columns` characters ahead, which `room` has to
// hold, and then on past the spaces after a line, one at a time: of those,
// only the last one read can be beyond the room, and it is kept apart.
template <typename Source>
class Window {
 public:
  Window(Source& source, char* chars, uint8_t room)
      : _source(source), _chars(chars), _room(room), _filled(0), _last(0) {}

  char operator()(uint8_t offset) {
    while (_filled <= offset) {
      _last = _source.next();
      if (_filled < _room) {
        _chars[_filled] = _last;
      }
      _filled++;
    }
    return offset < _room ? _chars[offset] : _last;
  }

  // The next line begins `count` characters on.
  void advance(uint8_t count) {
    uint8_t kept = 0;
    for (uint8_t from = count; from < _filled; from++) {
      _chars[kept++] = from < _room ? _chars[from] : _last;
    }
    _filled = kept;
  }

 private:
  Source& _source;
  char* _chars;
  uint8_t _room;
  uint8_t _filled;  // how many characters from the start of the line are read
  char _last;       // the last of them
};

inline char flashChar(const char* at) {
  return (char)pgm_read_byte(at);
}

inline char ramChar(const char* at) {
  return *at;
}

inline Line firstLine(const char* text, uint8_t columns) {
  return firstLineOf(text, columns, flashChar);
}

// The same for a text in RAM: one with numbers in it, put together at run
// time.
inline Line firstLineInRam(const char* text, uint8_t columns) {
  return firstLineOf(text, columns, ramChar);
}

}  // namespace TextWrap

#endif  // TEXT_WRAP_H
