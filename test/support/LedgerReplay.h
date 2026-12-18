#ifndef LEDGER_REPLAY_H
#define LEDGER_REPLAY_H

// A ledger of a serial log, read back and computed again: its evidence lines
// (M1TestHarness/LedgerLog.h, 1.6.0 and later) and the names on its BEGIN
// line are parsed, and the ledger is computed from the tables and rules of
// this tree and written as the harness writes it. The lines Bus Check found
// following each other (bridges=, and the "Ledger: bridged" line, 1.8.0) are
// evidence too: said, not judged, so not computed again. Evidence lines it cannot
// read - of another firmware, whose probes are others (1.3.0 to 1.5.x), or
// garbled in the capture - are refused with the reason: for the first, with
// the firmware and build the log names before the ledger, to build the tool
// from. The ledger's BEGIN line is kept, and what follows it that it does not
// answer for: a later ledger cut off, the evidence cleared.
// scripts/diagnosis/replay.cpp is the tool, test/test_ledger_replay its test.
// Host only.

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
  // The firmware that wrote it: the version and build the log names last
  // before its BEGIN, in the boot's first two lines or the report's
  // firmware= line; empty where it names none.
  std::string firmware;
  std::string build;
  // The log's line of its BEGIN, and of each of `lines`, from 1.
  size_t beginLine = 0;
  std::vector<size_t> lineNumbers;
  // Its evidence is another firmware's: sets of another width than this
  // tree's, the same in both (`why` names the firmware to build from).
  bool otherFirmware = false;
  // What comes after it in the log that a ledger replayed should not hide:
  // a later ledger cut off before its END, the evidence cleared.
  std::vector<std::string> later;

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

// Where the tree to replay another firmware's evidence is: the build the log
// names - a commit, or the tag a release is built with (v1.8.0) - or the tag
// of the version it names where the build says nothing ("dev", an Arduino IDE
// build). A log of 1.3.0 to 1.5.x that names neither is known by its 32
// digits alone.
inline std::string otherFirmwareText(const Recorded& out, size_t digits) {
  const bool build = !out.build.empty() && out.build != "dev";
  const std::string probes = "evidence of " + std::to_string(4 * digits) + " probes, ";
  if (out.firmware.empty() && !build) {
    return probes + (digits == SET_DIGITS_BEFORE_1_6_0
                         ? "a log of 1.5.0 or earlier (sets of 32 digits, 40 since 1.6.0) that "
                           "names no firmware: build replay from that version's tag"
                         : "of a firmware the log does not name before its ledger: build replay "
                           "from the tag or commit that wrote it");
  }
  return probes + "firmware " + (out.firmware.empty() ? "not named" : out.firmware) + " (build " +
         (out.build.empty() ? "not named" : out.build) + "): build replay from " +
         (build ? "tag or commit " + out.build : "tag v" + out.firmware);
}

// Sets of another width than this tree's in both of an evidence line, a
// whole number of bytes: another firmware's probes (32 digits up to 1.5.x),
// which no table here reads. A set of a width the other does not share is a
// line garbled in the capture, which parseSet() refuses as malformed.
inline bool otherWidth(const std::string& line, Recorded& out) {
  const std::string passed = field(line, " passed=");
  const std::string failed = field(line, " failed=");
  if (passed.size() == SET_DIGITS || passed.size() != failed.size() || passed.empty() ||
      passed.size() % 2 != 0 ||
      (passed + failed).find_first_not_of("0123456789ABCDEFabcdef") != std::string::npos) {
    return false;
  }
  out.otherFirmware = true;
  refuse(out, otherFirmwareText(out, passed.size()));
  return true;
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
  return !otherWidth(line, out) && parseSet(line, " passed=", out.evidence.passed, out) &&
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

// The firmware a log line names, kept in `firmware` and `build` - the boot's
// first two lines, "Boot: TRS-80 Model I Test Harness 1.8.0" and "Boot: build
// 0c36106 (PlatformIO), ...", and the report's "Report: firmware=1.8.0
// build=0c36106 library=...", as since 1.4.0. A boot's first line forgets the
// build of the boot before it.
inline void noteFirmware(const std::string& line, std::string& firmware, std::string& build) {
  static const char PRODUCT[] = "] Boot: TRS-80 Model I Test Harness ";
  static const char BUILD[] = "] Boot: build ";
  static const char REPORT[] = "] Report: firmware=";
  size_t at = line.find(PRODUCT);
  if (at != std::string::npos) {
    firmware = field(line.substr(at), "Harness ");
    build.clear();
  } else if ((at = line.find(BUILD)) != std::string::npos) {
    build = field(line.substr(at), "build ");
  } else if ((at = line.find(REPORT)) != std::string::npos) {
    firmware = field(line.substr(at), "firmware=");
    build = field(line.substr(at), " build=");
  }
}

// The text after the level of a ledger line that says the evidence is gone:
// "Ledger: cleared" (LEFT on Diagnosis, another target, ...) or a report's
// "Ledger: empty".
inline bool clearsTheLedger(const std::string& text) {
  return text.compare(7, std::string::npos, "Ledger: cleared") == 0 ||
         text.compare(7, std::string::npos, "Ledger: empty") == 0;
}

// The last ledger in `in` that has its evidence lines and its END: found,
// or with why it cannot be replayed. An earlier ledger is not taken in its
// place, and what follows it in the log that it does not answer for - a
// later ledger cut off before its END, the evidence cleared - is in `later`.
inline Recorded readLog(std::istream& in) {
  Recorded last;
  Recorded current;
  bool open = false;
  std::string firmware;
  std::string build;
  std::vector<std::string> later;  // since `last` ended
  size_t number = 0;
  std::string line;
  while (std::getline(in, line)) {
    number++;
    const std::string text = ledgerLine(line);
    if (text.empty()) {
      noteFirmware(line, firmware, build);
      continue;
    }
    if (text.find("Ledger: BEGIN ") != std::string::npos) {
      current = Recorded();
      open = true;
      current.firmware = firmware;
      current.build = build;
      current.beginLine = number;
      // "board=Rev G passed=96 failed=0 ran=no target=Model I + EI"
      const size_t board = text.find(" board=") + 7;
      current.boardName = text.substr(board, text.find(" passed=") - board);
      current.targetName = text.substr(text.find(" target=") + 8);
      continue;
    }
    if (!open) {
      if (clearsTheLedger(text)) {
        later.push_back("line " + std::to_string(number) + " says \"" + text.substr(7) +
                        "\" after it: the session's evidence is not this ledger's");
      }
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
        later.clear();
      }
      open = false;
    } else {
      current.mapped = current.mapped || text.find("Ledger: map ") != std::string::npos;
      current.lines.push_back(text);
      current.lineNumbers.push_back(number);
    }
  }
  if (open) {
    later.push_back("the ledger of line " + std::to_string(current.beginLine) +
                    " is cut off before its END: the one replayed is earlier");
  }
  last.later = later;
  return last;
}

// "log: firmware 1.8.0 build 0c36106; this tree: 1.8.0" - what wrote the
// ledger, and what replays it. `tree` is this tree's version (treeVersion()).
inline std::string firmwareLine(const Recorded& recorded, const std::string& tree) {
  return "log: firmware " + (recorded.firmware.empty() ? "not named" : recorded.firmware) +
         " build " + (recorded.build.empty() ? "not named" : recorded.build) +
         "; this tree: " + (tree.empty() ? "not known" : tree);
}

// This tree's version, from M1TestHarness/globals.cpp, as scripts/version.sh
// reads it: the one place the firmware's version is written, which check.sh
// (rule 8) holds the others to. Empty where `globals` has no such line.
inline std::string treeVersion(std::istream& globals) {
  static const char HEAD[] = "const char GlobalsClass::VERSION[] PROGMEM = \"";
  const size_t head = sizeof(HEAD) - 1;
  std::string line;
  while (std::getline(globals, line)) {
    const size_t end = line.find('"', head);
    if (line.compare(0, head, HEAD) == 0 && end != std::string::npos) {
      return line.substr(head, end - head);
    }
  }
  return std::string();
}

// Where the replay of `recorded` differs from the log: the first pair that
// differs - the log's line and the line computed in its place, by the log's
// line number - and then the log's ledger whole. Empty where they are the
// same.
inline std::vector<std::string> differences(const Recorded& recorded,
                                            const std::vector<std::string>& replayed) {
  std::vector<std::string> out;
  const std::vector<std::string>& logged = recorded.lines;
  size_t first = 0;
  while (first < logged.size() && first < replayed.size() && logged[first] == replayed[first]) {
    first++;
  }
  if (first == logged.size() && first == replayed.size()) {
    return out;
  }
  out.push_back(first < logged.size() ? "differs from the log, first at its line " +
                                            std::to_string(recorded.lineNumbers[first]) + ":"
                                      : "differs from the log, first after its last line, " +
                                            std::to_string(recorded.lineNumbers.empty()
                                                               ? recorded.beginLine
                                                               : recorded.lineNumbers.back()) +
                                            ":");
  out.push_back("  log:    " + (first < logged.size() ? logged[first] : "(no more lines)"));
  out.push_back("  replay: " + (first < replayed.size() ? replayed[first] : "(no more lines)"));
  out.push_back("the log's ledger, from line " + std::to_string(recorded.beginLine) + ":");
  for (const std::string& line : logged) {
    out.push_back("  " + line);
  }
  return out;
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
// writes it: the lines Recorded::lines has. The map lines only where the
// table's boards have a map (Ledger::hasMap(): not on the Rev D/E table). A
// ledger with such a table and no map line - the system report's from 1.6.0
// to 1.7.0 - is written without them, so that such a report replays as
// logged; `mapLeftOut`, where given, says whether that was the case.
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
  const bool mapped =
      table && Ledger::hasMap((Target::Kind)recorded.target, (BoardRevision)recorded.board);
  if (mapLeftOut != nullptr) {
    *mapLeftOut = mapped && !recorded.mapped;
  }
  // And each board's link, as the harness ends its ledger (1.6.0).
  if (mapped && recorded.mapped) {
    Ledger::Judged judged;
    Ledger::judgeLedger(dictionary, recorded.evidence, judged);
    Ledger::mapLines(dictionary, judged, detail::keep);
  }
  detail::written() = nullptr;
  return lines;
}

}  // namespace LedgerReplay

#endif  // LEDGER_REPLAY_H
