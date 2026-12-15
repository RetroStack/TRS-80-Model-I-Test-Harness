// The simulated bench's command line: runs scenarios against a firmware image.
//
//   bench <firmware.hex> <scenario>... [-v] [-l] [-L] [-T <folder>]
//
//   -v  the monitors' report after every scenario, and more of the log when
//       one fails; at the end what the run judged and the worst it saw: the
//       image, its Boot lines, the longest refresh gap, the fights over all
//       scenarios - also added to $GITHUB_STEP_SUMMARY where that is set
//   -l  the whole serial log of every scenario
//   -L  the whole serial log of every scenario written to
//       sim/build/logs/<scenario>.log
//   -T  every line of the cable, from the target step to the end of the
//       scenario, written to <folder>/<scenario>.trace (LineTrace.h), and the
//       whole serial log to <folder>/<scenario>.log: what
//       scripts/trace/compare.py --lines and scripts/log_normalise.py
//       compare with another run's. The folder is made if it is not there
//
// HARNESS_DISPLAY in the environment names the image's display, as config.h
// and scripts/size_check.sh name it. With SSD1306 or SH1106, the panels of
// 128x64 whose frame buffer is on the heap, the steps marked "oled" are
// taken and "ram used below" takes its oled figure; the firmware's
// "Boot: display" line has to name that panel. With any other value, or
// none, it must name another.
//
// A scenario is a text file: what is on the cable, what is broken on it, what
// the operator does, and what the firmware has to say on its serial port.
// One step per line; '#' starts a comment. docs/simulated-bench.md says what
// each step is for and lists the binding rules the bench judges; usageOf()
// below is the grammar a malformed step fails with.
//
//   name     <text>                     what the scenario shows
//   target   nothing | model-i <rev> | model-i+ei <rev> | ei | ei-outward
//                                       <rev>: reva, revd, reve, revg
//                                       ei-outward: the cable on the outward
//                                       connector of an Expansion Interface
//   z80      running                    with ei or ei-outward: a Model I runs
//                                       behind the interface - RAS* and RD*
//                                       move on its bus connector; with
//                                       model-i: its Z80 scans the keyboard.
//                                       Both let go while TEST* is held
//   crystal  <Hz>                       the crystal fitted in the Expansion
//                                       Interface; 4000000 unless said
//   rom      level2                     the ROM image named by TRS80_M1_ROM
//                                       (12K); without it the scenario is skipped
//   rom      sums <A> <B> <C>            the made-up contents changed so that
//                                       the three 4K areas sum to these, four
//                                       hex digits each: a known set (Rev G)
//   screen   <line> "<text>"            a line of the Model I's screen, 0 to
//                                       15, as its ROM left it; before the
//                                       firmware runs
//   float    high | low                 what an undriven line reads
//   pull-up  data                       a 4.7k pull-up on each of D0-D7, as a
//                                       Japanese board's pack (RP1); on a
//                                       target with a Model I
//   fault    remove <part>              a part out of its socket
//   fault    pin <part> <pin> low | high | open | none
//                                       none takes the fault back: a chip
//                                       that has been pulled, or mended
//   fault    net <name> low | high | none
//                                       a line shorted to a rail; none takes
//                                       the short away again
//   fault    bridge <name> <name>       two lines shorted to each other
//   fault    link <part> <pair> open | closed
//                                       a pair of a strapping block, by its
//                                       lower pin, or a switch (0)
//                                       a part of the Expansion Interface is
//                                       written ei:<part>, a net ei:<name>;
//                                       of the keyboard kb:<part>, kb:<name>
//   wait     "<text>" <ms>              run until the serial log says so
//   expect   "<text>" <ms>              the same; the two differ in what a
//                                       failure is called
//   refuse   "<text>"                   the log so far must not say so
//   never    "<text>"                   the log must not say so by the end of
//                                       the scenario, wherever the step stands
//   atleast  "<text>" <number>          the number right after the text,
//                                       where the log last says it, is at
//                                       least that
//   atmost   "<text>" <number>          the log so far says it no more
//                                       often than that
//   press    <button> [<times>]         MENU SELECT LEFT RIGHT UP DOWN; each
//                                       press waits until the screen is drawn
//                                       and the firmware reads its buttons
//   hold     <button> <ms>              a button held that long once the
//                                       screen is drawn: what looks at it
//                                       only now and then sees it
//   select   "<row>"                    the row of the menu that is open, by
//                                       its label: UP or DOWN to it, SELECT,
//                                       and the log has to say that row was
//                                       selected (sim/scenarios/menus.txt)
//   idle                                run until the screen is drawn
//   reset    <ms>                       the Model I's RESET, held that long
//   key      <legend> down | up         a key of the Model I's keyboard
//   run      <ms>
//   allow    ei-writes [but <address>...]
//                                       from here on latch-write keeps the
//                                       writes of EI Writes, as
//                                       M1TestHarness/EiWriteList.h lists
//                                       them, 37E8 in a run with the plug
//                                       said fitted, the registers with no
//                                       drive selected (sim/Rules.h); none
//                                       at an address after "but", four hex
//                                       digits from 37E0 to 37FF
//   plug     printer                    the loopback plug on the interface's
//                                       printer port (3-21, 5-23, 7-25, 9-28)
//   cassette cable                      the cassette cable from the Model I's
//                                       own socket to the shield: a model of
//                                       its relay, output and input
//                                       (sim/CassetteCable.h)
//   cassette fault relay | ladder | input
//                                       a fault on that path; after cable
//   rules    clean [but <rule>...]      no binding rule broken (Monitors.h)
//   fights   none [but <line> <time>...]
//                                       no line driven against the board, but
//                                       each line named for less than its
//                                       time in all, e.g. 40us or 300ms; both
//                                       are judged again at the end of the
//                                       scenario, the last of each
//   refresh  below <microseconds>       no DRAM row left longer than that,
//                                       and no hold of memory cycles without
//                                       refresh (RefreshWatch.h)
//   ram      used below <bytes> [oled <bytes>]
//                                       the heap and the stack held less
//                                       than that together at every
//                                       instruction, the second figure on an
//                                       OLED image (HARNESS_DISPLAY), which
//                                       one without it fails; needs the ELF
//                                       beside the image
//   trace    start <name>               the strobes, MUX and TEST* from here
//                                       on to sim/build/traces/<name>.vcd,
//                                       for scripts/trace/compare.py
//   trace    stop                       ends it; fails when no line moved
//   joystick fitted                     the shield's joystick, an optional
//                                       module: fitted, centred and released;
//                                       not fitted unless said, and nothing
//                                       drives its axes
//   joystick centre | up | down | left | right | up-left | up-right |
//            down-left | down-right | press | release
//                                       the fitted joystick; after fitted
//   mega     reset                      the Mega reset: its button, or a
//                                       terminal opening the serial port
//   mega     jump 0                     the Mega jumps to address 0 without a
//                                       reset, as a program that runs away
//                                       wraps around to it
//   restart  allowed                    the firmware may start again once
//                                       more; otherwise its first log line
//                                       coming again fails the scenario
//   oled     <step>                     the step - wait, expect, refuse,
//                                       atleast, atmost, press, hold, select,
//                                       idle or run - taken on an OLED image only
//                                       (HARNESS_DISPLAY), where a 128x64
//                                       page waits for a press that the other
//                                       panels' do not; skipped on the others
//
// "wait" and "expect" look only at what was logged after the last match, so a
// line that comes twice can be waited for twice. Inside a quoted text \" is a
// double quote and \\ a backslash; a text may not be empty.
//
// Whatever a scenario looks for, its whole log is held at the end to what
// docs/conventions.md asks of every line (sim/LogRules.h): no line of the
// harness over 100 characters, and one RESULT for each START.
//
// Every word is checked: a level or a direction that is neither of its two
// words, a number that is not one, a pin the part does not have, a rule or a
// line after "but" that does not exist, "ei:" on a target without an
// Expansion Interface, "kb:" on one without a keyboard - each fails the scenario with the step's
// grammar. A scenario without a target fails.
//
// Exit status: 0 when every scenario passed or was skipped, 1 when one
// failed, 2 when the bench could not start (usage, or an image it cannot
// read in full).
#include <sys/stat.h>

#include <algorithm>
#include <cerrno>
#include <chrono>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include <vector>

#include "LogRules.h"
#include "Monitors.h"

namespace {

using SimBench::Button;
using SimBench::MonitoredBench;
using SimBench::OPENING_SCREEN;
using SimBench::Rule;
using SimBench::Target;

enum class Verdict { PASS, FAIL, SKIPPED };

struct Scenario {
  std::string path;
  std::string name;
  std::vector<std::string> steps;
  std::vector<int> lines;  // the line of the file each step is on
};

std::vector<std::string> words(const std::string& line) {
  // Splits at blanks; a part in double quotes is one word, in which \" is a
  // quote and \\ a backslash.
  std::vector<std::string> out;
  std::string word;
  bool quoted = false;
  bool any = false;
  for (size_t i = 0; i < line.size(); i++) {
    const char c = line[i];
    if (quoted && c == '\\' && i + 1 < line.size() && (line[i + 1] == '"' || line[i + 1] == '\\')) {
      word.push_back(line[++i]);
    } else if (c == '"') {
      quoted = !quoted;
      any = true;
    } else if (!quoted && (c == ' ' || c == '\t')) {
      if (any) {
        out.push_back(word);
      }
      word.clear();
      any = false;
    } else if (!quoted && c == '#') {
      break;
    } else {
      word.push_back(c);
      any = true;
    }
  }
  if (any) {
    out.push_back(word);
  }
  return out;
}

bool readScenario(const char* path, Scenario& scenario) {
  std::ifstream file(path);
  if (!file) {
    return false;
  }
  scenario.path = path;
  scenario.name = path;
  std::string line;
  int number = 0;
  while (std::getline(file, line)) {
    number++;
    const std::vector<std::string> parts = words(line);
    if (parts.empty()) {
      continue;
    }
    if (parts[0] == "name") {
      scenario.name = line.substr(line.find("name") + 4);
      scenario.name.erase(0, scenario.name.find_first_not_of(" \t"));
    } else {
      scenario.steps.push_back(line);
      scenario.lines.push_back(number);
    }
  }
  return true;
}

bool revisionOf(const std::string& word, BoardSim::Revision& revision) {
  if (word == "reva") {
    revision = BoardSim::Revision::A;
  } else if (word == "revd") {
    revision = BoardSim::Revision::D;
  } else if (word == "reve") {
    revision = BoardSim::Revision::E;
  } else if (word == "revg") {
    revision = BoardSim::Revision::G;
  } else {
    return false;
  }
  return true;
}

bool buttonOf(const std::string& word, Button& button) {
  static const char* const names[] = {"MENU", "SELECT", "LEFT", "RIGHT", "DOWN", "UP"};
  for (uint8_t i = 0; i < (uint8_t)Button::COUNT; i++) {
    if (word == names[i]) {
      button = (Button)i;
      return true;
    }
  }
  return false;
}

// The panels of 128x64 whose 1 KB frame buffer is on the heap, as
// HARNESS_DISPLAY (config.h, scripts/size_check.sh) names them; the panel's
// name in the firmware's "Boot: display" line begins with it too.
bool isOled(const std::string& display) {
  return display == "SSD1306" || display == "SH1106";
}

// Four hex digits and nothing after them.
bool hexWordOf(const std::string& word, uint16_t& out) {
  if (word.size() != 4 || word.find_first_not_of("0123456789ABCDEFabcdef") != std::string::npos) {
    return false;
  }
  out = (uint16_t)strtoul(word.c_str(), nullptr, 16);
  return true;
}

// A whole number from min to max, written in decimal and nothing after it.
bool numberOf(const std::string& word, long min, long max, long& out) {
  if (word.empty()) {
    return false;
  }
  char* end = nullptr;
  errno = 0;
  const long value = strtol(word.c_str(), &end, 10);
  if (errno != 0 || end != word.c_str() + word.size() || value < min || value > max) {
    return false;
  }
  out = value;
  return true;
}

// What each step takes, as a failure says it.
const char* usageOf(const std::string& verb) {
  static const char* const usages[][2] = {
      {"target", "target: nothing | model-i <rev> | model-i+ei <rev> | ei | ei-outward"},
      {"z80", "z80: running, on a target with a Model I or an interface"},
      {"crystal", "crystal: <Hz>, 100000 to 8000000, on a target with an interface"},
      {"rom", "rom: level2 | sums <A> <B> <C>, four hex digits each"},
      {"screen", "screen: <line 0-15> \"<text>\""},
      {"float", "float: high | low"},
      {"pull-up", "pull-up: data, on a target with a Model I"},
      {"fault",
       "fault: remove <part> | pin <part> <pin> low|high|open|none | net <name> low|high|none | "
       "bridge <name> <name> | link <part> <pair> open|closed"},
      {"wait", "wait: \"<text>\" <ms 1-3600000>"},
      {"expect", "expect: \"<text>\" <ms 1-3600000>"},
      {"refuse", "refuse: \"<text>\""},
      {"never", "never: \"<text>\""},
      {"atleast", "atleast: \"<text>\" <number 0-1000000>"},
      {"atmost", "atmost: \"<text>\" <number 1-1000000>"},
      {"press", "press: MENU|SELECT|LEFT|RIGHT|UP|DOWN [<times 1-100>]"},
      {"hold", "hold: MENU|SELECT|LEFT|RIGHT|UP|DOWN <ms 1-60000>"},
      {"select",
       "select: \"<row of the menu that is open, as sim/scenarios/menus.txt writes it>\""},
      {"idle", "idle"},
      {"reset", "reset: <ms 1-60000>"},
      {"key", "key: <legend> down | up"},
      {"run", "run: <ms 1-3600000>"},
      {"allow", "allow: ei-writes [but <address 37E0-37FF>...]"},
      {"plug", "plug: printer"},
      {"cassette", "cassette: cable | fault relay | ladder | input"},
      {"rules", "rules: clean [but <rule>...]"},
      {"fights", "fights: none [but <line> <time like 40us or 300ms>...]"},
      {"refresh", "refresh: below <microseconds 1-1000000>"},
      {"ram", "ram: used below <bytes 1-8192> [oled <bytes 1-8192>]"},
      {"trace", "trace: start <name of letters, digits, - and _> | stop"},
      {"mega", "mega: reset | jump 0"},
      {"joystick",
       "joystick: fitted | centre | up | down | left | right | up-left | up-right | down-left | "
       "down-right | press | release"},
      {"restart", "restart: allowed"},
      {"oled",
       "oled: wait | expect | refuse | atleast | atmost | press | hold | select | idle | run, as "
       "a step"},
  };
  for (size_t i = 0; i < sizeof(usages) / sizeof(usages[0]); i++) {
    if (verb == usages[i][0]) {
      return usages[i][1];
    }
  }
  return nullptr;
}

// The start of what a menu logs, at the debug level, when a row is selected:
// "MenuScreen[Main Menu]: actionTaken(): item 12 'About' activated"; and
// what the library logs when a screen opens (LogRules.h).
const char* const MENU_SELECTION = "MenuScreen[";

// A menu a scenario can select a row of by its label (sim/scenarios/menus.txt).
struct MenuTable {
  std::string title;  // as "opening screen '<title>'" names it
  std::string opens;  // "first", "revision", or the name its row is kept under
  std::vector<std::string> rows;
};

// The menu table, or an empty list when the file cannot be read.
std::vector<MenuTable> readMenus(const char* path) {
  std::vector<MenuTable> menus;
  std::ifstream file(path);
  std::string line;
  while (std::getline(file, line)) {
    const size_t start = line.find_first_not_of(" \t");
    if (start == std::string::npos || line[start] == '#') {
      continue;
    }
    const size_t blank = line.find_first_of(" \t", start);
    const std::string word = line.substr(start, blank == std::string::npos ? blank : blank - start);
    std::string rest = blank == std::string::npos ? "" : line.substr(blank);
    rest.erase(0, rest.find_first_not_of(" \t"));
    rest.erase(rest.find_last_not_of(" \t\r") + 1);
    if (word == "menu") {
      menus.push_back(MenuTable());
      menus.back().title = rest;
    } else if (menus.empty() || word == "from") {
      continue;
    } else if (word == "opens") {
      menus.back().opens = rest.compare(0, 5, "kept ") == 0 ? rest.substr(5) : rest;
    } else {
      line.erase(line.find_last_not_of(" \t\r") + 1);
      menus.back().rows.push_back(line.substr(start));
    }
  }
  return menus;
}

// One scenario from its first step to its verdict. What a failure has to
// say - the step, why, and the log since the last match - is kept for
// main(), which prints it under the verdict line.
class Run {
 public:
  // display: HARNESS_DISPLAY, or empty. linesPath: where the trace of every
  // line goes (-T), or empty.
  Run(const char* hexPath, const Scenario& scenario, bool verbose, const std::string& display,
      const std::string& linesPath = "")
      : hexPath_(hexPath),
        scenario_(scenario),
        verbose_(verbose),
        display_(display),
        oled_(isOled(display)),
        linesPath_(linesPath),
        bench_(nullptr),
        mark_(0),
        failedLine_(0),
        menus_(readMenus("sim/scenarios/menus.txt")) {}

  ~Run() {
    if (bench_ != nullptr) {
      bench_->stopLineTrace();
    }
    delete bench_;
  }

  Verdict go() {
    for (size_t i = 0; i < scenario_.steps.size(); i++) {
      const std::vector<std::string> parts = words(scenario_.steps[i]);
      stepIndex_ = i;
      Verdict verdict = step_(parts);
      if (verdict == Verdict::PASS && bench_ != nullptr && !displayAgreed_) {
        const Display display = displaySaid_();
        displayAgreed_ = display == Display::AGREES;
        verdict = display == Display::DIFFERS ? Verdict::FAIL : verdict;
      }
      if (bench_ != nullptr && bench_->restarts() > restartsAllowed_) {
        const std::string restarted =
            "the firmware started again: its first log line came a second time";
        verdict = fail_(verdict == Verdict::FAIL ? why_ + "; " + restarted : restarted);
      }
      if (verdict != Verdict::PASS) {
        if (verdict == Verdict::FAIL) {
          failedLine_ = scenario_.lines[i];
          detail_ = "    at: " + scenario_.steps[i] + "\n    " + why_ + "\n" + tail_();
        } else {
          detail_ = "    " + why_ + "\n";
        }
        return verdict;
      }
    }
    if (bench_ == nullptr) {
      why_ = "the scenario has no target step";
      detail_ = "    " + why_ + "\n";
      return Verdict::FAIL;
    }
    if (!bench_->running()) {
      why_ = stoppedText_();
      detail_ = "    " + why_ + "\n" + tail_();
      return Verdict::FAIL;
    }
    // Every scenario says what it expects of the binding rules and of the
    // lines the Mega drives: a scenario without them would pass whatever
    // the firmware did to the bus.
    if (!sawRules_ || !sawFights_) {
      why_ = std::string("a scenario closes with \"rules\" and \"fights\"; this one has no ") +
             (!sawRules_ ? "\"rules\"" : "\"fights\"") + " step";
      detail_ = "    " + why_ + "\n";
      return Verdict::FAIL;
    }
    // What the last "rules" and "fights" steps asked holds to the end, and
    // no "never" text was logged, wherever the step stands: a step judges
    // what has happened when it is reached, and the line it guards can come
    // later.
    if (atEnd_(rulesStep_, &Run::rules_) == Verdict::FAIL ||
        atEnd_(fightsStep_, &Run::fights_) == Verdict::FAIL) {
      return Verdict::FAIL;
    }
    for (size_t i = 0; i < nevers_.size(); i++) {
      const std::string text = words(scenario_.steps[nevers_[i]])[1];
      const size_t at = bench_->log().find(text);
      if (at != std::string::npos) {
        why_ = "the log says \"" + text + "\" by the end of the scenario, in: " + lineAt_(at);
        failedLine_ = scenario_.lines[nevers_[i]];
        detail_ = "    at: " + scenario_.steps[nevers_[i]] + "\n    " + why_ + "\n";
        return Verdict::FAIL;
      }
    }
    // The log's own rules, which every line of every scenario keeps.
    const std::string broken = SimBench::logRuleBroken(bench_->log());
    if (!broken.empty()) {
      why_ = "the log breaks its rules: " + broken;
      detail_ = "    " + why_ + "\n";
      return Verdict::FAIL;
    }
    // A board model that gave up settling - gates in a loop that never come
    // to rest - showed the firmware levels that mean nothing.
    if (bench_->rig.board.unstable()) {
      const std::string at = bench_->rig.board.unstableAt();
      why_ = "the board model did not settle" + (at.empty() ? std::string() : " at " + at) +
             ": what the firmware read from it means nothing";
      detail_ = "    " + why_ + "\n";
      return Verdict::FAIL;
    }
    return Verdict::PASS;
  }

  // What to print under the verdict line, and the scenario's line where it
  // failed (0: not at a step).
  const std::string& detail() const {
    return detail_;
  }
  int failedLine() const {
    return failedLine_;
  }

  void report() const {
    if (bench_ != nullptr) {
      printf("%s", bench_->report().c_str());
      printf("  %u ms simulated\n", (unsigned)bench_->milliseconds());
    }
  }

  void printLog() const {
    if (bench_ != nullptr) {
      printLines_(bench_->log());
    }
  }

  // The serial log, empty when the scenario never got a target.
  std::string log() const {
    return bench_ != nullptr ? bench_->log() : std::string();
  }
  // The longest refresh gap of the run, in microseconds, or 0.
  uint32_t refreshGapUs() const {
    return bench_ != nullptr ? bench_->longestRefreshGapUs() : 0;
  }
  template <typename Each>
  void eachFight(Each each) const {
    if (bench_ != nullptr) {
      bench_->eachFight(each);
    }
  }

 private:
  Verdict fail_(const std::string& why) {
    why_ = why;
    return Verdict::FAIL;
  }

  // fail_() with a text as printf() writes it.
  __attribute__((format(printf, 2, 3))) Verdict failf_(const char* format, ...) {
    va_list arguments;
    va_start(arguments, format);
    const int length = vsnprintf(nullptr, 0, format, arguments);
    va_end(arguments);
    std::vector<char> text((size_t)(length > 0 ? length : 0) + 1, '\0');
    va_start(arguments, format);
    vsnprintf(text.data(), text.size(), format, arguments);
    va_end(arguments);
    return fail_(text.data());
  }

  bool need_() {
    if (bench_ == nullptr) {
      why_ = "no target yet: the first step has to be \"target\"";
      return false;
    }
    return true;
  }

  // False, with the reason, when the target has no such board.
  bool needBoard_(uint8_t board, const std::string& why) {
    if (board == SimBench::NO_BOARD) {
      why_ = why;
      return false;
    }
    return true;
  }

  // A part or a net, on the board the cable is on unless it says "ei:" or
  // "kb:". False, with the reason, for either on a target without that board.
  bool boardOf_(std::string& name, uint8_t& board) {
    if (name.compare(0, 3, "kb:") == 0) {
      name.erase(0, 3);
      board = bench_->rig.keyboard;
      return needBoard_(board, "no keyboard on this target: kb:" + name);
    }
    if (name.compare(0, 3, "ei:") == 0) {
      name.erase(0, 3);
      board = bench_->rig.ei;
      return needBoard_(board, "no Expansion Interface on this target: ei:" + name);
    }
    board = bench_->rig.cable;
    return true;
  }

  // The part a word names (boardOf_). False, with the reason, when its board
  // or the part is not there.
  bool partOf_(const std::string& word, int& part) {
    std::string ref = word;
    uint8_t on = 0;
    if (!boardOf_(ref, on)) {
      return false;
    }
    part = bench_->rig.board.part(ref.c_str(), on);
    if (part < 0) {
      why_ = "no such part: " + word;
      return false;
    }
    return true;
  }

  // The net a word names, as partOf_() a part.
  bool netOf_(const std::string& word, uint16_t& net) {
    std::string name = word;
    uint8_t on = 0;
    if (!boardOf_(name, on)) {
      return false;
    }
    net = bench_->rig.board.net(name.c_str(), on);
    if (net == 0) {
      why_ = "no such net: " + word;
      return false;
    }
    return true;
  }

  // A step's usage, as its failure. Every verb that comes here is in the
  // table - step_() refuses the others first - so the fallback is there in
  // case one is not: fail_() with no text would crash.
  Verdict usage_(const std::string& verb) {
    const char* usage = usageOf(verb);
    return fail_(usage != nullptr ? usage : "not a step this bench knows");
  }

  // A quoted text: not empty.
  static bool text_(const std::string& word) {
    return !word.empty();
  }

  Verdict step_(const std::vector<std::string>& parts) {
    const std::string& verb = parts[0];
    if (verb == "target") {
      return target_(parts);
    }
    if (usageOf(verb) == nullptr) {
      return fail_("not a step this bench knows");
    }
    if (!need_()) {
      return Verdict::FAIL;
    }
    if (verb == "oled") {
      // What an operator does and what the log says on the way: the
      // judgements of a scenario are the same on every panel.
      static const char* const TAKEN[] = {"wait",  "expect", "refuse", "atleast", "atmost",
                                          "press", "hold",   "select", "idle",    "run"};
      const char* const* end = TAKEN + sizeof(TAKEN) / sizeof(TAKEN[0]);
      if (parts.size() < 2 || std::find(TAKEN, end, parts[1]) == end) {
        return usage_(verb);
      }
      return oled_ ? step_(std::vector<std::string>(parts.begin() + 1, parts.end()))
                   : Verdict::PASS;
    }
    SimBench::Rig& rig = bench_->rig;
    long number = 0;
    if (verb == "rom" && parts.size() == 2 && parts[1] == "level2") {
      const char* path = getenv("TRS80_M1_ROM");
      if (path == nullptr || path[0] == '\0') {
        why_ = "skipped: TRS80_M1_ROM does not name a Level II ROM image";
        return Verdict::SKIPPED;
      }
      if (!rig.loadRom(path)) {
        return fail_("cannot load the ROM image (12K, Rev G)");
      }
      bench_->boardChanged();
      return Verdict::PASS;
    }
    uint16_t sums[3];
    if (verb == "rom" && parts.size() == 5 && parts[1] == "sums" && hexWordOf(parts[2], sums[0]) &&
        hexWordOf(parts[3], sums[1]) && hexWordOf(parts[4], sums[2])) {
      if (!rig.setRomSums(sums[0], sums[1], sums[2])) {
        return fail_("rom sums: on a Rev G only");
      }
      bench_->boardChanged();
      return Verdict::PASS;
    }
    if (verb == "z80" && parts.size() == 2 && parts[1] == "running") {
      if (!rig.startZ80Behind() && !rig.startZ80OnBoard()) {
        return fail_("a Z80 runs on a Model I or behind an interface, not on this target");
      }
      bench_->boardChanged();
      return Verdict::PASS;
    }
    if (verb == "crystal" && parts.size() == 2 && numberOf(parts[1], 100000, 8000000, number) &&
        rig.eiClock >= 0) {
      rig.eiCrystalHz = (uint32_t)number;
      return Verdict::PASS;
    }
    if (verb == "screen" && parts.size() == 3 && numberOf(parts[1], 0, 15, number)) {
      if (bench_->cycles() != 0) {
        return fail_("the screen is written before the firmware runs");
      }
      return rig.printOnScreen((uint8_t)number, parts[2])
                 ? Verdict::PASS
                 : fail_("cannot write that line to a Model I's screen");
    }
    if (verb == "float" && parts.size() == 2 && (parts[1] == "high" || parts[1] == "low")) {
      bench_->setFloatingReadsHigh(parts[1] == "high");
      return Verdict::PASS;
    }
    if (verb == "pull-up" && parts.size() == 2 && parts[1] == "data") {
      if (!rig.fitDataPullUps()) {
        return fail_("pull-up data: no Model I on this target");
      }
      bench_->boardChanged();
      return Verdict::PASS;
    }
    if (verb == "fault") {
      return fault_(parts);
    }
    if ((verb == "wait" || verb == "expect") && parts.size() == 3 && text_(parts[1]) &&
        numberOf(parts[2], 1, 3600000, number)) {
      const size_t at = bench_->runUntilLog(parts[1].c_str(), (uint32_t)number, mark_);
      if (at == std::string::npos) {
        const std::string quoted = "\"" + parts[1] + "\"";
        if (!bench_->running()) {
          return fail_(stoppedText_() + ", before the log said " + quoted);
        }
        if (bench_->log().find(parts[1]) != std::string::npos) {
          return fail_(quoted + " was logged earlier, before the last match");
        }
        return fail_((verb == "wait" ? "never got there: the log did not say " + quoted
                                     : "expected " + quoted + " in the log") +
                     " within " + parts[2] + " ms");
      }
      mark_ = at + parts[1].size();
      return Verdict::PASS;
    }
    if (verb == "refuse" && parts.size() == 2 && text_(parts[1])) {
      return bench_->log().find(parts[1]) == std::string::npos
                 ? Verdict::PASS
                 : fail_("the log says \"" + parts[1] + "\"");
    }
    if (verb == "never" && parts.size() == 2 && text_(parts[1])) {
      nevers_.push_back(stepIndex_);
      return Verdict::PASS;
    }
    if (verb == "atleast" && parts.size() == 3 && text_(parts[1]) &&
        numberOf(parts[2], 0, 1000000, number)) {
      const std::string& log = bench_->log();
      const size_t at = log.rfind(parts[1]);
      if (at == std::string::npos) {
        return fail_("the log never says \"" + parts[1] + "\"");
      }
      long value = 0;
      size_t digits = 0;
      for (size_t i = at + parts[1].size(); i < log.size() && digits < 9; i++, digits++) {
        if (log[i] < '0' || log[i] > '9') {
          break;
        }
        value = value * 10 + (log[i] - '0');
      }
      if (digits == 0) {
        return fail_("no number after \"" + parts[1] + "\"");
      }
      return value >= number ? Verdict::PASS
                             : fail_("\"" + parts[1] + "\" " + std::to_string(value) +
                                     ", less than " + parts[2]);
    }
    if (verb == "atmost" && parts.size() == 3 && text_(parts[1]) &&
        numberOf(parts[2], 1, 1000000, number)) {
      const std::string& log = bench_->log();
      long count = 0;
      for (size_t at = log.find(parts[1]); at != std::string::npos;
           at = log.find(parts[1], at + parts[1].size())) {
        count++;
      }
      return count <= number ? Verdict::PASS
                             : fail_("the log says \"" + parts[1] + "\" " + std::to_string(count) +
                                     " times, more than " + parts[2]);
    }
    if (verb == "press" && (parts.size() == 2 || parts.size() == 3)) {
      Button button;
      long times = 1;
      if (!buttonOf(parts[1], button) ||
          (parts.size() == 3 && !numberOf(parts[2], 1, 100, times))) {
        return usage_(verb);
      }
      for (long i = 0; i < times; i++) {
        press_(button);
      }
      return Verdict::PASS;
    }
    if (verb == "hold" && parts.size() == 3) {
      Button button;
      if (!buttonOf(parts[1], button) || !numberOf(parts[2], 1, 60000, number)) {
        return usage_(verb);
      }
      press_(button, (uint32_t)number);
      return Verdict::PASS;
    }
    if (verb == "select" && parts.size() == 2 && text_(parts[1])) {
      return select_(parts[1]);
    }
    if (verb == "reset" && parts.size() == 2 && numberOf(parts[1], 1, 60000, number)) {
      const uint16_t net = rig.board.net("~{SYSRES}", rig.cable);
      if (net == 0) {
        return fail_("nothing on the cable has a RESET");
      }
      rig.board.stickNet(net, BoardSim::L0);
      bench_->boardChanged();
      bench_->runFor((uint32_t)number);
      rig.board.stickNet(net, BoardSim::LZ);
      bench_->boardChanged();
      bench_->runFor(1);
      return Verdict::PASS;
    }
    if (verb == "key" && parts.size() == 3 && (parts[2] == "down" || parts[2] == "up")) {
      if (!needBoard_(rig.keyboard, "no keyboard on this target: model-i or model-i+ei")) {
        return Verdict::FAIL;
      }
      bool found = false;
      for (uint8_t nth = 0; nth < 4; nth++) {
        const int key = rig.board.partByValue(parts[1].c_str(), rig.keyboard, nth);
        if (key >= 0) {
          rig.board.setLink(key, 0, parts[2] == "down");
          bench_->boardChanged();
          found = true;
        }
      }
      if (!found) {
        return fail_("no such key: " + parts[1]);
      }
      bench_->runFor(1);
      return Verdict::PASS;
    }
    if (verb == "idle" && parts.size() == 1) {
      bench_->waitForDisplay();
      return Verdict::PASS;
    }
    if (verb == "run" && parts.size() == 2 && numberOf(parts[1], 1, 3600000, number)) {
      bench_->runFor((uint32_t)number);
      return Verdict::PASS;
    }
    if (verb == "rules" && parts.size() >= 2 && parts[1] == "clean" && butList_(parts)) {
      sawRules_ = true;
      for (size_t i = 3; i < parts.size(); i++) {
        bool known = false;
        for (uint8_t r = 0; r < (uint8_t)Rule::COUNT; r++) {
          known = known || parts[i] == SimBench::ruleName((Rule)r);
        }
        if (!known) {
          return fail_("rules: no rule " + parts[i]);
        }
      }
      rulesStep_ = (int)stepIndex_;
      return rules_(parts);
    }
    if (verb == "fights" && parts.size() >= 2 && parts[1] == "none" && butList_(parts)) {
      sawFights_ = true;
      for (size_t i = 3; i < parts.size(); i += 2) {
        if (SimBench::busLine(parts[i].c_str()) == nullptr) {
          return fail_("fights: no line " + parts[i]);
        }
        double us = 0;
        if (i + 1 >= parts.size() || !durationOf_(parts[i + 1], us)) {
          return fail_("fights: " + parts[i] + " needs a time, such as 40us or 300ms");
        }
      }
      fightsStep_ = (int)stepIndex_;
      return fights_(parts);
    }
    if (verb == "refresh" && parts.size() == 3 && parts[1] == "below" &&
        numberOf(parts[2], 1, 1000000, number)) {
      if (bench_->refreshCycles() == 0) {
        return fail_("no refresh cycle was seen");
      }
      if (bench_->unrefreshedHolds() != 0) {
        return fail_(
            "a bus hold made 128 memory cycles and not 128 refresh cycles: "
            "its refresh stopped");
      }
      if (bench_->longestRefreshGapUs() >= (uint32_t)number) {
        return failf_("a DRAM row went %u us without a cycle, below %s us asked",
                      (unsigned)bench_->longestRefreshGapUs(), parts[2].c_str());
      }
      return Verdict::PASS;
    }
    long oledFigure = 0;
    if (verb == "ram" && (parts.size() == 4 || parts.size() == 6) && parts[1] == "used" &&
        parts[2] == "below" && numberOf(parts[3], 1, 8192, number) &&
        (parts.size() == 4 || (parts[4] == "oled" && numberOf(parts[5], 1, 8192, oledFigure)))) {
      return ramUsed_(parts[3], parts.size() == 6 ? parts[5] : std::string());
    }
    if (verb == "trace" && parts.size() == 3 && parts[1] == "start" && traceName_(parts[2])) {
      return bench_->startTrace(parts[2])
                 ? Verdict::PASS
                 : fail_("cannot write sim/build/traces/" + parts[2] + ".vcd");
    }
    if (verb == "trace" && parts.size() == 2 && parts[1] == "stop") {
      return bench_->stopTrace() != 0 ? Verdict::PASS : fail_("no line moved while it was traced");
    }
    if (verb == "joystick" && parts.size() == 2 && parts[1] == "fitted") {
      bench_->fitJoystick();
      return Verdict::PASS;
    }
    if (verb == "joystick" && parts.size() == 2) {
      static const struct {
        const char* word;
        int x;
        int y;
      } positions[] = {{"centre", 0, 0},    {"up", 0, -1},        {"down", 0, 1},
                       {"left", -1, 0},     {"right", 1, 0},      {"up-left", -1, -1},
                       {"up-right", 1, -1}, {"down-left", -1, 1}, {"down-right", 1, 1}};
      const size_t count = sizeof(positions) / sizeof(positions[0]);
      size_t position = 0;
      while (position < count && parts[1] != positions[position].word) {
        position++;
      }
      const bool button = parts[1] == "press" || parts[1] == "release";
      if (position < count || button) {
        if (!bench_->joystickFitted()) {
          return fail_("no joystick fitted: \"joystick fitted\" comes first");
        }
        if (button) {
          bench_->setJoystickButton(parts[1] == "press");
        } else {
          bench_->setJoystick(positions[position].x, positions[position].y);
        }
        return Verdict::PASS;
      }
    }
    if (verb == "mega" && parts.size() == 2 && parts[1] == "reset") {
      bench_->resetMega();
      return Verdict::PASS;
    }
    if (verb == "mega" && parts.size() == 3 && parts[1] == "jump" && parts[2] == "0") {
      bench_->jumpToStart();
      return Verdict::PASS;
    }
    if (verb == "allow" && parts.size() >= 2 && parts[1] == "ei-writes" && butList_(parts)) {
      uint32_t takenOut = 0;
      for (size_t i = 3; i < parts.size(); i++) {
        uint16_t address = 0;
        if (!hexWordOf(parts[i], address) || address < 0x37E0 || address > 0x37FF) {
          return usage_(verb);
        }
        takenOut |= (uint32_t)1 << (address - 0x37E0);
      }
      bench_->allowEiWrites(takenOut);
      return Verdict::PASS;
    }
    if (verb == "plug" && parts.size() == 2 && parts[1] == "printer") {
      if (!needBoard_(rig.ei, "plug printer: no Expansion Interface on this target")) {
        return Verdict::FAIL;
      }
      BoardSim::fitPrinterPlug(rig.board, rig.ei);
      return Verdict::PASS;
    }
    if (verb == "cassette" && parts.size() == 2 && parts[1] == "cable") {
      if (!rig.fitCassetteCable()) {
        return fail_("cassette cable: no Model I on this target");
      }
      bench_->boardChanged();
      return Verdict::PASS;
    }
    if (verb == "cassette" && parts.size() == 3 && parts[1] == "fault") {
      static const struct {
        const char* word;
        SimBench::CassetteCable::Fault path;
      } paths[] = {{"relay", SimBench::CassetteCable::Fault::RELAY},
                   {"ladder", SimBench::CassetteCable::Fault::LADDER},
                   {"input", SimBench::CassetteCable::Fault::INPUT}};
      for (size_t i = 0; i < sizeof(paths) / sizeof(paths[0]); i++) {
        if (parts[2] == paths[i].word) {
          if (!rig.cassette.fitted()) {
            return fail_("no cassette cable: \"cassette cable\" comes first");
          }
          rig.cassette.fault(rig.board, paths[i].path);
          bench_->boardChanged();
          return Verdict::PASS;
        }
      }
    }
    if (verb == "restart" && parts.size() == 2 && parts[1] == "allowed") {
      restartsAllowed_++;
      return Verdict::PASS;
    }
    return usage_(verb);
  }

  // "clean", "none" or "ei-writes", alone or followed by "but" and at least
  // one name.
  static bool butList_(const std::vector<std::string>& parts) {
    return parts.size() == 2 || (parts.size() >= 4 && parts[2] == "but");
  }

  // A time such as 40us or 300ms, in microseconds; more than nothing.
  static bool durationOf_(const std::string& word, double& us) {
    const size_t digits = word.find_first_not_of("0123456789");
    if (digits == 0 || digits == std::string::npos || digits > 9) {
      return false;
    }
    const std::string unit = word.substr(digits);
    const double value = atof(word.substr(0, digits).c_str());
    if (unit == "us") {
      us = value;
    } else if (unit == "ms") {
      us = value * 1000.0;
    } else {
      return false;
    }
    return us > 0;
  }

  // A trace's name becomes a file name: letters, digits, '-' and '_'.
  static bool traceName_(const std::string& name) {
    if (name.empty()) {
      return false;
    }
    for (size_t i = 0; i < name.size(); i++) {
      const char c = name[i];
      if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') ||
            c == '-' || c == '_')) {
        return false;
      }
    }
    return true;
  }

  // "ram used below <figure> [oled <oledFigure>]": the most the heap and the
  // stack held together, against the figure of the image's display. An OLED
  // keeps its 1 KB frame buffer on the heap (scripts/size_check.sh), so its
  // figure is another, and a step that gives none for it fails there.
  Verdict ramUsed_(const std::string& figure, const std::string& oledFigure) {
    if (oled_ && oledFigure.empty()) {
      return fail_("HARNESS_DISPLAY is " + display_ +
                   ", whose frame buffer is on the heap: the step has no oled figure");
    }
    const uint32_t most = bench_->heapAndStackMost();
    if (most == SimBench::RAM_NOT_MEASURED) {
      return fail_("nothing measured: the firmware has not run");
    }
    const Display display = displaySaid_();
    if (display == Display::NOT_SAID) {
      return fail_(
          "the log does not say yet which display the firmware drives (\"Boot: display\")");
    }
    if (display == Display::DIFFERS) {
      return Verdict::FAIL;
    }
    if (most == SimBench::RAM_UNKNOWN) {
      return fail_("no ELF beside the image: where the heap ends is not known");
    }
    const std::string& asked = oled_ ? oledFigure : figure;
    if (most >= (uint32_t)atol(asked.c_str())) {
      return failf_("the heap and the stack held %u bytes together, below %s asked%s",
                    (unsigned)most, asked.c_str(), oled_ ? " for an OLED" : "");
    }
    return Verdict::PASS;
  }

  // Whether the display the firmware says it drives - the first word of its
  // "Boot: display" line, the panel's name - is the one HARNESS_DISPLAY
  // names, which decides the steps marked oled and the oled figures: an
  // image of another panel would be judged by steps and figures not written
  // for it. Only an OLED or not is told apart; DIFFERS sets why_.
  enum class Display { NOT_SAID, AGREES, DIFFERS };
  Display displaySaid_() {
    static const std::string BOOT_DISPLAY = "] Boot: display ";
    const std::string& log = bench_->log();
    const size_t at = log.rfind(BOOT_DISPLAY);
    const size_t from = at + BOOT_DISPLAY.size();
    if (at == std::string::npos || log.find('\n', from) == std::string::npos) {
      return Display::NOT_SAID;  // not yet, or the line is still being sent
    }
    const std::string panel = log.substr(from, log.find_first_of(" ,\r\n", from) - from);
    if (oled_ ? panel == display_ : !isOled(panel)) {
      return Display::AGREES;
    }
    why_ = "the firmware drives the " + panel + " (\"Boot: display\"), and HARNESS_DISPLAY is " +
           (display_.empty() ? std::string("not set") : display_) +
           ", by which the steps marked oled and the oled figures are taken";
    return Display::DIFFERS;
  }

  // The binding rules, now, against a "rules" step's exemptions.
  Verdict rules_(const std::vector<std::string>& parts) {
    bench_->judgeNow();
    for (uint8_t i = 0; i < (uint8_t)Rule::COUNT; i++) {
      if (bench_->rule((Rule)i).count != 0 && !allowed_(parts, SimBench::ruleName((Rule)i))) {
        return fail_(std::string("rule broken: ") + SimBench::ruleName((Rule)i) +
                     " (docs/constraints.md, section " + SimBench::ruleSection((Rule)i) +
                     ")\n    the last log line before it: " +
                     lastLineBefore_(bench_->rule((Rule)i).firstLog));
      }
    }
    return Verdict::PASS;
  }

  // The fights so far, against a "fights" step's bounds: "but" is followed
  // by pairs, a line and how long it may be fought over in all.
  Verdict fights_(const std::vector<std::string>& parts) {
    std::vector<std::pair<std::string, double> > bounds;
    for (size_t i = 3; i + 1 < parts.size(); i += 2) {
      double us = 0;
      durationOf_(parts[i + 1], us);
      bounds.push_back(std::make_pair(parts[i], us));
    }
    for (uint8_t i = 0; i < SimBench::BUS_LINE_COUNT; i++) {
      const char* name = SimBench::BUS_LINES[i].name;
      const SimBench::LineRecord* line = bench_->line(name);
      if (line == nullptr || line->fights == 0) {
        continue;
      }
      const double fought = bench_->fightUs(*line);
      bool exempt = false;
      for (size_t b = 0; b < bounds.size(); b++) {
        if (bounds[b].first != name) {
          continue;
        }
        exempt = true;
        if (fought >= bounds[b].second) {
          return failf_("the Mega fought the board on %s for %.1f us, %u time(s): %.0f us allowed",
                        name, fought, (unsigned)line->fights, bounds[b].second);
        }
      }
      if (!exempt) {
        failf_("the Mega fought the board on %s %u time(s), %.1f us in all", name,
               (unsigned)line->fights, fought);
        why_ += "\n    the last log line before the first: " + lastLineBefore_(line->firstLog);
        return Verdict::FAIL;
      }
    }
    return Verdict::PASS;
  }

  // A "rules" or "fights" step judged once more at the end of the scenario,
  // or nothing when there was none.
  Verdict atEnd_(int index, Verdict (Run::*judge)(const std::vector<std::string>&)) {
    if (index < 0) {
      return Verdict::PASS;
    }
    if ((this->*judge)(words(scenario_.steps[(size_t)index])) == Verdict::PASS) {
      return Verdict::PASS;
    }
    why_ = "judged again at the end of the scenario: " + why_;
    failedLine_ = scenario_.lines[(size_t)index];
    detail_ = "    at: " + scenario_.steps[(size_t)index] + "\n    " + why_ + "\n" + tail_();
    return Verdict::FAIL;
  }

  static bool allowed_(const std::vector<std::string>& parts, const char* name) {
    // "clean but a b" and "none but a b"
    for (size_t i = 3; i < parts.size(); i++) {
      if (parts[2] == "but" && parts[i] == name) {
        return true;
      }
    }
    return false;
  }

  Verdict target_(const std::vector<std::string>& parts) {
    if (bench_ != nullptr) {
      return fail_("a scenario has one target");
    }
    Target target = Target::NOTHING;
    BoardSim::Revision revision = BoardSim::Revision::G;
    const std::string kind = parts.size() > 1 ? parts[1] : "";
    if (kind == "nothing" && parts.size() == 2) {
      target = Target::NOTHING;
    } else if (kind == "ei" && parts.size() == 2) {
      target = Target::EI_ALONE;
    } else if (kind == "ei-outward" && parts.size() == 2) {
      target = Target::EI_OUTWARD;
    } else if ((kind == "model-i" || kind == "model-i+ei") && parts.size() == 3 &&
               revisionOf(parts[2], revision)) {
      target = kind == "model-i" ? Target::MODEL_I : Target::MODEL_I_WITH_EI;
    } else {
      return usage_("target");
    }
    bench_ = new MonitoredBench(hexPath_, target, revision);
    if (!bench_->loaded()) {
      return fail_(std::string("cannot load the firmware image ") + hexPath_ + ": " +
                   bench_->loadError());
    }
    if (!linesPath_.empty() && !bench_->startLineTrace(linesPath_)) {
      return fail_("cannot write " + linesPath_);
    }
    return Verdict::PASS;
  }

  Verdict fault_(const std::vector<std::string>& parts) {
    BoardSim::Board& board = bench_->rig.board;
    int part = 0;
    uint16_t net = 0;
    if (parts.size() == 3 && parts[1] == "remove") {
      if (!partOf_(parts[2], part)) {
        return Verdict::FAIL;
      }
      board.removePart(part);
      bench_->boardChanged();
      return Verdict::PASS;
    }
    if (parts.size() == 5 && parts[1] == "pin") {
      if (!partOf_(parts[2], part)) {
        return Verdict::FAIL;
      }
      long pin = 0;
      bool hasPin = false;
      if (numberOf(parts[3], 1, 255, pin)) {
        const std::vector<BoardSim::Board::PartPin> pins = board.pinsOf(part);
        for (size_t i = 0; i < pins.size(); i++) {
          hasPin = hasPin || pins[i].number == pin;
        }
      }
      if (!hasPin) {
        return fail_("no pin " + parts[3] + " on " + parts[2] + " that the model connects");
      }
      BoardSim::PinFault fault;
      if (parts[4] == "low") {
        fault = BoardSim::PinFault::STUCK_LOW;
      } else if (parts[4] == "high") {
        fault = BoardSim::PinFault::STUCK_HIGH;
      } else if (parts[4] == "open") {
        fault = BoardSim::PinFault::OPEN;
      } else if (parts[4] == "none") {
        fault = BoardSim::PinFault::NONE;
      } else {
        return fail_("fault pin: <part> <pin> low | high | open | none");
      }
      board.faultPin(part, (uint8_t)pin, fault);
      bench_->boardChanged();
      return Verdict::PASS;
    }
    if (parts.size() == 4 && parts[1] == "net") {
      if (!netOf_(parts[2], net)) {
        return Verdict::FAIL;
      }
      if (parts[3] != "low" && parts[3] != "high" && parts[3] != "none") {
        return fail_("fault net: <name> low | high | none");
      }
      // none: the short taken away, as RESET is let go.
      board.stickNet(net, parts[3] == "low"    ? BoardSim::L0
                          : parts[3] == "high" ? BoardSim::L1
                                               : BoardSim::LZ);
      bench_->boardChanged();
      return Verdict::PASS;
    }
    if (parts.size() == 5 && parts[1] == "link") {
      if (!partOf_(parts[2], part)) {
        return Verdict::FAIL;
      }
      long pair = 0;
      bool hasPair = false;
      if (numberOf(parts[3], 0, 255, pair)) {
        const std::vector<BoardSim::Board::PartLink> links = board.linksOf(part);
        for (size_t i = 0; i < links.size(); i++) {
          hasPair = hasPair || links[i].pair == pair;
        }
      }
      if (!hasPair) {
        return fail_("no link " + parts[3] + " on " + parts[2] + " that the model knows");
      }
      if (parts[4] != "open" && parts[4] != "closed") {
        return fail_("fault link: <part> <pair> open | closed");
      }
      board.setLink(part, (uint8_t)pair, parts[4] == "closed");
      bench_->boardChanged();
      return Verdict::PASS;
    }
    if (parts.size() == 4 && parts[1] == "bridge") {
      // Both boards before either net: a step wrong in both ways says that a
      // board is missing.
      std::string a = parts[2];
      std::string b = parts[3];
      uint8_t onA = 0;
      uint8_t onB = 0;
      uint16_t other = 0;
      if (!boardOf_(a, onA) || !boardOf_(b, onB) || !netOf_(parts[2], net) ||
          !netOf_(parts[3], other)) {
        return Verdict::FAIL;
      }
      board.bridge(net, other);
      bench_->boardChanged();
      return Verdict::PASS;
    }
    return usage_("fault");
  }

  // ---------------------------------------------------------------------
  // Menus: which is open and which row it stands on, from the log
  // ---------------------------------------------------------------------

  // The open menu's table, or nullptr.
  const MenuTable* openMenu_() const {
    for (size_t i = 0; i < menus_.size(); i++) {
      if (menus_[i].title == openTitle_) {
        return &menus_[i];
      }
    }
    return nullptr;
  }

  // The row a menu stands on when it opens.
  int openingRow_(const MenuTable& menu) const {
    if (menu.opens == "first") {
      return 0;
    }
    if (menu.opens == "revision") {
      for (size_t i = 0; i < menu.rows.size(); i++) {
        if (menu.rows[i] == revision_) {
          return (int)i;
        }
      }
      return 0;
    }
    std::map<std::string, int>::const_iterator kept = kept_.find(menu.opens);
    return kept == kept_.end() ? 0 : kept->second;
  }

  // Reads the log written since the last call: a screen opening, a row
  // selected - which the library logs, at its debug level, with its number
  // and label - the board revision set, and the firmware starting again.
  void followMenus_() {
    // A wait that matched "opening screen '...'" can come back before that
    // line has ended; it ends a fraction of a millisecond later.
    {
      const std::string& text = bench_->log();
      const size_t last = text.rfind('\n');
      const size_t start = last == std::string::npos ? 0 : last + 1;
      if (text.find(OPENING_SCREEN, start) != std::string::npos) {
        bench_->runUntilLog("\n", 100, start);
      }
    }
    const std::string& log = bench_->log();
    while (menuScan_ < log.size()) {
      const size_t end = log.find('\n', menuScan_);
      if (end == std::string::npos) {
        break;
      }
      const std::string line = log.substr(menuScan_, end - menuScan_);
      menuScan_ = end + 1;
      if (startsAgain_(line)) {
        // Its menus stand on their first rows again, the revision is the
        // one of a power-on, and no screen is open until one is logged.
        kept_.clear();
        revision_ = "Unknown";
        openTitle_.clear();
        row_ = -1;
        continue;
      }
      static const std::string opening = OPENING_SCREEN;
      static const std::string selecting = "]: actionTaken(): item ";
      static const std::string revision = "Config: board revision ";
      size_t at;
      if ((at = line.find(opening)) != std::string::npos) {
        const size_t from = at + opening.size();
        openTitle_ = line.substr(from, line.find('\'', from) - from);
        const MenuTable* menu = openMenu_();
        row_ = menu != nullptr ? openingRow_(*menu) : -1;
      } else if (line.find(MENU_SELECTION) != std::string::npos &&
                 (at = line.find(selecting)) != std::string::npos) {
        const int row = atoi(line.c_str() + at + selecting.size());
        const size_t quote = line.find('\'', at);
        selected_ = quote == std::string::npos
                        ? ""
                        : line.substr(quote + 1, line.find('\'', quote + 1) - quote - 1);
        selections_++;
        const MenuTable* menu = openMenu_();
        if (menu != nullptr) {
          row_ = row;
          if (menu->opens != "first" && menu->opens != "revision") {
            kept_[menu->opens] = row;
          }
        }
      } else if ((at = line.find(revision)) != std::string::npos) {
        const size_t arrow = line.find(" -> ", at);
        if (arrow != std::string::npos) {
          revision_ = line.substr(arrow + 4);
          revision_.erase(revision_.find_last_not_of(" \r") + 1);
        }
      }
    }
  }

  // Whether a line of the log is the firmware's first line again: a start,
  // as Bench.h counts them. The line ends with it, since a start can cut the
  // line that was being written.
  bool startsAgain_(std::string line) const {
    const std::string& first = bench_->firstLine();
    if (!line.empty() && line[line.size() - 1] == '\r') {
      line.erase(line.size() - 1);
    }
    return !first.empty() && line.size() >= first.size() &&
           line.compare(line.size() - first.size(), std::string::npos, first) == 0;
  }

  // A press of a button, the row of an open menu followed.
  void press_(Button button, uint32_t downMs = 200) {
    followMenus_();
    const MenuTable* menu = openMenu_();
    if (menu != nullptr && row_ >= 0 && (button == Button::UP || button == Button::DOWN)) {
      const int rows = (int)menu->rows.size();
      row_ = (row_ + (button == Button::DOWN ? 1 : rows - 1)) % rows;
    }
    bench_->press(button, downMs);
  }

  Verdict select_(const std::string& label) {
    if (menus_.empty()) {
      return fail_("select: cannot read sim/scenarios/menus.txt");
    }
    followMenus_();
    const MenuTable* menu = openMenu_();
    if (menu == nullptr) {
      return fail_(openTitle_.empty() ? std::string("select: no screen is open yet")
                                      : "select: the screen open is '" + openTitle_ +
                                            "', which sim/scenarios/menus.txt does not list");
    }
    int wanted = -1;
    for (size_t i = 0; i < menu->rows.size(); i++) {
      if (menu->rows[i] == label) {
        wanted = (int)i;
      }
    }
    if (wanted < 0) {
      return fail_("select: menu '" + menu->title + "' has no row \"" + label + "\"");
    }
    // The shorter way round: the menus wrap at both ends.
    const int rows = (int)menu->rows.size();
    const int down = (wanted - row_ + rows) % rows;
    const Button way = down <= rows - down ? Button::DOWN : Button::UP;
    for (int i = 0; i < (way == Button::DOWN ? down : rows - down); i++) {
      press_(way);
    }
    const uint32_t before = selections_;
    const size_t logged = bench_->log().size();
    press_(Button::SELECT);
    bench_->runUntilLog(MENU_SELECTION, 2000, logged);
    followMenus_();
    if (selections_ == before) {
      return fail_("select: the menu did not log a selection");
    }
    if (selected_ != label) {
      return fail_("select: the menu selected \"" + selected_ + "\", not \"" + label + "\"");
    }
    return Verdict::PASS;
  }

  // The last whole line the log had when it was `size` long: where the
  // firmware was when a rule broke, as near as the buffered serial line
  // tells it.
  std::string lastLineBefore_(size_t size) const {
    const std::string& log = bench_->log();
    if (size > log.size()) {
      size = log.size();
    }
    const size_t end = size == 0 ? std::string::npos : log.rfind('\n', size - 1);
    if (end == std::string::npos) {
      return "(nothing logged yet)";
    }
    const size_t start = end == 0 ? std::string::npos : log.rfind('\n', end - 1);
    std::string line = log.substr(start == std::string::npos ? 0 : start + 1,
                                  end - (start == std::string::npos ? 0 : start + 1));
    if (!line.empty() && line[line.size() - 1] == '\r') {
      line.erase(line.size() - 1);
    }
    return line;
  }

  // The line of the log that holds position `at`.
  std::string lineAt_(size_t at) const {
    const std::string& log = bench_->log();
    const size_t before = log.rfind('\n', at);
    const size_t begin = before == std::string::npos ? 0 : before + 1;
    const size_t end = log.find('\n', at);
    std::string line = log.substr(begin, (end == std::string::npos ? log.size() : end) - begin);
    if (!line.empty() && line[line.size() - 1] == '\r') {
      line.erase(line.size() - 1);
    }
    return line;
  }

  // "the simulated Mega stopped after <ms> ms"
  std::string stoppedText_() const {
    char text[64];
    snprintf(text, sizeof(text), "the simulated Mega stopped after %u ms",
             (unsigned)bench_->milliseconds());
    return text;
  }

  // The serial log since the last match, at most its last 12 lines (400 with
  // -v), for whoever reads a failure.
  std::string tail_() const {
    if (bench_ == nullptr) {
      return "";
    }
    const std::string& log = bench_->log();
    // A match ends inside its line: what follows begins with the next one.
    // Before any match, the whole log.
    size_t begin = 0;
    if (mark_ != 0) {
      const size_t end = mark_ < log.size() ? log.find('\n', mark_) : std::string::npos;
      begin = end == std::string::npos ? log.size() : end + 1;
    }
    size_t from = log.size();
    int lines = 0;
    for (; lines < (verbose_ ? 400 : 12) && from > begin; lines++) {
      const size_t at = log.rfind('\n', from - 2);
      from = at == std::string::npos || at + 1 < begin ? begin : at + 1;
    }
    if (from >= log.size()) {
      return "    nothing was logged since the last match\n";
    }
    std::string text = from > begin ? "    the log since the last match, its last lines:\n"
                                    : "    the log since the last match:\n";
    return text + indented_(log.substr(from));
  }

  static std::string indented_(const std::string& log) {
    std::istringstream text(log);
    std::string line;
    std::string out;
    while (std::getline(text, line)) {
      if (!line.empty() && line[line.size() - 1] == '\r') {
        line.erase(line.size() - 1);
      }
      out += "      " + line + "\n";
    }
    return out;
  }

  static void printLines_(const std::string& log) {
    printf("%s", indented_(log).c_str());
  }

  const char* hexPath_;
  const Scenario& scenario_;
  bool verbose_;
  std::string display_;         // HARNESS_DISPLAY, or empty
  bool oled_;                   // and whether it is an OLED
  bool displayAgreed_ = false;  // the firmware's "Boot: display" line agreed with it
  std::string linesPath_;       // the trace of every line (-T), or empty
  MonitoredBench* bench_;
  size_t mark_;
  uint32_t restartsAllowed_ = 0;
  std::string why_;
  std::string detail_;
  int failedLine_;
  bool sawRules_ = false;
  bool sawFights_ = false;
  size_t stepIndex_ = 0;        // the step being taken
  int rulesStep_ = -1;          // the last "rules" step, judged again at the end
  int fightsStep_ = -1;         // the last "fights" step, too
  std::vector<size_t> nevers_;  // the "never" steps, judged at the end
  // Menus (followMenus_)
  std::vector<MenuTable> menus_;  // sim/scenarios/menus.txt, empty when it cannot be read
  size_t menuScan_ = 0;
  std::string openTitle_;
  int row_ = -1;
  std::map<std::string, int> kept_;
  std::string revision_ = "Unknown";
  std::string selected_;
  uint32_t selections_ = 0;
};

}  // namespace

// What a run of many scenarios judged, and the worst it saw: for the end of
// the output with -v, and for CI's summary of the job.
struct Summary {
  std::string boot;         // the Boot lines of the first scenario that has them
  uint32_t worstGapUs = 0;  // the longest refresh gap of any scenario
  std::string worstGapIn;   // and which
  struct Fight {
    uint32_t count;
    double us;
  };
  std::map<std::string, Fight> fights;  // by line, over all scenarios

  void add(const std::string& name, const Run& run) {
    if (boot.empty()) {
      std::istringstream lines(run.log());
      std::string line;
      while (std::getline(lines, line)) {
        if (line.find("] Boot: ") != std::string::npos) {
          boot += "  " + line + "\n";
        }
      }
    }
    if (run.refreshGapUs() > worstGapUs) {
      worstGapUs = run.refreshGapUs();
      worstGapIn = name;
    }
    run.eachFight([this](const char* line, uint32_t count, double us) {
      Fight& fight = fights[line];
      fight.count += count;
      fight.us += us;
    });
  }

  std::string text(const char* image) const {
    std::string out = std::string("Image ") + image + "\n" + boot;
    char line[200];
    snprintf(line, sizeof(line), "Longest refresh gap: %u us (%s)\n", (unsigned)worstGapUs,
             worstGapIn.empty() ? "no scenario held the bus with refresh" : worstGapIn.c_str());
    out += line;
    if (fights.empty()) {
      out += "Fights: none\n";
    }
    for (std::map<std::string, Fight>::const_iterator i = fights.begin(); i != fights.end(); ++i) {
      snprintf(line, sizeof(line), "Fights on %s: %u, %.1f us together\n", i->first.c_str(),
               (unsigned)i->second.count, i->second.us);
      out += line;
    }
    return out;
  }
};

// A scenario's file name without its folder and ".scn": what its log is
// called in sim/build/logs.
std::string stemOf(const std::string& path) {
  const size_t slash = path.find_last_of('/');
  std::string stem = slash == std::string::npos ? path : path.substr(slash + 1);
  if (stem.size() > 4 && stem.compare(stem.size() - 4, 4, ".scn") == 0) {
    stem.erase(stem.size() - 4);
  }
  return stem;
}

// Makes a folder and the folders above it that are not there. False when it
// is not a folder after all.
bool makeFolder(const std::string& path) {
  for (size_t at = path.find('/', 1); at != std::string::npos; at = path.find('/', at + 1)) {
    mkdir(path.substr(0, at).c_str(), 0777);
  }
  mkdir(path.c_str(), 0777);
  struct stat status;
  return stat(path.c_str(), &status) == 0 && S_ISDIR(status.st_mode);
}

int main(int argc, char** argv) {
  bool verbose = false;
  bool wholeLog = false;
  bool logFiles = false;
  std::string traceFolder;  // -T
  std::vector<const char*> paths;
  for (int i = 1; i < argc; i++) {
    if (strcmp(argv[i], "-v") == 0) {
      verbose = true;
    } else if (strcmp(argv[i], "-l") == 0) {
      wholeLog = true;
    } else if (strcmp(argv[i], "-L") == 0) {
      logFiles = true;
    } else if (strcmp(argv[i], "-T") == 0 && i + 1 < argc && argv[i + 1][0] != '-') {
      traceFolder = argv[++i];
    } else if (strcmp(argv[i], "-T") == 0) {
      fprintf(stderr, "bench: -T wants the folder to write the traces to\n");
      paths.clear();
      break;
    } else if (argv[i][0] == '-') {
      fprintf(stderr, "bench: unknown option %s\n", argv[i]);
      paths.clear();
      break;
    } else {
      paths.push_back(argv[i]);
    }
  }
  if (paths.size() < 2) {
    fprintf(stderr, "usage: bench <firmware.hex> <scenario>... [-v] [-l] [-L] [-T <folder>]\n");
    return 2;
  }
  if (logFiles) {
    mkdir("sim/build", 0777);
    mkdir("sim/build/logs", 0777);
  }
  if (!traceFolder.empty() && !makeFolder(traceFolder)) {
    fprintf(stderr, "bench: -T: %s is not a folder and cannot be made one\n", traceFolder.c_str());
    return 2;
  }
  Summary summary;
  std::vector<uint8_t> image;
  uint32_t imageStart = 0;  // where the image begins; the bench loads it as it is
  std::string why;
  if (!SimBench::readIntelHex(paths[0], image, imageStart, why)) {
    fprintf(stderr, "bench: cannot load the firmware image %s: %s\n", paths[0], why.c_str());
    return 2;
  }
  const char* displayVariable = getenv("HARNESS_DISPLAY");
  const std::string display = displayVariable != nullptr ? displayVariable : "";
  printf("Firmware image %s: %u bytes", paths[0], (unsigned)image.size());
  if (!display.empty()) {
    printf(", HARNESS_DISPLAY %s%s", display.c_str(),
           isOled(display) ? ": the steps marked oled and the oled figures" : "");
  }
  printf("\n");
  int failed = 0;
  int skipped = 0;
  const std::chrono::steady_clock::time_point began = std::chrono::steady_clock::now();
  for (size_t i = 1; i < paths.size(); i++) {
    Scenario scenario;
    if (!readScenario(paths[i], scenario)) {
      printf("FAIL  %s\n    cannot read the scenario\n", paths[i]);
      failed++;
      continue;
    }
    const std::chrono::steady_clock::time_point start = std::chrono::steady_clock::now();
    const std::string traced = traceFolder.empty() ? "" : traceFolder + "/" + stemOf(scenario.path);
    Run run(paths[0], scenario, verbose, display, traced.empty() ? "" : traced + ".trace");
    const Verdict verdict = run.go();
    const double seconds =
        std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
    // The verdict first, then what it rests on. A failure names the file and
    // the line of the step that failed.
    if (verdict == Verdict::FAIL) {
      printf("FAIL  %s", scenario.path.c_str());
      if (run.failedLine() != 0) {
        printf(":%d", run.failedLine());
      }
      printf("  %s  (%.1f s)\n", scenario.name.c_str(), seconds);
    } else {
      printf("%s  %s  (%.1f s)\n", verdict == Verdict::PASS ? "PASS" : "SKIP",
             scenario.name.c_str(), seconds);
    }
    printf("%s", run.detail().c_str());
    if (wholeLog) {
      run.printLog();
    }
    if (verbose || verdict == Verdict::FAIL) {
      run.report();
    }
    std::vector<std::string> logPaths;
    if (logFiles) {
      logPaths.push_back("sim/build/logs/" + stemOf(scenario.path) + ".log");
    }
    if (!traced.empty()) {
      logPaths.push_back(traced + ".log");
    }
    for (size_t p = 0; p < logPaths.size(); p++) {
      std::ofstream out(logPaths[p].c_str());
      out << run.log();
      if (!out) {
        fprintf(stderr, "bench: cannot write %s\n", logPaths[p].c_str());
      }
    }
    summary.add(scenario.name, run);
    failed += verdict == Verdict::FAIL ? 1 : 0;
    skipped += verdict == Verdict::SKIPPED ? 1 : 0;
  }
  const double total =
      std::chrono::duration<double>(std::chrono::steady_clock::now() - began).count();
  printf("%d scenario(s): %d failed, %d skipped, %.1f s\n", (int)paths.size() - 1, failed, skipped,
         total);
  if (verbose) {
    printf("%s", summary.text(paths[0]).c_str());
  }
  // In CI, the job's page has what this run judged, whether it passed or not.
  const char* stepSummary = getenv("GITHUB_STEP_SUMMARY");
  if (verbose && stepSummary != nullptr && stepSummary[0] != '\0') {
    std::ofstream out(stepSummary, std::ios::app);
    out << "### Simulated bench\n\n```text\n"
        << (int)paths.size() - 1 << " scenario(s): " << failed << " failed, " << skipped
        << " skipped\n"
        << summary.text(paths[0]) << "```\n";
  }
  return failed == 0 ? 0 : 1;
}
