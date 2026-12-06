#ifndef LEDGER_MAP_H
#define LEDGER_MAP_H

// One board of the judged ledger, as the board map and its link need it:
// the board's parts in the table's order with their states (MapLink.h),
// and the state of a part by its reference.
//
// The boards of a table: the main board and the keyboard on Rev G, the
// interface alone, or all three. The map's letter for each is permanent
// (MapLink.h): g, k, i.
//
// No Arduino dependency: test/test_map_link builds the links of the three
// tables on the evidence of a healthy machine.

#include <stdint.h>
#include <string.h>

#include "./FaultDictionary.h"
#include "./LedgerLog.h"
#include "./LedgerRead.h"
#include "./MapLink.h"

namespace Ledger {

const uint16_t MAP_LINK_SIZE = 160;  // the longest board's link, Rev G's, is about 120
const uint8_t NOT_IN_TABLE = 0xFF;

inline char mapLetterOf(uint8_t board) {
  return board == FaultDictionary::KEYBOARD              ? MapLink::KEYBOARD
         : board == FaultDictionary::EXPANSION_INTERFACE ? MapLink::EXPANSION_INTERFACE
                                                         : MapLink::MAIN_BOARD;
}

inline bool hasBoard(const FaultDictionary::Dictionary& dictionary, uint8_t board) {
  for (uint8_t i = 0; i < dictionary.partCount; i++) {
    FaultDictionary::Part part;
    FaultDictionary::partAt(dictionary, i, part);
    if (part.board == board) {
      return true;
    }
  }
  return false;
}

// The link of one board. False when it does not fit `size`.
inline bool mapLink(const FaultDictionary::Dictionary& dictionary, const Judged& judged,
                    uint8_t board, char* out, uint16_t size) {
  MapLink::Builder link(out, size);
  link.begin(mapLetterOf(board));
  for (uint8_t pass = 0; pass < 2; pass++) {
    if (pass == 1) {
      link.states();
    }
    for (uint8_t i = 0; i < dictionary.partCount; i++) {
      FaultDictionary::Part part;
      FaultDictionary::partAt(dictionary, i, part);
      if (part.board != board) {
        continue;
      }
      if (pass == 0) {
        link.part(part.ref);
      } else {
        link.state(judged.states[i]);
      }
    }
  }
  return link.end();
}

// The ledger's last lines in the log, "Ledger: map <link>", one for each
// board of the table, written through `put` - the firmware's log
// (Ledger.cpp) and the replay of a log (scripts/diagnosis/LedgerReplay.h)
// alike. The 128x64 panels show no map: this is how their ledger has one.
const uint8_t MAP_LINE_PREFIX = 12;  // "Ledger: map "

inline void mapLines(const FaultDictionary::Dictionary& dictionary, const Judged& judged,
                     void (*put)(Level level, const char* text)) {
  for (uint8_t board = 0; board < FaultDictionary::BOARD_COUNT; board++) {
    char line[MAP_LINE_PREFIX + MAP_LINK_SIZE];
    memcpy_P(line, LEDGER_P("Ledger: map "), MAP_LINE_PREFIX);
    if (hasBoard(dictionary, board) &&
        mapLink(dictionary, judged, board, line + MAP_LINE_PREFIX, MAP_LINK_SIZE)) {
      put(Level::INFO, line);
    }
  }
}

// The state of the part with this reference on this board, or NOT_IN_TABLE
// - R50 is on the Rev G alone, not on the Rev G with an interface.
inline uint8_t stateOfPart(const FaultDictionary::Dictionary& dictionary, const Judged& judged,
                           uint8_t board, const char* ref) {
  for (uint8_t i = 0; i < dictionary.partCount; i++) {
    FaultDictionary::Part part;
    FaultDictionary::partAt(dictionary, i, part);
    if (part.board == board && strncmp(part.ref, ref, sizeof(part.ref)) == 0) {
      return judged.states[i];
    }
  }
  return NOT_IN_TABLE;
}

}  // namespace Ledger

#endif  // LEDGER_MAP_H
