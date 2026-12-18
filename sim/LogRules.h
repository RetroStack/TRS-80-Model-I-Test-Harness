#ifndef SIM_LOG_RULES_H
#define SIM_LOG_RULES_H

// What docs/conventions.md asks of every line the harness writes, judged
// over a scenario's whole serial log once its steps have passed
// (sim/bench.cpp), whatever the scenario looks for. scripts/check_log.py
// (check.sh, rule 20) holds the formats to the same rules in the source; the
// bench sees what only a run shows - a value as long as it gets, a line
// written twice. No simavr here: test/test_sim_log_rules feeds it logs.
//
//   - A line is at most 100 characters, its level not counted (section 3.3).
//     The library's lines are not the harness's: they name the function that
//     writes them after their tag ("Model1: begin(): ..."). Three kinds are
//     longer by design: the ledger's evidence and map lines, and an
//     oscilloscope snapshot with every control line LOW.
//   - A RESULT answers the START of its tag before it, once (section 3.1).
//     Only a SKIPPED stands alone - a run that cannot begin writes no START -
//     and then as the first RESULT of its tag since a screen opened: a second
//     RESULT after one START is a finding, SKIPPED or not.
//
// The firmware starting again (a scenario's "restart allowed") begins both
// again: the line it cut short ends with its first line, and is judged by
// neither rule.

#include <ctype.h>
#include <stddef.h>
#include <string.h>

#include <map>
#include <string>

namespace SimBench {

// What the library logs when a screen opens: "M1Shield: loop(): opening
// screen 'Main Menu'", or setScreen() in place of loop().
const char* const OPENING_SCREEN = "opening screen '";

const size_t LONGEST_LOG_LINE = 100;

// The line after its level - "[INFO] ", "[WARN] ", "[ERR ] ", "[DBUG] " - or
// the whole line where it has none (a dump's bytes).
inline std::string withoutLevel(const std::string& line) {
  static const char* const LEVELS[] = {"[INFO] ", "[WARN] ", "[ERR ] ", "[DBUG] "};
  for (size_t i = 0; i < sizeof(LEVELS) / sizeof(LEVELS[0]); i++) {
    if (line.compare(0, 7, LEVELS[i]) == 0) {
      return line.substr(7);
    }
  }
  return line;
}

// A line of the library: its tag, a screen's title in brackets after it or
// not, and the function that writes it - "ContentScreen[Bus Check]:
// notify(): ...". The harness writes no function's name.
inline bool isLibraryLine(const std::string& text) {
  size_t at = 0;
  while (at < text.size() && isalnum((unsigned char)text[at])) {
    at++;
  }
  if (at == 0) {
    return false;
  }
  if (at < text.size() && text[at] == '[') {
    at = text.find("]", at);
    if (at == std::string::npos) {
      return false;
    }
    at++;
  }
  if (text.compare(at, 2, ": ") != 0) {
    return false;
  }
  at += 2;
  const size_t name = at;
  while (at < text.size() && (isalnum((unsigned char)text[at]) || text[at] == '_')) {
    at++;
  }
  return at > name && text.compare(at, 4, "(): ") == 0;
}

// The lines longer than 100 characters by design (section 3.3).
inline bool isLongByDesign(const std::string& text) {
  // The snapshot's line of levels; its line of outputs ("Scope: snapshot
  // out") is held to 100 like any other.
  static const char* const LONGER[] = {"Ledger: evidence ", "Ledger: map ",
                                       "Scope: snapshot addr="};
  for (size_t i = 0; i < sizeof(LONGER) / sizeof(LONGER[0]); i++) {
    if (text.compare(0, strlen(LONGER[i]), LONGER[i]) == 0) {
      return true;
    }
  }
  return false;
}

// The tag of a START or RESULT line of the harness - a word, or one of the
// two tags with a space ("EI RAM", "EI Writes") - and which of the two it is,
// with the verdict after RESULT. False for any other line.
inline bool startOrResultOf(const std::string& text, std::string& tag, bool& result,
                            std::string& verdict) {
  size_t at = 0;
  while (at < text.size() && isalnum((unsigned char)text[at])) {
    at++;
  }
  if (at == 0 || !isupper((unsigned char)text[0])) {
    return false;
  }
  if (text.compare(at, 5, " RAM:") == 0 || text.compare(at, 8, " Writes:") == 0) {
    at = text.find(':', at);
  }
  if (text.compare(at, 2, ": ") != 0) {
    return false;
  }
  tag = text.substr(0, at);
  const std::string rest = text.substr(at + 2);
  if (rest == "START" || rest.compare(0, 6, "START ") == 0) {
    result = false;
    verdict.clear();
    return true;
  }
  if (rest.compare(0, 7, "RESULT ") == 0) {
    result = true;
    const size_t blank = rest.find(' ', 7);
    verdict = rest.substr(7, blank == std::string::npos ? std::string::npos : blank - 7);
    return true;
  }
  return false;
}

// What the log breaks of the two rules, as a sentence that names the line
// and its number; empty when it breaks neither.
inline std::string logRuleBroken(const std::string& log) {
  struct TagState {
    bool open = false;      // a START not yet answered
    bool answered = false;  // a RESULT written, and no START since
    unsigned screenAt = 0;  // the screens opened when it was written
  };
  std::map<std::string, TagState> tags;
  std::string firstLine;
  unsigned screens = 0;
  unsigned number = 0;
  size_t begin = 0;
  while (begin < log.size()) {
    size_t end = log.find('\n', begin);
    if (end == std::string::npos) {
      end = log.size();
    }
    std::string line = log.substr(begin, end - begin);
    begin = end + 1;
    number++;
    while (!line.empty() && line[line.size() - 1] == '\r') {
      line.erase(line.size() - 1);
    }
    if (number == 1) {
      firstLine = line;
    } else if (!firstLine.empty() && line.size() >= firstLine.size() &&
               line.compare(line.size() - firstLine.size(), std::string::npos, firstLine) == 0) {
      tags.clear();  // started again: what came before is another run
      continue;
    }
    const std::string text = withoutLevel(line);
    const std::string where = "line " + std::to_string(number) + " of the log";
    if (isLibraryLine(text)) {
      if (text.find(OPENING_SCREEN) != std::string::npos) {
        screens++;
      }
      continue;
    }
    if (text.size() > LONGEST_LOG_LINE && !isLongByDesign(text)) {
      return where + " is " + std::to_string(text.size()) + " characters long, over " +
             std::to_string(LONGEST_LOG_LINE) + " (conventions 3.3): " + text;
    }
    std::string tag;
    std::string verdict;
    bool result = false;
    if (!startOrResultOf(text, tag, result, verdict)) {
      continue;
    }
    TagState& state = tags[tag];
    if (!result) {
      state.open = true;
      state.answered = false;
      continue;
    }
    if (!state.open) {
      if (state.answered && state.screenAt == screens) {
        return where + ", \"" + text + "\", is a second RESULT of " + tag +
               " with no START or screen opened between (conventions 3.1)";
      }
      if (verdict != "SKIPPED") {
        return where + ", \"" + text + "\", answers no START of " + tag +
               ": only a SKIPPED stands alone (conventions 3.1)";
      }
    }
    state.open = false;
    state.answered = true;
    state.screenAt = screens;
  }
  return std::string();
}

}  // namespace SimBench

#endif  // SIM_LOG_RULES_H
