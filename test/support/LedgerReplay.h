#ifndef LEDGER_REPLAY_H
#define LEDGER_REPLAY_H

// A ledger of a serial log, read back and computed again: its evidence lines
// (M1TestHarness/LedgerLog.h, 1.6.0 and later) and the names on its BEGIN
// line are parsed, and the ledger is computed from the tables and rules of
// this tree and written as the harness writes it. The lines Bus Check found
// following each other (bridges=, and the "Ledger: bridged" line, 1.8.0) are
// evidence too: said, not judged, so not computed again. Evidence lines it cannot
// read - of 1.3.0 to 1.5.x, whose probes were others, or garbled in the
// capture - are refused with the reason. scripts/diagnosis/replay.cpp is the
// tool, test/test_ledger_replay its test. Host only.

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <istream>
#include <string>
#include <vector>

#include "LedgerLog.h"
#include "LedgerMap.h"
#include "LedgerRead.h"
#include "LedgerTables.h"

namespace LedgerReplay {

// A ledger as a log has it.
struct Recorded {
  bool found = false;  // a ledger with its evidence, BEGIN to END, to replay
  // Why the last ledger with evidence lines cannot be replayed, as the tool
  // says it; empty where it can, or where the log has none.
  std::string why;
  uint8_t target = 0;  // Target::Kind
  uint8_t board = 0;   // BoardRevision
  Diagnosis::Evidence evidence;
  // picture=2 (1.8.0): the picture was judged wrong, which the evidence does
  // not keep; the ledger then names the parts to look at.
  bool pictureWrong = false;
  uint16_t results = 0;  // a bit per TestArea with a result from its last run
  uint16_t areas = 0;    // a bit per TestArea that has recorded something
  // The pairs of lines the last Bus Check found following each other
  // (bridges=, 1.8.0; 0 in an older log), and the line that names them.
  uint8_t bridges = 0;
  std::string bridged;
  SwapCheck::Swap swap;
  std::string targetName;  // as the BEGIN line names them
  std::string boardName;
  // Its lines from the first after the evidence to the last before END,
  // each from its level on: "[ERR ] Ledger: suspect Z19 ...".
  std::vector<std::string> lines;
  // Whether a "Ledger: map" line is among them: every ledger with a table
  // ends with them since 1.6.0, but the system report's only since 1.8.0.
  bool mapped = false;

  Recorded() {
    evidence.clear();
    swap.clear();
  }
};

// A set of probes in the log: Probes::Set::BYTES bytes, two hexadecimal
// digits each (40 since 1.6.0). A log of 1.3.0 to 1.5.x has 32: 128 probes,
// numbered otherwise, which no table of this tree reads.
const size_t SET_DIGITS = 2 * Probes::Set::BYTES;
const size_t SET_DIGITS_BEFORE_1_6_0 = 32;

// `why`, where no reason was given before; false.
inline bool refuse(Recorded& out, const std::string& why) {
  if (out.why.empty()) {
    out.why = why;
  }
  return false;
}

inline bool malformed(Recorded& out, const std::string& reason) {
  return refuse(out, "the ledger's evidence line is malformed (" + reason +
                         "; a character lost in the capture?)");
}

// The text after `key` up to the next blank, or to the end.
inline std::string field(const std::string& line, const char* key) {
  const size_t at = line.find(key);
  if (at == std::string::npos) {
    return std::string();
  }
  const size_t from = at + strlen(key);
  const size_t to = line.find(' ', from);
  return line.substr(from, to == std::string::npos ? std::string::npos : to - from);
}

inline uint8_t hexValue(char digit) {
  return (uint8_t)(digit <= '9' ? digit - '0' : (digit | 0x20) - 'a' + 10);
}

// The set after `key` (" passed="), the first byte first: exactly SET_DIGITS
// hexadecimal digits, or a reason in `out`.
inline bool parseSet(const std::string& line, const char* key, Probes::Set& set, Recorded& out) {
  const std::string text = field(line, key);
  const std::string name = key + 1;  // without its blank
  for (const char digit : text) {
    if (!isxdigit((unsigned char)digit)) {
      return malformed(out, name + " has '" + digit + "', no hexadecimal digit");
    }
  }
  if (text.size() == SET_DIGITS_BEFORE_1_6_0) {
    return refuse(out,
                  "a log of 1.5.0 or earlier (sets of 32 digits, 40 since 1.6.0): replay "
                  "with that version's tool");
  }
  if (text.size() != SET_DIGITS) {
    return malformed(out, name + " has " + std::to_string(text.size()) + " digits, not " +
                              std::to_string(SET_DIGITS));
  }
  for (uint8_t i = 0; i < Probes::Set::BYTES; i++) {
    set.bits[i] = (uint8_t)(hexValue(text[2 * i]) << 4 | hexValue(text[2 * i + 1]));
  }
  return true;
}

// A part's number from the swap line: one byte.
inline bool partNumber(unsigned value, const std::string& name, uint8_t& part, Recorded& out) {
  if (value > 0xFF) {
    return malformed(out, "the swap's " + name + std::to_string(value) +
                              " is past the 255 parts a table has at most");
  }
  part = (uint8_t)value;
  return true;
}

inline bool parseEvidence(const std::string& line, Recorded& out) {
  unsigned target, board, ran, picture, results, areas;
  const size_t at = line.find("Ledger: evidence target=");
  if (at == std::string::npos ||
      sscanf(line.c_str() + at,
             "Ledger: evidence target=%u board=%u ran=%u picture=%u results=%X areas=%X", &target,
             &board, &ran, &picture, &results, &areas) != 6) {
    return malformed(out, "target= to areas= do not read");
  }
  if (picture > 2) {
    return malformed(out, "picture=" + std::to_string(picture) + " is none of 0, 1 and 2");
  }
  out.target = (uint8_t)target;
  out.board = (uint8_t)board;
  out.evidence.machineRan = ran != 0;
  // 0 none, 1 right, 2 wrong (1.8.0; before, 0 or 1).
  out.evidence.pictureGood = picture == 1;
  out.pictureWrong = picture == 2;
  out.results = (uint16_t)results;
  out.areas = (uint16_t)areas;
  // After areas= since 1.8.0, and not in an older log: none known.
  const std::string bridges = field(line, " bridges=");
  if (!bridges.empty() &&
      (bridges.size() > 3 || bridges.find_first_not_of("0123456789") != std::string::npos ||
       atoi(bridges.c_str()) > Crosstalk::MAX_PAIRS)) {
    return malformed(out, "bridges=" + bridges + " is no count of up to " +
                              std::to_string(Crosstalk::MAX_PAIRS) + " pairs");
  }
  out.bridges = (uint8_t)atoi(bridges.c_str());
  return parseSet(line, " passed=", out.evidence.passed, out) &&
         parseSet(line, " failed=", out.evidence.failed, out);
}

// The swap line, after the evidence line. Its parts are held to the table
// when the ledger ends (swapInTable()).
inline bool parseSwap(const std::string& line, Recorded& out) {
  unsigned pending, from, with, areas;
  const size_t at = line.find("Ledger: evidence swap ");
  if (at == std::string::npos ||
      sscanf(line.c_str() + at, "Ledger: evidence swap pending=%u from=%u with=%u areas=%X",
             &pending, &from, &with, &areas) != 4) {
    return malformed(out, "the swap's pending= to areas= do not read");
  }
  out.swap.pending = pending != 0;
  out.swap.areasFailedBefore = (uint16_t)areas;
  if (!partNumber(from, "from=", out.swap.from, out) ||
      !partNumber(with, "with=", out.swap.with, out) ||
      !parseSet(line, " ran=", out.swap.ranBefore, out) ||
      !parseSet(line, " failed=", out.swap.failedBefore, out)) {
    return false;
  }
  // "-", or up to CLEARED_MAX part numbers with a comma between them.
  out.swap.clearedCount = 0;
  const std::string cleared = field(line, " cleared=");
  if (cleared == "-") {
    return true;
  }
  size_t next = 0;
  for (;;) {
    const size_t comma = cleared.find(',', next);
    const std::string number =
        cleared.substr(next, comma == std::string::npos ? std::string::npos : comma - next);
    if (number.empty() || number.size() > 3 ||
        number.find_first_not_of("0123456789") != std::string::npos ||
        out.swap.clearedCount == SwapCheck::CLEARED_MAX) {
      return malformed(out, "the swap's cleared=" + cleared + " is neither \"-\" nor up to " +
                                std::to_string(SwapCheck::CLEARED_MAX) + " part numbers");
    }
    if (!partNumber((unsigned)atoi(number.c_str()), "cleared ",
                    out.swap.cleared[out.swap.clearedCount], out)) {
      return false;
    }
    out.swap.clearedCount++;
    if (comma == std::string::npos) {
      return true;
    }
    next = comma + 1;
  }
}

// The swap's parts on the table the ledger is computed on: a part past its
// end would be read from beyond the table. A ledger without a table reads
// no swap.
inline bool swapInTable(Recorded& out) {
  FaultDictionary::Dictionary dictionary;
  if (!Ledger::tableFor((Target::Kind)out.target, (BoardRevision)out.board, dictionary)) {
    return true;
  }
  const SwapCheck::Swap& swap = out.swap;
  uint8_t parts[2 + SwapCheck::CLEARED_MAX];
  uint8_t count = 0;
  if (swap.pending) {  // the two it names are read only while it is judged
    parts[count++] = swap.from;
    parts[count++] = swap.with;
  }
  for (uint8_t i = 0; i < swap.clearedCount; i++) {
    parts[count++] = swap.cleared[i];
  }
  for (uint8_t i = 0; i < count; i++) {
    if (parts[i] >= dictionary.partCount) {
      return malformed(out, "the swap names part " + std::to_string(parts[i]) + ", past the " +
                                std::to_string(dictionary.partCount) + " parts of its table");
    }
  }
  return true;
}

// A log line from its level on, without what came before it (a bench indents
// the log it prints): "[INFO] Ledger: END". Empty when it is no ledger line.
inline std::string ledgerLine(const std::string& line) {
  const size_t at = line.find("] Ledger: ");
  if (at == std::string::npos || at < 5 || line[at - 5] != '[') {
    return std::string();
  }
  std::string text = line.substr(at - 5);
  while (!text.empty() && (text.back() == '\r' || text.back() == '\n')) {
    text.pop_back();
  }
  return text;
}

// The last ledger in `in` that has its evidence lines and its END: found,
// or with why it cannot be replayed. An earlier ledger is not taken in its
// place.
inline Recorded readLog(std::istream& in) {
  Recorded last;
  Recorded current;
  bool open = false;
  std::string line;
  while (std::getline(in, line)) {
    const std::string text = ledgerLine(line);
    if (text.empty()) {
      continue;
    }
    if (text.find("Ledger: BEGIN ") != std::string::npos) {
      current = Recorded();
      open = true;
      // "board=Rev G passed=96 failed=0 ran=no target=Model I + EI"
      const size_t board = text.find(" board=") + 7;
      current.boardName = text.substr(board, text.find(" passed=") - board);
      current.targetName = text.substr(text.find(" target=") + 8);
      continue;
    }
    if (!open) {
      continue;
    }
    if (text.find("Ledger: evidence swap ") != std::string::npos) {
      parseSwap(text, current);
    } else if (text.find("Ledger: bridged ") != std::string::npos) {
      current.bridged = text;  // evidence, not computed
    } else if (text.find("Ledger: evidence ") != std::string::npos) {
      current.found = parseEvidence(text, current);
    } else if (text.find("Ledger: END") != std::string::npos) {
      if (current.found && current.why.empty()) {
        swapInTable(current);
      }
      current.found = current.found && current.why.empty();
      if (current.found || !current.why.empty()) {
        last = current;
      }
      open = false;
    } else {
      current.mapped = current.mapped || text.find("Ledger: map ") != std::string::npos;
      current.lines.push_back(text);
    }
  }
  return last;
}

namespace detail {

inline std::vector<std::string>*& written() {
  static std::vector<std::string>* lines = nullptr;
  return lines;
}

inline uint16_t& results() {
  static uint16_t value = 0;
  return value;
}

inline void keep(Ledger::Level level, const char* text) {
  const char* tag = level == Ledger::Level::ERR    ? "[ERR ] "
                    : level == Ledger::Level::WARN ? "[WARN] "
                                                   : "[INFO] ";
  written()->push_back(std::string(tag) + text);
}

inline bool hasResult(TestArea area) {
  return (results() & (1u << (uint8_t)area)) != 0;
}

}  // namespace detail

// The ledger of `recorded`, computed again and written as the harness
// writes it: the lines Recorded::lines has. A ledger with a table and no map
// line - the system report's from 1.6.0 to 1.7.0 - is written without them,
// so that such a report replays as logged; `mapLeftOut`, where given, says
// whether that was the case.
inline std::vector<std::string> replay(const Recorded& recorded, bool* mapLeftOut = nullptr) {
  std::vector<std::string> lines;
  detail::written() = &lines;
  detail::results() = recorded.results;
  Ledger::LineWriter writer(detail::keep, recorded.targetName.c_str(), recorded.boardName.c_str());
  FaultDictionary::Dictionary dictionary;
  const bool table =
      Ledger::tableFor((Target::Kind)recorded.target, (BoardRevision)recorded.board, dictionary);
  Ledger::readLedger(writer, table ? &dictionary : nullptr, recorded.evidence, recorded.swap,
                     recorded.areas, detail::hasResult, recorded.target);
  // A picture judged wrong: the parts to look at, after the states (1.8.0).
  if (table && recorded.pictureWrong) {
    writer.lookAt(dictionary);
  }
  if (mapLeftOut != nullptr) {
    *mapLeftOut = table && !recorded.mapped;
  }
  // And each board's link, as the harness ends its ledger (1.6.0).
  if (table && recorded.mapped) {
    Ledger::Judged judged;
    Ledger::judgeLedger(dictionary, recorded.evidence, judged);
    Ledger::mapLines(dictionary, judged, detail::keep);
  }
  detail::written() = nullptr;
  return lines;
}

}  // namespace LedgerReplay

#endif  // LEDGER_REPLAY_H
