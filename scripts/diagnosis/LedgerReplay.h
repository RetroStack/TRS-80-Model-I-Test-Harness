#ifndef LEDGER_REPLAY_H
#define LEDGER_REPLAY_H

// A ledger of a serial log, read back and computed again: its evidence lines
// (M1TestHarness/LedgerLog.h, 1.3.0 and later) and the names on its BEGIN
// line are parsed, and the ledger is computed from the tables and rules of
// this tree and written as the harness writes it. replay.cpp is the tool,
// test/test_ledger_replay its test. Host only.

#include <stdio.h>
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
  bool found = false;  // a ledger with its evidence, BEGIN to END
  uint8_t target = 0;  // Target::Kind
  uint8_t board = 0;   // BoardRevision
  Diagnosis::Evidence evidence;
  uint16_t results = 0;  // a bit per TestArea with a result from its last run
  uint16_t areas = 0;    // a bit per TestArea that has recorded something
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

// 32 hexadecimal digits into a set of probes, the first byte first.
inline bool parseSet(const char* text, Probes::Set& set) {
  for (uint8_t i = 0; i < Probes::Set::BYTES; i++) {
    unsigned value = 0;
    if (sscanf(text + 2 * i, "%2X", &value) != 1) {
      return false;
    }
    set.bits[i] = (uint8_t)value;
  }
  return true;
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

inline bool parseEvidence(const std::string& line, Recorded& out) {
  unsigned target, board, ran, picture, results, areas;
  const size_t at = line.find("Ledger: evidence target=");
  if (at == std::string::npos ||
      sscanf(line.c_str() + at,
             "Ledger: evidence target=%u board=%u ran=%u picture=%u results=%X areas=%X", &target,
             &board, &ran, &picture, &results, &areas) != 6) {
    return false;
  }
  out.target = (uint8_t)target;
  out.board = (uint8_t)board;
  out.evidence.machineRan = ran != 0;
  out.evidence.pictureGood = picture != 0;
  out.results = (uint16_t)results;
  out.areas = (uint16_t)areas;
  return parseSet(field(line, " passed=").c_str(), out.evidence.passed) &&
         parseSet(field(line, " failed=").c_str(), out.evidence.failed);
}

inline bool parseSwap(const std::string& line, Recorded& out) {
  unsigned pending, from, with, areas;
  const size_t at = line.find("Ledger: evidence swap ");
  if (at == std::string::npos ||
      sscanf(line.c_str() + at, "Ledger: evidence swap pending=%u from=%u with=%u areas=%X",
             &pending, &from, &with, &areas) != 4) {
    return false;
  }
  out.swap.pending = pending != 0;
  out.swap.from = (uint8_t)from;
  out.swap.with = (uint8_t)with;
  out.swap.areasFailedBefore = (uint16_t)areas;
  if (!parseSet(field(line, " ran=").c_str(), out.swap.ranBefore) ||
      !parseSet(field(line, " failed=").c_str(), out.swap.failedBefore)) {
    return false;
  }
  out.swap.clearedCount = 0;
  const std::string cleared = field(line, " cleared=");
  if (cleared != "-") {
    size_t from = 0;
    while (from < cleared.size() && out.swap.clearedCount < SwapCheck::CLEARED_MAX) {
      out.swap.cleared[out.swap.clearedCount++] = (uint8_t)atoi(cleared.c_str() + from);
      const size_t comma = cleared.find(',', from);
      from = comma == std::string::npos ? cleared.size() : comma + 1;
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

// The last ledger in `in` that has its evidence lines and its END.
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
      open = parseSwap(text, current);
    } else if (text.find("Ledger: evidence ") != std::string::npos) {
      current.found = parseEvidence(text, current);
      open = current.found;
    } else if (text.find("Ledger: END") != std::string::npos) {
      if (current.found) {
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
