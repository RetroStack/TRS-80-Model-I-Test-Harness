// The simulated bench's command line: runs scenarios against a firmware image.
//
//   bench <firmware.hex> <scenario>... [-v] [-l]
//
//   -v  the monitors' report after every scenario, and more of the log when
//       one fails
//   -l  the whole serial log of every scenario
//
// A scenario is a text file: what is on the cable, what is broken on it, what
// the operator does, and what the firmware has to say on its serial port.
// One step per line; '#' starts a comment.
//
//   name     <text>                     what the scenario shows
//   target   nothing | model-i <rev> | model-i+ei <rev> | ei | ei-outward
//                                       <rev>: reva, revd, reve, revg
//                                       ei-outward: the cable on the outward
//                                       connector of an Expansion Interface
//   z80      running                    with ei or ei-outward: a Model I runs
//                                       behind the interface - RAS* and RD*
//                                       move on its bus connector
//   crystal  <Hz>                       the crystal fitted in the Expansion
//                                       Interface; 4000000 unless said
//   rom      level2                     the ROM image named by TRS80_M1_ROM
//                                       (12K); without it the scenario is skipped
//   screen   <line> "<text>"            a line of the Model I's screen, 0 to
//                                       15, as its ROM left it; before the
//                                       firmware runs
//   float    high | low                 what an undriven line reads
//   fault    remove <part>              a part out of its socket
//   fault    pin <part> <pin> low | high | open | none
//                                       none takes the fault back: a chip
//                                       that has been pulled, or mended
//   fault    net <name> low | high      a line shorted to a rail
//   fault    bridge <name> <name>       two lines shorted to each other
//                                       a part of the Expansion Interface is
//                                       written ei:<part>, a net ei:<name>
//   wait     "<text>" <ms>              run until the serial log says so
//   expect   "<text>" <ms>              the same; the two differ in what a
//                                       failure is called
//   refuse   "<text>"                   the log so far must not say so
//   press    <button> [<times>]         MENU SELECT LEFT RIGHT UP DOWN; each
//                                       press waits until the screen is drawn
//   idle                                run until the screen is drawn
//   reset    <ms>                       the Model I's RESET, held that long
//   key      <legend> down | up         a key of the Model I's keyboard
//   run      <ms>
//   rules    clean [but <rule>...]      no binding rule broken (Monitors.h)
//   fights   none [but <line>...]       no line driven against the board
//   refresh  below <microseconds>       no DRAM row left longer than that
//   trace    start <name>               the strobes, MUX and TEST* from here
//                                       on to sim/build/traces/<name>.vcd,
//                                       for scripts/trace/compare.py
//   trace    stop                       ends it; fails when no line moved
//
// "wait" and "expect" look only at what was logged after the last match, so a
// line that comes twice can be waited for twice.
//
// Exit status: the number of scenarios that failed.
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#include "Monitors.h"

namespace {

using SimBench::Button;
using SimBench::MonitoredBench;
using SimBench::Rule;
using SimBench::Target;

enum class Verdict { PASS, FAIL, SKIPPED };

struct Scenario {
  std::string path;
  std::string name;
  std::vector<std::string> steps;
};

std::vector<std::string> words(const std::string& line) {
  // Splits at blanks; a part in double quotes is one word.
  std::vector<std::string> out;
  std::string word;
  bool quoted = false;
  bool any = false;
  for (size_t i = 0; i < line.size(); i++) {
    const char c = line[i];
    if (c == '"') {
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
  while (std::getline(file, line)) {
    const std::vector<std::string> parts = words(line);
    if (parts.empty()) {
      continue;
    }
    if (parts[0] == "name") {
      scenario.name = line.substr(line.find("name") + 4);
      scenario.name.erase(0, scenario.name.find_first_not_of(" \t"));
    } else {
      scenario.steps.push_back(line);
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

// One scenario from its first step to its verdict.
class Run {
 public:
  Run(const char* hexPath, const Scenario& scenario, bool verbose)
      : hexPath_(hexPath), scenario_(scenario), verbose_(verbose), bench_(nullptr), mark_(0) {}

  ~Run() {
    delete bench_;
  }

  Verdict go() {
    for (size_t i = 0; i < scenario_.steps.size(); i++) {
      const std::vector<std::string> parts = words(scenario_.steps[i]);
      const Verdict verdict = step_(parts);
      if (verdict != Verdict::PASS) {
        if (verdict == Verdict::FAIL) {
          printf("    at: %s\n    %s\n", scenario_.steps[i].c_str(), why_.c_str());
          tail_();
        } else {
          printf("    %s\n", why_.c_str());
        }
        return verdict;
      }
    }
    if (bench_ != nullptr && !bench_->running()) {
      why_ = "the simulated Mega stopped";
      printf("    %s\n", why_.c_str());
      tail_();
      return Verdict::FAIL;
    }
    return Verdict::PASS;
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

 private:
  Verdict fail_(const std::string& why) {
    why_ = why;
    return Verdict::FAIL;
  }

  bool need_() {
    if (bench_ == nullptr) {
      why_ = "no target yet: the first step has to be \"target\"";
      return false;
    }
    return true;
  }

  // A part or a net, on the board the cable is on unless it says "ei:".
  uint8_t boardOf_(std::string& name) const {
    if (name.compare(0, 3, "ei:") == 0) {
      name.erase(0, 3);
      return bench_->rig.ei;
    }
    return bench_->rig.cable;
  }

  Verdict step_(const std::vector<std::string>& parts) {
    const std::string& verb = parts[0];
    if (verb == "target") {
      return target_(parts);
    }
    if (!need_()) {
      return Verdict::FAIL;
    }
    SimBench::Rig& rig = bench_->rig;
    if (verb == "rom" && parts.size() == 2 && parts[1] == "level2") {
      const char* path = getenv("TRS80_M1_ROM");
      if (path == nullptr || path[0] == '\0') {
        why_ = "skipped: TRS80_M1_ROM does not name a Level II ROM image";
        return Verdict::SKIPPED;
      }
      return rig.loadRom(path) ? Verdict::PASS : fail_("cannot load the ROM image (12K, Rev G)");
    }
    if (verb == "z80" && parts.size() == 2 && parts[1] == "running") {
      return rig.startZ80Behind() ? Verdict::PASS
                                  : fail_("a Z80 can run only behind an interface: ei, ei-outward");
    }
    if (verb == "crystal" && parts.size() == 2) {
      const long hz = atol(parts[1].c_str());
      if (rig.eiClock < 0 || hz < 100000 || hz > 8000000) {
        return fail_("crystal: 100000 to 8000000 Hz, on a target with an interface");
      }
      rig.eiCrystalHz = (uint32_t)hz;
      return Verdict::PASS;
    }
    if (verb == "screen" && parts.size() == 3) {
      if (bench_->cycles() != 0) {
        return fail_("the screen is written before the firmware runs");
      }
      return rig.printOnScreen((uint8_t)atoi(parts[1].c_str()), parts[2])
                 ? Verdict::PASS
                 : fail_("cannot write that line to a Model I's screen");
    }
    if (verb == "float" && parts.size() == 2) {
      bench_->setFloatingReadsHigh(parts[1] == "high");
      return Verdict::PASS;
    }
    if (verb == "fault") {
      return fault_(parts);
    }
    if ((verb == "wait" || verb == "expect") && parts.size() == 3) {
      const size_t at =
          bench_->runUntilLog(parts[1].c_str(), (uint32_t)atol(parts[2].c_str()), mark_);
      if (at == std::string::npos) {
        return fail_(verb == "wait" ? "never got there: the log did not say \"" + parts[1] + "\""
                                    : "expected \"" + parts[1] + "\" in the log");
      }
      mark_ = at + parts[1].size();
      return Verdict::PASS;
    }
    if (verb == "refuse" && parts.size() == 2) {
      return bench_->log().find(parts[1]) == std::string::npos
                 ? Verdict::PASS
                 : fail_("the log says \"" + parts[1] + "\"");
    }
    if (verb == "press" && parts.size() >= 2) {
      Button button;
      if (!buttonOf(parts[1], button)) {
        return fail_("no such button");
      }
      const int times = parts.size() > 2 ? atoi(parts[2].c_str()) : 1;
      for (int i = 0; i < times; i++) {
        bench_->press(button);
      }
      return Verdict::PASS;
    }
    if (verb == "reset" && parts.size() == 2) {
      const uint16_t net = rig.board.net("~{SYSRES}", rig.cable);
      if (net == 0) {
        return fail_("nothing on the cable has a RESET");
      }
      rig.board.stickNet(net, BoardSim::L0);
      bench_->runFor((uint32_t)atol(parts[1].c_str()));
      rig.board.stickNet(net, BoardSim::LZ);
      bench_->runFor(1);
      return Verdict::PASS;
    }
    if (verb == "key" && parts.size() == 3) {
      bool found = false;
      for (uint8_t board = 0; board < 4 && !found; board++) {
        for (uint8_t nth = 0; nth < 4; nth++) {
          const int key = board == rig.cable || board == rig.ei
                              ? -1
                              : rig.board.partByValue(parts[1].c_str(), board, nth);
          if (key >= 0) {
            rig.board.setLink(key, 0, parts[2] == "down");
            found = true;
          }
        }
        if (rig.target != Target::MODEL_I && rig.target != Target::MODEL_I_WITH_EI) {
          break;
        }
      }
      bench_->runFor(1);
      return found ? Verdict::PASS : fail_("no such key");
    }
    if (verb == "idle" && parts.size() == 1) {
      bench_->waitForDisplay();
      return Verdict::PASS;
    }
    if (verb == "run" && parts.size() == 2) {
      bench_->runFor((uint32_t)atol(parts[1].c_str()));
      return Verdict::PASS;
    }
    if (verb == "rules" && parts.size() >= 2 && parts[1] == "clean") {
      for (uint8_t i = 0; i < (uint8_t)Rule::COUNT; i++) {
        if (bench_->rule((Rule)i).count != 0 && !allowed_(parts, SimBench::ruleName((Rule)i))) {
          return fail_(std::string("rule broken: ") + SimBench::ruleName((Rule)i));
        }
      }
      return Verdict::PASS;
    }
    if (verb == "fights" && parts.size() >= 2 && parts[1] == "none") {
      static const char* const lines[] = {
          "RAS*",  "CAS*",     "MUX",      "RD*", "WR*", "IN*", "OUT*", "INT*", "TEST*",
          "WAIT*", "SYS_RES*", "INT_ACK*", "A0",  "A1",  "A2",  "A3",   "A4",   "A5",
          "A6",    "A7",       "A8",       "A9",  "A10", "A11", "A12",  "A13",  "A14",
          "A15",   "D0",       "D1",       "D2",  "D3",  "D4",  "D5",   "D6",   "D7"};
      for (size_t i = 0; i < sizeof(lines) / sizeof(lines[0]); i++) {
        const SimBench::LineRecord* line = bench_->line(lines[i]);
        if (line != nullptr && line->fights != 0 && !allowed_(parts, lines[i])) {
          return fail_(std::string("the Mega fought the board on ") + lines[i]);
        }
      }
      return Verdict::PASS;
    }
    if (verb == "refresh" && parts.size() == 3 && parts[1] == "below") {
      const uint32_t limit = (uint32_t)atol(parts[2].c_str());
      if (bench_->refreshCycles() == 0) {
        return fail_("no refresh cycle was seen");
      }
      if (bench_->longestRefreshGapUs() >= limit) {
        char text[96];
        snprintf(text, sizeof(text), "a DRAM row went %u us without a cycle",
                 (unsigned)bench_->longestRefreshGapUs());
        return fail_(text);
      }
      return Verdict::PASS;
    }
    if (verb == "trace" && parts.size() == 3 && parts[1] == "start") {
      return bench_->startTrace(parts[2])
                 ? Verdict::PASS
                 : fail_("cannot write sim/build/traces/" + parts[2] + ".vcd");
    }
    if (verb == "trace" && parts.size() == 2 && parts[1] == "stop") {
      return bench_->stopTrace() != 0 ? Verdict::PASS : fail_("no line moved while it was traced");
    }
    return fail_("not a step this bench knows");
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
      return fail_("target: nothing | model-i <rev> | model-i+ei <rev> | ei | ei-outward");
    }
    bench_ = new MonitoredBench(hexPath_, target, revision);
    if (!bench_->loaded()) {
      return fail_(std::string("cannot load the firmware image ") + hexPath_);
    }
    return Verdict::PASS;
  }

  Verdict fault_(const std::vector<std::string>& parts) {
    BoardSim::Board& board = bench_->rig.board;
    if (parts.size() == 3 && parts[1] == "remove") {
      std::string ref = parts[2];
      const int part = board.part(ref.c_str(), boardOf_(ref));
      if (part < 0) {
        return fail_("no such part");
      }
      board.removePart(part);
      return Verdict::PASS;
    }
    if (parts.size() == 5 && parts[1] == "pin") {
      std::string ref = parts[2];
      const int part = board.part(ref.c_str(), boardOf_(ref));
      if (part < 0) {
        return fail_("no such part");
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
        return fail_("fault pin: low | high | open | none");
      }
      board.faultPin(part, (uint8_t)atoi(parts[3].c_str()), fault);
      return Verdict::PASS;
    }
    if (parts.size() == 4 && parts[1] == "net") {
      std::string name = parts[2];
      const uint16_t net = board.net(name.c_str(), boardOf_(name));
      if (net == 0) {
        return fail_("no such net");
      }
      board.stickNet(net, parts[3] == "low" ? BoardSim::L0 : BoardSim::L1);
      return Verdict::PASS;
    }
    if (parts.size() == 4 && parts[1] == "bridge") {
      std::string a = parts[2];
      std::string b = parts[3];
      const uint16_t netA = board.net(a.c_str(), boardOf_(a));
      const uint16_t netB = board.net(b.c_str(), boardOf_(b));
      if (netA == 0 || netB == 0) {
        return fail_("no such net");
      }
      board.bridge(netA, netB);
      return Verdict::PASS;
    }
    return fail_("fault: remove | pin | net | bridge");
  }

  // The end of the serial log, for whoever reads a failure.
  void tail_() const {
    if (bench_ == nullptr) {
      return;
    }
    const std::string& log = bench_->log();
    size_t from = log.size();
    for (int lines = 0; lines < (verbose_ ? 400 : 12) && from > 0; lines++) {
      const size_t at = log.rfind('\n', from - 2);
      from = at == std::string::npos ? 0 : at + 1;
      if (at == std::string::npos) {
        break;
      }
    }
    printf("    the log ends:\n");
    printLines_(log.substr(from));
  }

  static void printLines_(const std::string& log) {
    std::istringstream text(log);
    std::string line;
    while (std::getline(text, line)) {
      if (!line.empty() && line[line.size() - 1] == '\r') {
        line.erase(line.size() - 1);
      }
      printf("      %s\n", line.c_str());
    }
  }

  const char* hexPath_;
  const Scenario& scenario_;
  bool verbose_;
  MonitoredBench* bench_;
  size_t mark_;
  std::string why_;
};

}  // namespace

int main(int argc, char** argv) {
  bool verbose = false;
  bool wholeLog = false;
  std::vector<const char*> paths;
  for (int i = 1; i < argc; i++) {
    if (strcmp(argv[i], "-v") == 0) {
      verbose = true;
    } else if (strcmp(argv[i], "-l") == 0) {
      wholeLog = true;
    } else {
      paths.push_back(argv[i]);
    }
  }
  if (paths.size() < 2) {
    fprintf(stderr, "usage: bench <firmware.hex> <scenario>... [-v] [-l]\n");
    return 2;
  }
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
    Run run(paths[0], scenario, verbose);
    const Verdict verdict = run.go();
    const double seconds =
        std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
    printf("%s  %s  (%.1f s)\n",
           verdict == Verdict::PASS   ? "PASS"
           : verdict == Verdict::FAIL ? "FAIL"
                                      : "SKIP",
           scenario.name.c_str(), seconds);
    if (wholeLog) {
      run.printLog();
    }
    if (verbose || verdict == Verdict::FAIL) {
      run.report();
    }
    failed += verdict == Verdict::FAIL ? 1 : 0;
    skipped += verdict == Verdict::SKIPPED ? 1 : 0;
  }
  const double total =
      std::chrono::duration<double>(std::chrono::steady_clock::now() - began).count();
  printf("%d scenario(s): %d failed, %d skipped, %.1f s\n", (int)paths.size() - 1, failed, skipped,
         total);
  return failed;
}
