// Computes the last parts ledger of a serial log again and prints it as the
// harness writes it, from the evidence lines the harness writes after
// "Ledger: BEGIN" (1.6.0 and later) and the tables and rules of this tree.
//
// For a report that the ledger blames the wrong chip: the same lines as in
// the log mean that the rules say so for that evidence, and the case is one
// for the fault model; other lines mean that the tables or the rules have
// changed since that firmware. The exit status is 0 for the same lines, 1
// for others, 2 when the log has no ledger with evidence lines or the last
// one's cannot be read, and then it says why: a log of 1.3.0 to 1.5.x, whose
// sets of probes are 32 digits and numbered otherwise (that version's tool
// replays it), or a line garbled in the capture.
//
// A ledger ends with a "Ledger: map" line for each board of its table
// (1.6.0); the system report's has them since 1.8.0. A ledger with a table
// and no map line - a report of 1.6.0 to 1.7.0 - is replayed without them,
// and the tool says so. The lines Bus Check found following each other
// (bridges=, "Ledger: bridged", 1.8.0) are not judged: the tool names them.
//
//   c++ -std=gnu++11 -I M1TestHarness -I test/support scripts/diagnosis/replay.cpp -o replay
//   ./replay serial.log          (or - for the standard input)

#include <fstream>
#include <iostream>

#include "LedgerReplay.h"
#include "PackedTexts.cpp"  // the ledger's formats, packed as the firmware has them

int main(int argc, char** argv) {
  if (argc != 2) {
    std::cerr << "usage: replay <serial log | ->\n";
    return 2;
  }
  std::ifstream file;
  if (std::string(argv[1]) != "-") {
    file.open(argv[1]);
    if (!file) {
      std::cerr << "replay: cannot read " << argv[1] << "\n";
      return 2;
    }
  }
  std::istream& in = std::string(argv[1]) == "-" ? std::cin : file;
  const LedgerReplay::Recorded recorded = LedgerReplay::readLog(in);
  if (!recorded.found) {
    std::cerr << "replay: "
              << (recorded.why.empty()
                      ? "no ledger with evidence lines (Ledger: evidence, 1.6.0 and later)"
                      : recorded.why)
              << "\n";
    return 2;
  }
  bool mapLeftOut = false;
  const std::vector<std::string> lines = LedgerReplay::replay(recorded, &mapLeftOut);
  for (const std::string& line : lines) {
    std::cout << line << "\n";
  }
  if (recorded.bridges != 0) {
    std::cerr << "replay: not judged, as logged: " << recorded.bridged << "\n";
  }
  if (mapLeftOut) {
    std::cerr << "replay: the log's ledger has no map lines, as a report of 1.6.0 to 1.7.0 has "
                 "none: they are left out\n";
  }
  if (lines == recorded.lines) {
    std::cerr << "replay: the same as the log\n";
    return 0;
  }
  std::cerr << "replay: differs from the log, which says:\n";
  for (const std::string& line : recorded.lines) {
    std::cerr << "  " << line << "\n";
  }
  return 1;
}
