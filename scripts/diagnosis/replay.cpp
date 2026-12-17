// Computes the last parts ledger of a serial log again and prints it as the
// harness writes it, from the evidence lines the harness writes after
// "Ledger: BEGIN" (1.6.0 and later) and the tables and rules of this tree.
//
// For a report that the ledger blames the wrong chip: the same lines as in
// the log mean that the rules say so for that evidence, and the case is one
// for the fault model; other lines mean that the tables or the rules have
// changed since that firmware - the first line that differs comes first,
// with its line in the log. It names the firmware and build the log has
// before the ledger, beside this tree's version (M1TestHarness/globals.cpp,
// read as it runs: build the tool again after a checkout), the ledger's BEGIN
// line, and what follows it in the log that it does not answer for: a later
// ledger cut off before its END, or the evidence cleared.
//
// The exit status is 0 for the same lines, 1 for others, 2 when the log has
// no ledger with evidence lines or the last one's cannot be read - a line
// garbled in the capture - and 3 when they are another firmware's: sets of
// another width (32 digits up to 1.5.x), which no table of this tree reads.
// It then says which tag or commit to build the tool from: the build the log
// names, which for a release is its tag.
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

namespace {

// This tree's version: globals.cpp two folders above this source, as the
// build line names it (from the repository's root, or a whole path), or
// beside the tool where it was built into the root.
std::string thisTreeVersion(const char* tool) {
  const std::string source = __FILE__;
  const size_t at = source.rfind("scripts/diagnosis/replay.cpp");
  std::string folder = tool;
  folder = folder.find('/') == std::string::npos ? "" : folder.substr(0, folder.rfind('/') + 1);
  const std::string roots[] = {at == std::string::npos ? "" : source.substr(0, at), folder};
  for (const std::string& root : roots) {
    std::ifstream globals(root + "M1TestHarness/globals.cpp");
    if (globals) {
      return LedgerReplay::treeVersion(globals);
    }
  }
  return std::string();
}

}  // namespace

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
  if (recorded.beginLine != 0) {
    std::cerr << "replay: " << LedgerReplay::firmwareLine(recorded, thisTreeVersion(argv[0]))
              << "\n";
    std::cerr << "replay: the last ledger with evidence lines, Ledger: BEGIN at line "
              << recorded.beginLine << "\n";
  }
  for (const std::string& warning : recorded.later) {
    std::cerr << "replay: warning: " << warning << "\n";
  }
  if (!recorded.found) {
    std::cerr << "replay: "
              << (recorded.why.empty()
                      ? "no ledger with evidence lines (Ledger: evidence, 1.6.0 and later)"
                      : recorded.why)
              << "\n";
    return recorded.otherFirmware ? 3 : 2;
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
  const std::vector<std::string> differences = LedgerReplay::differences(recorded, lines);
  if (differences.empty()) {
    std::cerr << "replay: the same as the log\n";
    return 0;
  }
  for (const std::string& line : differences) {
    std::cerr << (line[0] == ' ' ? "" : "replay: ") << line << "\n";
  }
  return 1;
}
