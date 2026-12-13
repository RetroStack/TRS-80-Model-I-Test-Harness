#ifndef SIM_LINE_TRACE_H
#define SIM_LINE_TRACE_H

// Every line of the harness's cable, as the bench sees it, for comparing one
// run of the bench with another: an image against the one before a change
// (scripts/trace/compare.py --lines, docs/simulated-bench.md). Trace.h keeps
// eight lines as a logic analyser would; this keeps all 36 - the address, the
// data and the control lines - with what the Mega does on each, the level
// it is at, and who changed it.
//
// A text file, one record a line:
//
//   <cycles> <who> <line>=<state> ...
//
//   cycles  Mega cycles since the record before: 16 a microsecond
//   who     PORTA, DDRA, ...  the firmware wrote that register of the Mega
//           porta, ddra, ...  an interrupt handler did: the DRAM refresh
//           board             the board moved a line by itself: the
//                             interface's clock, its time, a Z80
//           step              a step of the scenario: a fault, a key, RESET
//           start             every line, as the trace begins
//   state   H L   the Mega drives the line high, low
//           h l   the Mega drives it high, low, and the line is at the other
//                 level: a short, or the board winning a fight
//           u d   the Mega's pin is an input with its pull-up on, the line
//                 high, or held low by the board
//           1 0   an input without the pull-up: the board drives or pulls the
//                 line high, low
//           z     an input without the pull-up, and nothing drives or pulls it
//
// A record names the lines that changed. A write of the firmware to a
// register an interrupt handler has written since is a record even when
// nothing changed: what the firmware does can then be told from what the
// refresh left on the lines (compare.py --lines --untimed). The header names
// the lines and the Mega's port of each; a line "> <text>" is a line of the
// serial log, where it ended; the last line is "<cycles> end".

#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include <string>

#include "PinMap.h"

namespace SimBench {

class LineTrace {
 public:
  LineTrace() : file_(nullptr), last_(0) {}
  ~LineTrace() {
    stop(last_);
  }

  // Begins the file with every line as it is now: `states`, a character of
  // the table above for each line of BUS_LINES, in its order.
  bool start(const char* path, uint64_t cycle, const char* states) {
    file_ = fopen(path, "w");
    if (file_ == nullptr) {
      return false;
    }
    fprintf(file_, "# Every line of the cable, simulated bench (sim/LineTrace.h)\n# lines");
    for (uint8_t i = 0; i < BUS_LINE_COUNT; i++) {
      fprintf(file_, " %s", BUS_LINES[i].name);
    }
    fprintf(file_, "\n# ports");
    for (uint8_t i = 0; i < BUS_LINE_COUNT; i++) {
      fprintf(file_, " %c", BUS_LINES[i].port);
    }
    fprintf(file_, "\n0 start");
    for (uint8_t i = 0; i < BUS_LINE_COUNT; i++) {
      fprintf(file_, " %s=%c", BUS_LINES[i].name, states[i]);
    }
    memcpy(states_, states, BUS_LINE_COUNT);
    last_ = cycle;
    return true;
  }

  // The lines at `cycle`, after `who` (above) changed them: a record when one
  // of them changed, or when `always`.
  void note(uint64_t cycle, const char* who, const char* states, bool always) {
    if (file_ == nullptr || (!always && memcmp(states_, states, BUS_LINE_COUNT) == 0)) {
      return;
    }
    fprintf(file_, "\n%llu %s", (unsigned long long)since_(cycle), who);
    for (uint8_t i = 0; i < BUS_LINE_COUNT; i++) {
      if (states[i] != states_[i]) {
        fprintf(file_, " %s=%c", BUS_LINES[i].name, states[i]);
      }
    }
    memcpy(states_, states, BUS_LINE_COUNT);
  }

  // A line of the serial log, without its line end.
  void logLine(const std::string& line) {
    if (file_ != nullptr) {
      fprintf(file_, "\n> %s", line.c_str());
    }
  }

  void stop(uint64_t cycle) {
    if (file_ != nullptr) {
      fprintf(file_, "\n%llu end\n", (unsigned long long)since_(cycle));
      fclose(file_);
      file_ = nullptr;
    }
  }

  bool running() const {
    return file_ != nullptr;
  }

 private:
  // The cycles since the last record. A reset of the Mega starts its count
  // again from 0: the time goes on from there.
  uint64_t since_(uint64_t cycle) {
    const uint64_t cycles = cycle >= last_ ? cycle - last_ : 0;
    last_ = cycle;
    return cycles;
  }

  FILE* file_;
  char states_[BUS_LINE_COUNT];
  uint64_t last_;
};

}  // namespace SimBench

#endif  // SIM_LINE_TRACE_H
