#ifndef BRIDGED_LINES_H
#define BRIDGED_LINES_H

// The lines the last Bus Check found following each other (Crosstalk.h),
// kept beside the lines it found held (HeldLines.h): how many pairs, and the
// first two by their lines.
//
// The parts ledger does not judge them: no part of the fault model is a
// bridge on the connector, and the check has yet to be confirmed on a
// machine known to be good. But it says them - Diagnosis, the ledger's log
// and the report - for a bridge reads as no stuck line: with D3 and D4
// bridged the bus check's own probes pass, HW Detection's then fail on bits
// 3 and 4, and the ledger suspects chips for it. A bridge gates no screen,
// as a held line does: that is a later decision (TODO.md).
//
// No Arduino dependency: test/test_bridged_lines runs it.

#include <stdint.h>

#include "./Crosstalk.h"
#include "./LineList.h"
#include "./TextBuilder.h"

namespace BridgedLines {

// The pairs kept by their lines; the others are counted.
const uint8_t KEPT = 2;

// The count of a record where no crosstalk check has run: none since the
// start or since the evidence was cleared, or the last Bus Check did not get
// as far - skipped, stopped at TEST*, or lines stuck.
const uint8_t NOT_RUN = 0xFF;

struct Record {
  uint8_t count;  // the pairs the check found, at most Crosstalk::MAX_PAIRS; or NOT_RUN
  bool more;      // it found more than it lists
  Crosstalk::Pair first[KEPT];
};
static_assert(Crosstalk::MAX_PAIRS < NOT_RUN, "a count is never NOT_RUN");

inline Record notRun() {
  const Record record = {NOT_RUN, false, {{0, 0}, {0, 0}}};
  return record;
}

// What a crosstalk check that has run leaves for the ledger.
inline Record of(const Crosstalk::Result& result) {
  Record record = notRun();
  record.count = result.count;
  record.more = result.more;
  for (uint8_t i = 0; i < KEPT && i < result.count; i++) {
    record.first[i] = result.pairs[i];
  }
  return record;
}

// The pairs found: none where none was, or where no check has run.
inline uint8_t pairs(const Record& record) {
  return record.count == NOT_RUN ? 0 : record.count;
}

// The longest text of a record: two pairs of the longest names, and the
// count of the others.
const uint8_t TEXT_SIZE =
    KEPT * (2 * LineList::MAX_NAME_LENGTH + 1) + 2 + sizeof(" +6 or more") - 1 + 1;

// The text of a record, added to `text`: the pairs kept, each line by its
// name, and how many more were found - "D3 D4", "D3 D4, A5 WR* +1", "+6 or
// more" where the check found more than it lists - or "none", or "not run".
// Not inlined: one copy for the ledger's log and the report, and its name's
// buffer off the frame of the ledger's BEGIN line, the deepest there is.
__attribute__((noinline)) inline void describe(const Record& record, TextBuilder& text) {
  // In flash, as every text of the firmware: a literal would be copied to
  // RAM. The comma's blank is the one between two lines.
  static constexpr char NOT_RUN_TEXT[] PROGMEM = "not run";
  static constexpr char NONE_TEXT[] PROGMEM = "none";
  static constexpr char COMMA[] PROGMEM = ", ";
  static constexpr char PLUS[] PROGMEM = " +";
  static constexpr char MORE_TEXT[] PROGMEM = " or more";
  if (record.count == NOT_RUN || record.count == 0) {
    text.addFlash(record.count == 0 ? NONE_TEXT : NOT_RUN_TEXT);
    return;
  }
  char name[LineList::MAX_NAME_LENGTH + 1];
  const uint8_t shown = record.count < KEPT ? record.count : KEPT;
  for (uint8_t i = 0; i < 2 * shown; i++) {
    if (i != 0) {
      text.addFlash(i % 2 == 0 ? COMMA : COMMA + 1);
    }
    const Crosstalk::Pair& pair = record.first[i / 2];
    Crosstalk::lineName(i % 2 == 0 ? pair.a : pair.b, name);
    text.add(name);
  }
  if (record.count > KEPT) {
    text.addFlash(PLUS);
    text.number((uint16_t)(record.count - KEPT));
  }
  if (record.more) {
    text.addFlash(MORE_TEXT);
  }
}

}  // namespace BridgedLines

#endif  // BRIDGED_LINES_H
