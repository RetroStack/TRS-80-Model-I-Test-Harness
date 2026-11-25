#ifndef SIM_TRACE_H
#define SIM_TRACE_H

// The harness's bus cycles as a logic analyser would record them: a VCD
// file of the eight lines that make a cycle - the six strobes, MUX and
// TEST* - which is what an 8-channel analyser holds.
//
// It is written to be compared with a capture from the real harness
// (scripts/trace/compare.py, docs/simulated-bench.md): the bench runs the
// firmware in a simulator, and whether that simulator keeps the Mega's time
// is something only the Mega can say.
//
// A line is written as an analyser's probe sees it:
//
//   0 or 1   the Mega drives it, or the board does
//   1        nobody drives it and the Mega's pull-up is on
//   z        nobody drives it and nothing pulls it: on the real cable it
//            reads whatever it likes
//
// Time is in units of 100 ps: a cycle of the 16 MHz Mega is 62.5 ns, 625
// of them.

#include <stdint.h>
#include <stdio.h>
#include <string.h>

namespace SimBench {

const uint8_t TRACE_LINES = 8;
const uint32_t TRACE_UNITS_PER_CYCLE = 625;  // 62.5 ns in units of 100 ps

// By the names the bench's monitors know the lines by, and as the file
// names them: an asterisk is no character for a VCD identifier.
static const char* const TRACE_LINE_NAMES[TRACE_LINES] = {"RAS*", "CAS*", "MUX",  "RD*",
                                                          "WR*",  "IN*",  "OUT*", "TEST*"};
static const char* const TRACE_FILE_NAMES[TRACE_LINES] = {"RAS_N", "CAS_N", "MUX",   "RD_N",
                                                          "WR_N",  "IN_N",  "OUT_N", "TEST_N"};

class Trace {
 public:
  Trace() : file_(nullptr), changes_(0) {}
  ~Trace() {
    stop();
  }

  // Begins a file with the lines as they are now. `levels`: one of '0',
  // '1', 'z' for each line.
  bool start(const char* path, uint64_t time, const char* levels) {
    stop();
    file_ = fopen(path, "w");
    if (file_ == nullptr) {
      return false;
    }
    changes_ = 0;
    fprintf(file_, "$comment TRS-80 Model I Test Harness, simulated bench $end\n");
    fprintf(file_, "$timescale 100 ps $end\n$scope module harness $end\n");
    for (uint8_t i = 0; i < TRACE_LINES; i++) {
      fprintf(file_, "$var wire 1 %c %s $end\n", idOf_(i), TRACE_FILE_NAMES[i]);
    }
    fprintf(file_, "$upscope $end\n$enddefinitions $end\n#%llu\n$dumpvars\n",
            (unsigned long long)time);
    for (uint8_t i = 0; i < TRACE_LINES; i++) {
      fprintf(file_, "%c%c\n", levels[i], idOf_(i));
    }
    fprintf(file_, "$end\n");
    memcpy(last_, levels, TRACE_LINES);
    return true;
  }

  // The lines at a later time: what has changed is written.
  void note(uint64_t time, const char* levels) {
    if (file_ == nullptr || memcmp(last_, levels, TRACE_LINES) == 0) {
      return;
    }
    fprintf(file_, "#%llu\n", (unsigned long long)time);
    for (uint8_t i = 0; i < TRACE_LINES; i++) {
      if (levels[i] != last_[i]) {
        fprintf(file_, "%c%c\n", levels[i], idOf_(i));
        changes_++;
      }
    }
    memcpy(last_, levels, TRACE_LINES);
  }

  // Ends the file, with the time it ends at.
  void stop(uint64_t time = 0) {
    if (file_ != nullptr) {
      if (time != 0) {
        fprintf(file_, "#%llu\n", (unsigned long long)time);
      }
      fclose(file_);
      file_ = nullptr;
    }
  }

  bool running() const {
    return file_ != nullptr;
  }

  // Changes of a line written since start().
  uint32_t changes() const {
    return changes_;
  }

 private:
  static char idOf_(uint8_t line) {
    return (char)('!' + line);
  }

  FILE* file_;
  char last_[TRACE_LINES];
  uint32_t changes_;
};

}  // namespace SimBench

#endif  // SIM_TRACE_H
