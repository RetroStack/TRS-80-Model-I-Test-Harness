#ifndef LEDGER_TEXT_H
#define LEDGER_TEXT_H

// The words of the parts ledger: what a failed probe means, and a list of
// parts short enough to read.
//
// No Arduino dependency: test/test_ledger_text.

#include <stdint.h>
#include <string.h>

#include "./Diagnosis.h"
#include "./FaultDictionary.h"
#include "./FlashData.h"
#include "./FlashList.h"
#include "./LineList.h"
#include "./PartRef.h"
#include "./Probes.h"
#include "./TextBuilder.h"

namespace LedgerText {

// ---------------------------------------------------------------------------
// The states of the parts
// ---------------------------------------------------------------------------

// A state's word on the Diagnosis page and in the board map's legend
// (BoardMap.h), by Diagnosis::PartState: one list, so that the two name a
// state alike. The log and the parts page write the states in capitals
// (LedgerLog.h). In a function: one copy, whichever sources read it.
inline const char* stateWord(Diagnosis::PartState state) {
  static constexpr char WORDS[] PROGMEM =
      "Suspect\0"
      "Undecided\0"
      "Not tested\0"
      "Partly\0"
      "Tested good\0"
      "Seen working\0"
      "By eye\0"
      "Out of reach\0";
  static_assert(FlashList::entries(WORDS) == (uint8_t)Diagnosis::PartState::COUNT,
                "a word for each state, in the order of Diagnosis::PartState");
  return FlashList::nth(WORDS, (uint8_t)state);
}

// ---------------------------------------------------------------------------
// What a failed probe means
// ---------------------------------------------------------------------------

// The driven levels in upper case, as Bus Check writes them (conventions 2.1).
const char HELD_HIGH[] PROGMEM = " held HIGH";
const char HELD_LOW[] PROGMEM = " held LOW";
const char OTHER_NAMES[] PROGMEM =
    "TEST* LOW at rest\0TEST* does not go LOW\0WAIT* held LOW\0INT* held LOW\0INT_ACK* held "
    "LOW\0SYS_RES* held LOW\0";
const char ROM_AREA_TEXT[] PROGMEM = "ROM ";
const char ROM_WRONG[] PROGMEM = " wrong";
const char ROM_SILENT[] PROGMEM = "ROM does not drive";
const char VRAM_BIT[] PROGMEM = "VRAM bit ";
const char DRAM_TEXT[] PROGMEM = "DRAM ";
const char BIT_TEXT[] PROGMEM = " bit ";
const char MODE_TEXT[] PROGMEM = "mode latch";
const char CASSETTE_TEXT[] PROGMEM = "cassette flip-flop";
const char KEY_TEXT[] PROGMEM = "key down, bit ";
const char GAP_TEXT[] PROGMEM = "3000-37DF answers";
const char GAP_3400_TEXT[] PROGMEM = "3400-37DF answers";
const char EI_TEXTS[] PROGMEM =
    "EI clock bit stays 1\0EI clock bit stays 0\0EI clock not at 37F0\0EI clock bit not "
    "kept\0EI decode incomplete\0INT* not pulled LOW\0INT* not let go\0EI clock not 40 Hz\0EI "
    "A11 A14 A15 decode\0";
// EI_FLOPPY's, less the drives and the printer's bits, which are numbered.
const char FDC_TEXTS[] PROGMEM =
    "FDC status wrong\0FDC bits 0-3 lost\0FDC bits 4-7 lost\0FDC registers mixed\0motor timer too "
    "short\0motor timer stays on\0write reaches 37E0\0";
const char DRIVE_TEXT[] PROGMEM = "drive ";
const char NO_READY[] PROGMEM = " no READY";
const char PRINTER_TEXT[] PROGMEM = "printer D";
const char NOT_BACK[] PROGMEM = " not back";
const char KEY_ROW_TEXT[] PROGMEM = "key row ";
const char KEY_COLUMN_TEXT[] PROGMEM = "key column ";
const char DEAD[] PROGMEM = " dead";

// The n-th of several texts that follow each other in flash, each ended.
using FlashList::nth;

// What it means that this probe failed: "D3 held LOW", "DRAM 4000 bit 3".
// At most 21 characters.
const uint8_t FAILURE_SIZE = 22;

inline void failure(uint8_t probe, char* out, uint8_t size) {
  TextBuilder text(out, size);
  uint8_t index = 0;
  const Probes::Group group = Probes::groupOf(probe, index);
  switch (group) {
    case Probes::DATA_NOT_HIGH:
    case Probes::DATA_NOT_LOW:
      text.add('D');
      text.number(index);
      text.addFlash(group == Probes::DATA_NOT_HIGH ? HELD_HIGH : HELD_LOW);
      break;
    case Probes::ADDRESS_NOT_HIGH:
    case Probes::ADDRESS_NOT_LOW:
      text.add('A');
      text.number(index);
      text.addFlash(group == Probes::ADDRESS_NOT_HIGH ? HELD_HIGH : HELD_LOW);
      break;
    case Probes::CONTROL_NOT_HIGH:
    case Probes::CONTROL_NOT_LOW:  // RAS* to OUT*, numbered as ControlLine (ControlLine.h)
      text.addFlash(nth(LineList::controlLineNames(), index));
      text.addFlash(group == Probes::CONTROL_NOT_HIGH ? HELD_HIGH : HELD_LOW);
      break;
    case Probes::OTHER_LINE:
      text.addFlash(nth(OTHER_NAMES, index));
      break;
    case Probes::ROM_AREA:
      text.addFlash(ROM_AREA_TEXT);
      text.add((char)('A' + index));
      text.addFlash(ROM_WRONG);
      break;
    case Probes::ROM_DRIVEN:
      text.addFlash(ROM_SILENT);
      break;
    case Probes::VIDEO_BIT:
      text.addFlash(VRAM_BIT);
      text.number(index);
      break;
    case Probes::DRAM_BIT:
      text.addFlash(DRAM_TEXT);
      text.hex4((uint16_t)(Probes::DRAM + (index / 8) * Probes::DRAM_BANK_BYTES));
      text.addFlash(BIT_TEXT);
      text.number(index % 8);
      break;
    case Probes::MODE_LATCH:
      text.addFlash(MODE_TEXT);
      break;
    case Probes::CASSETTE_LATCH:
      text.addFlash(CASSETTE_TEXT);
      break;
    case Probes::KEYBOARD_REST:
      text.addFlash(KEY_TEXT);
      text.number(index);
      break;
    case Probes::GAP_3000:
      text.addFlash(GAP_TEXT);
      break;
    case Probes::GAP_3400:
      text.addFlash(GAP_3400_TEXT);
      break;
    case Probes::EI_FLOPPY:
      if (index >= Probes::FDC_DRIVE_0 && index <= Probes::FDC_DRIVE_3) {
        text.addFlash(DRIVE_TEXT);
        text.number((uint8_t)(index - Probes::FDC_DRIVE_0));
        text.addFlash(NO_READY);
      } else if (index >= Probes::PRINTER_LOOP_0) {
        text.addFlash(PRINTER_TEXT);
        text.number((uint8_t)(index - Probes::PRINTER_LOOP_0));
        text.addFlash(NOT_BACK);
      } else {
        text.addFlash(nth(FDC_TEXTS, index < Probes::FDC_DRIVE_0 ? index : (uint8_t)(index - 4)));
      }
      break;
    case Probes::KEY_ROW:
    case Probes::KEY_COLUMN:
      text.addFlash(Probes::groupOf(probe, index) == Probes::KEY_ROW ? KEY_ROW_TEXT
                                                                     : KEY_COLUMN_TEXT);
      text.number(index);
      text.addFlash(DEAD);
      break;
    default:
      text.addFlash(nth(EI_TEXTS, index));
      break;
  }
}

// A set of failed probes in one line: the first of them by name, and how
// many more there are: "D7 held LOW +7".
inline void failures(const Probes::Set& set, char* out, uint8_t size) {
  uint8_t count = 0;
  int16_t first = -1;
  for (uint8_t probe = 0; probe < Probes::COUNT; probe++) {
    if (set.has(probe)) {
      count++;
      first = first < 0 ? probe : first;
    }
  }
  out[0] = '\0';
  if (first < 0) {
    return;
  }
  failure((uint8_t)first, out, size);
  if (count > 1) {
    const uint8_t length = (uint8_t)strlen(out);
    TextBuilder text(out + length, (uint8_t)(size - length));
    text.add(' ');
    text.add('+');
    text.number((uint16_t)(count - 1));
  }
}

// ---------------------------------------------------------------------------
// A list of parts
// ---------------------------------------------------------------------------

const char BOARD_PREFIXES[] PROGMEM = "\0kb.\0ei.\0";

// Parts that follow each other as one word: Z13, Z14, Z15 are "Z13-15".
// Fed the parts of a list in the order of the dictionary; whenever a word
// is finished it is handed out.
//
//   Runs runs;
//   for each part of the list:
//     if (runs.add(part, word, sizeof(word))) print(word);
//   if (runs.end(word, sizeof(word))) print(word);
const uint8_t WORD_SIZE = 16;  // "kb.SW100-165" and its end

struct Runs {
  char prefix[FaultDictionary::REF_SIZE];  // the letters: "Z", "SW"
  uint8_t board;
  uint16_t first;
  uint16_t last;
  bool open;
  bool numberless;  // the open word is a reference without a number

  Runs() : board(0), first(0), last(0), open(false), numberless(false) {
    prefix[0] = '\0';
  }

  // The letters and the number of a reference (PartRef.h). False for a
  // reference without a number, which is never part of a run: add() keeps
  // it whole.
  static bool split(const char* ref, char* letters, uint16_t& number) {
    return PartRef::split(ref, letters, number);
  }

  // Takes the next part. True when a word is finished and in `out`.
  bool add(const FaultDictionary::Part& part, char* out, uint8_t size) {
    char letters[FaultDictionary::REF_SIZE];
    uint16_t number = 0;
    const bool numbered = split(part.ref, letters, number);
    if (open && numbered && part.board == board && strcmp(letters, prefix) == 0 &&
        number == (uint16_t)(last + 1)) {
      last = number;
      return false;
    }
    const bool finished = end(out, size);
    strcpy(prefix, numbered ? letters : part.ref);
    board = part.board;
    first = number;
    last = number;
    open = true;
    numberless = !numbered;
    return finished;
  }

  // The word that is still open, if there is one.
  bool end(char* out, uint8_t size) {
    if (!open) {
      return false;
    }
    TextBuilder text(out, size);
    text.addFlash(nth(BOARD_PREFIXES, board));
    text.add(prefix);
    if (!numberless) {
      text.number(first);
      if (last != first) {
        text.add('-');
        text.number(last);
      }
    }
    open = false;
    return true;
  }
};

// One part by name, with its board: "Z19", "kb.Z4".
inline void partName(const FaultDictionary::Part& part, char* out, uint8_t size) {
  TextBuilder text(out, size);
  text.addFlash(nth(BOARD_PREFIXES, part.board));
  text.add(part.ref);
}

}  // namespace LedgerText

#endif  // LEDGER_TEXT_H
