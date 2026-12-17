// The replay of a ledger from a serial log (test/support/LedgerReplay.h):
// the evidence lines read back as the firmware writes them (LedgerLog.h),
// and ledgers the simulated bench logged computed again, line for line.
#include <stdint.h>
#include <string.h>
#include <unity.h>

#include <sstream>
#include <string>
#include <vector>

#include "LedgerReplay.h"
#include "PackedTexts.cpp"  // the packed texts, as the firmware has them

void setUp() {}
void tearDown() {}

namespace {

// As the bench logged them with 1.6.0's tables (156 probes, the keyboard's
// lines and EI Writes among them) and each board's map link at the end: a
// board without a table, a swap offered (sim/scenarios/short/about-report
// and swap-follows-the-chip), and the swap judged, after an earlier ledger
// and lines that are none - its suspects that did not move cleared by it, as
// 1.8.0 writes them.
const char* const NO_TABLE =
    R"([WARN] Ledger: hardware detection, 28 probes, 1 failed: DRAM 4000 bit 3
[INFO] Ledger: BEGIN board=Unknown passed=95 failed=1 ran=no target=Model I
[INFO] Ledger: evidence target=2 board=0 ran=0 picture=0 results=03 areas=03 passed=FFFFFFFFFFFFFFFF8FFFF70000FF070000000000 failed=0000000000000000000008000000000000000000
[WARN] Ledger: no table of parts for target Model I, board Unknown
[WARN] Ledger: failed "DRAM 4000 bit 3"
[INFO] Ledger: END
)";

const char* const OFFERED =
    R"([INFO] Ledger: BEGIN board=Rev G passed=95 failed=1 ran=no target=Model I
[INFO] Ledger: evidence target=2 board=4 ran=0 picture=0 results=13 areas=13 passed=FFFFFFFFFFFFFFFF8FFFF70000FF070000000000 failed=0000000000000000000008000000000000000000
[INFO] Ledger: suspect=4 undecided=0 untested=0 partly=11 good=110 seen=0 eye=0 unreached=31
[INFO] Ledger: swap Z19 with Z18 (4116)
[ERR ] Ledger: suspect Z19 4116 explains "DRAM 4000 bit 3" alone=1
[ERR ] Ledger: suspect Z33 2364_20L explains "DRAM 4000 bit 3" alone=1
[ERR ] Ledger: suspect Z34 2332_20L_21L explains "DRAM 4000 bit 3" alone=1
[ERR ] Ledger: suspect Z68 74LS367 explains "DRAM 4000 bit 3" alone=1
[INFO] Ledger: next ROM Detection decides=7
[INFO] Ledger: then DRAM Tests
[INFO] Ledger: PARTLY TESTED: Z3 Z21 Z36 Z52 Z67 Z73-74 kb.Z1-4
[INFO] Ledger: TESTED GOOD: J4 R50-51 R58 Z7 Z13-18 Z20 Z22 Z24-25 Z27-28 Z30-31 Z35 Z37-39
[INFO] Ledger: TESTED GOOD: Z42-49 Z51 Z53-55 Z59-64 Z71-72 Z75-76 kb.SW1-65
[INFO] Ledger: OUT OF REACH: Q1-6 Y1 Z1-2 Z4-6 Z8-12 Z23 Z26 Z29 Z32 Z40-41 Z50 Z56-58
[INFO] Ledger: OUT OF REACH: Z65-66 Z69-70
[INFO] Ledger: map https://retrostack.github.io/h/?v=1&b=g&p=J4.Q1-6.R50-51.R58.Y1.Z1-76&s=n__8k_7_8__8kkgjnk8nk4Eck_kkkk8ck_8kkn7H8jcn
[INFO] Ledger: map https://retrostack.github.io/h/?v=1&b=k&p=SW1-65.Z1-4&s=kkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkjbf
[INFO] Ledger: END
)";

const char* const JUDGED =
    R"([INFO] Ledger: BEGIN board=Rev G passed=95 failed=1 ran=no target=Model I
[INFO] Ledger: evidence target=2 board=4 ran=0 picture=0 results=13 areas=13 passed=FFFFFFFFFFFFFFFF8FFFF70000FF070000000000 failed=0000000000000000000008000000000000000000
[INFO] Ledger: suspect=4 undecided=0 untested=0 partly=11 good=110 seen=0 eye=0 unreached=31
[INFO] Ledger: swap Z19 with Z18 (4116)
[ERR ] Ledger: suspect Z19 4116 explains "DRAM 4000 bit 3" alone=1
[ERR ] Ledger: suspect Z33 2364_20L explains "DRAM 4000 bit 3" alone=1
[ERR ] Ledger: suspect Z34 2332_20L_21L explains "DRAM 4000 bit 3" alone=1
[ERR ] Ledger: suspect Z68 74LS367 explains "DRAM 4000 bit 3" alone=1
[INFO] Ledger: next ROM Detection decides=7
[INFO] Ledger: then DRAM Tests
[INFO] Ledger: PARTLY TESTED: Z3 Z21 Z36 Z52 Z67 Z73-74 kb.Z1-4
[INFO] Ledger: TESTED GOOD: J4 R50-51 R58 Z7 Z13-18 Z20 Z22 Z24-25 Z27-28 Z30-31 Z35 Z37-39
[INFO] Ledger: TESTED GOOD: Z42-49 Z51 Z53-55 Z59-64 Z71-72 Z75-76 kb.SW1-65
[INFO] Ledger: OUT OF REACH: Q1-6 Y1 Z1-2 Z4-6 Z8-12 Z23 Z26 Z29 Z32 Z40-41 Z50 Z56-58
[INFO] Ledger: OUT OF REACH: Z65-66 Z69-70
[INFO] Ledger: map https://retrostack.github.io/h/?v=1&b=g&p=J4.Q1-6.R50-51.R58.Y1.Z1-76&s=n__8k_7_8__8kkgjnk8nk4Eck_kkkk8ck_8kkn7H8jcn
[INFO] Ledger: map https://retrostack.github.io/h/?v=1&b=k&p=SW1-65.Z1-4&s=kkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkjbf
[INFO] Ledger: END
[INFO] Ledger: cleared
[INFO] M1Shield: loop(): opening screen 'Diagnosis'
[INFO] Ledger: bus check, 68 probes, 0 failed
[INFO] Ledger: BEGIN board=Rev G passed=95 failed=1 ran=no target=Model I
[INFO] Ledger: evidence target=2 board=4 ran=0 picture=0 results=13 areas=03 passed=FFFFFFFFFFFFFFFF8FFFFB0000FF070000000000 failed=0000000000000000000004000000000000000000
[INFO] Ledger: evidence swap pending=1 from=29 with=28 areas=02 ran=FFFFFFFFFFFFFFFF8FFFFF0000FF070000000000 failed=0000000000000000000008000000000000000000 cleared=-
[INFO] Ledger: suspect=4 undecided=0 untested=0 partly=11 good=110 seen=0 eye=0 unreached=31
[ERR ] Ledger: swapped Z19 and Z18: went with the chip
[INFO] Ledger: cleared by swap Z33 Z34 Z68
[ERR ] Ledger: suspect Z18 4116 explains "DRAM 4000 bit 2" alone=1
[INFO] Ledger: next ROM Detection decides=7
[INFO] Ledger: then DRAM Tests
[INFO] Ledger: PARTLY TESTED: Z3 Z21 Z36 Z52 Z67 Z73-74 kb.Z1-4
[INFO] Ledger: TESTED GOOD: J4 R50-51 R58 Z7 Z13-17 Z19-20 Z22 Z24-25 Z27-28 Z30-31 Z35
[INFO] Ledger: TESTED GOOD: Z37-39 Z42-49 Z51 Z53-55 Z59-64 Z71-72 Z75-76 kb.SW1-65
[INFO] Ledger: OUT OF REACH: Q1-6 Y1 Z1-2 Z4-6 Z8-12 Z23 Z26 Z29 Z32 Z40-41 Z50 Z56-58
[INFO] Ledger: OUT OF REACH: Z65-66 Z69-70
[INFO] Ledger: map https://retrostack.github.io/h/?v=1&b=g&p=J4.Q1-6.R50-51.R58.Y1.Z1-76&s=n__8k_7_8__8kkEjnk8nk4Eck_kkkk8ck_8kkn7H8jcn
[INFO] Ledger: map https://retrostack.github.io/h/?v=1&b=k&p=SW1-65.Z1-4&s=kkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkjbf
[INFO] Ledger: END
)";

// The system report (About) with the ledger of OFFERED, as the bench logged it
// before 1.8.0 wrote the report's map lines (sim/scenarios/short/ram-ledger-
// report): a report of 1.6.0 to 1.7.0 in the field ends its ledger the same
// way, with no map line.
const char* const REPORT_WITHOUT_MAP =
    R"([INFO] Report: BEGIN
[INFO] Report: target=Model I board=Rev G lowerCase=No dramSize=16KB assumed dramDetected=0KB
[INFO] Report: busCheck=INCONCLUSIVE detection=INCONCLUSIVE dram=none vram=none rom=INCONCLUSIVE eiCheck=none eiRam=none
[INFO] Ledger: BEGIN board=Rev G passed=95 failed=1 ran=no target=Model I
[INFO] Ledger: evidence target=2 board=4 ran=0 picture=0 results=13 areas=13 passed=FFFFFFFFFFFFFFFF8FFFF70000FF070000000000 failed=0000000000000000000008000000000000000000
[INFO] Ledger: suspect=4 undecided=0 untested=0 partly=11 good=110 seen=0 eye=0 unreached=31
[INFO] Ledger: swap Z19 with Z18 (4116)
[ERR ] Ledger: suspect Z19 4116 explains "DRAM 4000 bit 3" alone=1
[ERR ] Ledger: suspect Z33 2364_20L explains "DRAM 4000 bit 3" alone=1
[ERR ] Ledger: suspect Z34 2332_20L_21L explains "DRAM 4000 bit 3" alone=1
[ERR ] Ledger: suspect Z68 74LS367 explains "DRAM 4000 bit 3" alone=1
[INFO] Ledger: next ROM Detection decides=7
[INFO] Ledger: then DRAM Tests
[INFO] Ledger: PARTLY TESTED: Z3 Z21 Z36 Z52 Z67 Z73-74 kb.Z1-4
[INFO] Ledger: TESTED GOOD: J4 R50-51 R58 Z7 Z13-18 Z20 Z22 Z24-25 Z27-28 Z30-31 Z35 Z37-39
[INFO] Ledger: TESTED GOOD: Z42-49 Z51 Z53-55 Z59-64 Z71-72 Z75-76 kb.SW1-65
[INFO] Ledger: OUT OF REACH: Q1-6 Y1 Z1-2 Z4-6 Z8-12 Z23 Z26 Z29 Z32 Z40-41 Z50 Z56-58
[INFO] Ledger: OUT OF REACH: Z65-66 Z69-70
[INFO] Ledger: END
[INFO] Report: END
)";

// The report as 1.8.0 writes it, its ledger ended by the map lines as the
// screen's is: a swap being judged, nothing recorded since
// (sim/scenarios/short/about-report, its second report). Its results are two
// lines, where a report of 1.6.0 to 1.7.0 has one (REPORT_WITHOUT_MAP).
const char* const REPORT =
    R"([INFO] Report: BEGIN
[INFO] Report: target=Model I board=Rev G lowerCase=No dramSize=16KB assumed dramDetected=0KB
[INFO] Report: busCheck=INCONCLUSIVE detection=INCONCLUSIVE dram=none vram=none
[INFO] Report: rom=INCONCLUSIVE eiCheck=none eiRam=none
[INFO] Ledger: BEGIN board=Rev G passed=0 failed=0 ran=no target=Model I
[INFO] Ledger: evidence target=2 board=4 ran=0 picture=0 results=13 areas=00 passed=0000000000000000000000000000000000000000 failed=0000000000000000000000000000000000000000
[INFO] Ledger: evidence swap pending=1 from=29 with=28 areas=02 ran=FFFFFFFFFFFFFFFF8FFFFF0000FF070000000000 failed=0000000000000000000008000000000000000000 cleared=-
[INFO] Ledger: suspect=0 undecided=0 untested=125 partly=0 good=0 seen=0 eye=0 unreached=31
[INFO] Ledger: swapped Z19 and Z18: waiting, run again Bus Check
[INFO] Ledger: next HW Detection decides=1714
[INFO] Ledger: NOT TESTED: J4 R50-51 R58 Z3 Z7 Z13-22 Z24-25 Z27-28 Z30-31 Z33-39 Z42-49
[INFO] Ledger: NOT TESTED: Z51-55 Z59-64 Z67-68 Z71-76 kb.SW1-65 kb.Z1-4
[INFO] Ledger: OUT OF REACH: Q1-6 Y1 Z1-2 Z4-6 Z8-12 Z23 Z26 Z29 Z32 Z40-41 Z50 Z56-58
[INFO] Ledger: OUT OF REACH: Z65-66 Z69-70
[INFO] Ledger: map https://retrostack.github.io/h/?v=1&b=g&p=J4.Q1-6.R50-51.R58.Y1.Z1-76&s=X__6S_6_6__6SSSSXS6XS6SSS_SSSS6SS_6SSX6X6SSX
[INFO] Ledger: map https://retrostack.github.io/h/?v=1&b=k&p=SW1-65.Z1-4&s=SSSSSSSSSSSSSSSSSSSSSSSSSSSSSSSSSSX
[INFO] Ledger: END
[INFO] Report: END
)";

LedgerReplay::Recorded readOf(const char* log) {
  std::istringstream in(log);
  return LedgerReplay::readLog(in);
}

// Computed again from its evidence, the ledger is the one the log has - with
// its map lines left out where `mapLeftOut`: a table and no map line logged.
void replaysAsLogged(const char* log, bool mapLeftOut = false) {
  const LedgerReplay::Recorded recorded = readOf(log);
  TEST_ASSERT_TRUE_MESSAGE(recorded.found, "the log has a ledger with its evidence");
  TEST_ASSERT_TRUE(recorded.lines.size() > 1);
  bool leftOut = !mapLeftOut;
  const std::vector<std::string> lines = LedgerReplay::replay(recorded, &leftOut);
  TEST_ASSERT_EQUAL_MESSAGE(mapLeftOut, leftOut, "whether the map lines are left out");
  TEST_ASSERT_EQUAL_UINT32(recorded.lines.size(), lines.size());
  for (size_t i = 0; i < lines.size(); i++) {
    TEST_ASSERT_EQUAL_STRING(recorded.lines[i].c_str(), lines[i].c_str());
  }
}

// `log` with the first `from` written as `to`: a line garbled as a capture
// garbles it.
std::string garbled(const char* log, const char* from, const char* to) {
  std::string text(log);
  const size_t at = text.find(from);
  TEST_ASSERT_TRUE_MESSAGE(at != std::string::npos, from);
  text.replace(at, strlen(from), to);
  return text;
}

const char* const MALFORMED =
    "the ledger's evidence line is malformed (passed= has 39 digits, not 40; a character lost in "
    "the capture?)";

// The last ledger of `log` is not replayed, and the reason says `why`.
void refusedFor(const std::string& log, const char* why) {
  const LedgerReplay::Recorded recorded = readOf(log.c_str());
  TEST_ASSERT_FALSE_MESSAGE(recorded.found, why);
  TEST_ASSERT_TRUE_MESSAGE(recorded.why.find(why) != std::string::npos, recorded.why.c_str());
}

bool anyHas(const std::vector<std::string>& lines, const char* text) {
  for (const std::string& line : lines) {
    if (line.find(text) != std::string::npos) {
      return true;
    }
  }
  return false;
}

}  // namespace

// Probe n is bit (n % 8) of byte n / 8, and the first byte comes first.
void test_a_set_is_written_byte_by_byte_the_first_first() {
  Probes::Set set;
  set.clear();
  set.add(7);
  set.add(8);
  set.add(Probes::COUNT - 1);
  char text[Ledger::SET_TEXT_SIZE];
  Ledger::setText(set, text);
  TEST_ASSERT_EQUAL_STRING("8001000000000000000000000000000000000008", text);  // probe 155
}

// What a ledger is computed from comes back from the lines as it went in:
// the target and board, both sets, whether the machine ran and the picture
// was found right, the results and the areas, and a swap with the sockets
// earlier swaps have cleared.
void test_the_evidence_lines_read_back_as_they_are_written() {
  Diagnosis::Evidence evidence;
  evidence.clear();
  evidence.note(0, true);
  evidence.note(64, true);
  evidence.note(64, false);
  evidence.note(Probes::COUNT - 1, false);
  evidence.machineRan = true;
  SwapCheck::Swap swap;
  swap.clear();
  swap.pending = true;
  swap.from = 26;
  swap.with = 25;
  swap.ranBefore = evidence.passed;
  swap.failedBefore = evidence.failed;
  swap.areasFailedBefore = 0x06;
  swap.cleared[0] = 12;
  swap.cleared[1] = 200;
  swap.clearedCount = 2;

  char line[Ledger::LINE_SIZE];
  Ledger::evidenceLine(line, sizeof(line), (uint8_t)Target::Kind::MODEL_I_WITH_EI,
                       (uint8_t)BoardRevision::REV_G, evidence, 0x15, 0x05, 3, false);
  LedgerReplay::Recorded read;
  TEST_ASSERT_TRUE(LedgerReplay::parseEvidence(std::string("[INFO] ") + line, read));
  TEST_ASSERT_EQUAL_UINT8((uint8_t)Target::Kind::MODEL_I_WITH_EI, read.target);
  TEST_ASSERT_EQUAL_UINT8((uint8_t)BoardRevision::REV_G, read.board);
  TEST_ASSERT_TRUE(read.evidence.machineRan);
  TEST_ASSERT_FALSE(read.evidence.pictureGood);
  TEST_ASSERT_EQUAL_HEX8(0x15, read.results);
  TEST_ASSERT_EQUAL_HEX8(0x05, read.areas);
  TEST_ASSERT_EQUAL_UINT8(3, read.bridges);
  TEST_ASSERT_FALSE(read.pictureWrong);
  TEST_ASSERT_EQUAL_HEX8_ARRAY(evidence.passed.bits, read.evidence.passed.bits, Probes::Set::BYTES);
  TEST_ASSERT_EQUAL_HEX8_ARRAY(evidence.failed.bits, read.evidence.failed.bits, Probes::Set::BYTES);

  TEST_ASSERT_TRUE(Ledger::swapLine(line, sizeof(line), swap));
  TEST_ASSERT_TRUE(LedgerReplay::parseSwap(line, read));
  TEST_ASSERT_TRUE(read.swap.pending);
  TEST_ASSERT_EQUAL_UINT8(26, read.swap.from);
  TEST_ASSERT_EQUAL_UINT8(25, read.swap.with);
  TEST_ASSERT_EQUAL_HEX8(0x06, read.swap.areasFailedBefore);
  TEST_ASSERT_EQUAL_HEX8_ARRAY(swap.ranBefore.bits, read.swap.ranBefore.bits, Probes::Set::BYTES);
  TEST_ASSERT_EQUAL_HEX8_ARRAY(swap.failedBefore.bits, read.swap.failedBefore.bits,
                               Probes::Set::BYTES);
  TEST_ASSERT_EQUAL_UINT8(2, read.swap.clearedCount);
  TEST_ASSERT_EQUAL_UINT8(12, read.swap.cleared[0]);
  TEST_ASSERT_EQUAL_UINT8(200, read.swap.cleared[1]);

  // No swap being judged and none that has cleared a socket: no line.
  swap.clear();
  TEST_ASSERT_FALSE(Ledger::swapLine(line, sizeof(line), swap));
}

void test_a_board_without_a_table_replays_as_logged() {
  replaysAsLogged(NO_TABLE);
}

void test_a_swap_offered_replays_as_logged() {
  replaysAsLogged(OFFERED);
}

// Of two ledgers the last is read: the swap judged, not the one before. The
// suspects it has cleared are computed again from the swap's fields.
void test_the_last_ledger_of_a_log_replays_as_logged() {
  const LedgerReplay::Recorded recorded = readOf(JUDGED);
  TEST_ASSERT_TRUE(recorded.swap.pending);
  TEST_ASSERT_TRUE(anyHas(recorded.lines, "Ledger: swapped Z19 and Z18: went with the chip"));
  TEST_ASSERT_TRUE(
      anyHas(LedgerReplay::replay(recorded), "[INFO] Ledger: cleared by swap Z33 Z34 Z68"));
  replaysAsLogged(JUDGED);
}

// A report of 1.6.0 to 1.7.0 has a table and no map line: its ledger replays
// as logged, the map lines left out - and the replay says so.
void test_a_report_without_map_lines_replays_as_logged() {
  TEST_ASSERT_FALSE(readOf(REPORT_WITHOUT_MAP).mapped);
  replaysAsLogged(REPORT_WITHOUT_MAP, true);
}

// A report of 1.8.0 ends its ledger with the map lines, which are replayed.
void test_a_report_with_map_lines_replays_as_logged() {
  const LedgerReplay::Recorded recorded = readOf(REPORT);
  TEST_ASSERT_TRUE(recorded.mapped);
  TEST_ASSERT_TRUE(recorded.swap.pending);
  replaysAsLogged(REPORT);
}

// A ledger of 1.8.0 on a machine with D3 and D4 bridged: the evidence line
// counts the pairs Bus Check found (bridges=) and the line after it names
// them. Both are evidence - said, not judged - and the ledger replays as
// logged; the tool has the line to name. A log without bridges= (before
// 1.8.0, OFFERED) knows of none, and replays as before.
void test_the_bridged_lines_are_read_as_evidence_and_replay_as_logged() {
  std::string log = garbled(OFFERED, "areas=13 passed=", "areas=13 bridges=1 passed=");
  // The line after the evidence line.
  const size_t at = log.find('\n', log.find("Ledger: evidence"));
  TEST_ASSERT_TRUE(at != std::string::npos);
  log.insert(at + 1, "[WARN] Ledger: bridged D3 D4\n");
  const LedgerReplay::Recorded recorded = readOf(log.c_str());
  TEST_ASSERT_TRUE(recorded.found);
  TEST_ASSERT_EQUAL_UINT8(1, recorded.bridges);
  TEST_ASSERT_EQUAL_STRING("[WARN] Ledger: bridged D3 D4", recorded.bridged.c_str());
  TEST_ASSERT_FALSE(anyHas(recorded.lines, "Ledger: bridged"));
  replaysAsLogged(log.c_str());

  const LedgerReplay::Recorded before = readOf(OFFERED);
  TEST_ASSERT_EQUAL_UINT8(0, before.bridges);
  TEST_ASSERT_TRUE(before.bridged.empty());
}

// The line the firmware writes, as the replay reads it: the pairs kept by
// their lines, and the others counted.
void test_the_bridged_line_names_the_first_two_pairs() {
  Crosstalk::Result result;
  result.count = 0;
  result.more = false;
  Crosstalk::addPair(result, Crosstalk::DATA_FIRST + 3, Crosstalk::DATA_FIRST + 4);
  Crosstalk::addPair(result, Crosstalk::ADDRESS_FIRST + 5, Crosstalk::WR);
  Crosstalk::addPair(result, Crosstalk::ADDRESS_FIRST, Crosstalk::ADDRESS_FIRST + 1);
  char line[Ledger::BRIDGED_LINE_SIZE];
  Ledger::bridgedLine(line, sizeof(line), BridgedLines::of(result));
  TEST_ASSERT_EQUAL_STRING("Ledger: bridged D3 D4, A5 WR* +1", line);
}

// bridges= that is no count of the pairs a check lists - a digit garbled in
// the capture - is refused, as a garbled set is.
void test_a_garbled_bridges_count_is_refused() {
  refusedFor(garbled(OFFERED, "areas=13 passed=", "areas=13 bridges=9 passed="),
             "bridges=9 is no count of up to 8 pairs");
  refusedFor(garbled(OFFERED, "areas=13 passed=", "areas=13 bridges=1x passed="),
             "bridges=1x is no count");
}

// The answer on Test Screens in the evidence line: 1 a picture found right,
// which the evidence keeps; 2 one found wrong, which it does not - the flag
// beside it says so (1.8.0); 0 none. Before 1.8.0 there was no 2, and a 1
// read as anything not 0.
void test_the_picture_reads_back_as_none_right_or_wrong() {
  Diagnosis::Evidence evidence;
  evidence.clear();
  char line[Ledger::LINE_SIZE];
  const uint8_t revG = (uint8_t)BoardRevision::REV_G;
  const uint8_t modelI = (uint8_t)Target::Kind::MODEL_I;

  Ledger::evidenceLine(line, sizeof(line), modelI, revG, evidence, 0, 0, 0, true);
  TEST_ASSERT_NOT_NULL(strstr(line, " picture=2 "));
  LedgerReplay::Recorded wrong;
  TEST_ASSERT_TRUE(LedgerReplay::parseEvidence(line, wrong));
  TEST_ASSERT_FALSE(wrong.evidence.pictureGood);
  TEST_ASSERT_TRUE(wrong.pictureWrong);

  evidence.pictureGood = true;  // a picture found right is never wrong
  Ledger::evidenceLine(line, sizeof(line), modelI, revG, evidence, 0, 0, 0, false);
  TEST_ASSERT_NOT_NULL(strstr(line, " picture=1 "));
  LedgerReplay::Recorded right;
  TEST_ASSERT_TRUE(LedgerReplay::parseEvidence(line, right));
  TEST_ASSERT_TRUE(right.evidence.pictureGood);
  TEST_ASSERT_FALSE(right.pictureWrong);

  const LedgerReplay::Recorded none = readOf(OFFERED);
  TEST_ASSERT_FALSE(none.evidence.pictureGood);
  TEST_ASSERT_FALSE(none.pictureWrong);
  refusedFor(garbled(OFFERED, "picture=0", "picture=3"), "picture=3 is none of 0, 1 and 2");
}

// A picture judged wrong: the ledger names the parts a picture found right
// would have put by eye - the video chain, which no probe sees - to look at
// after the monitor, after the states and before the map. Replayed as the
// harness writes it; found right, they are BY EYE and nothing is to look at.
void test_a_picture_judged_wrong_names_the_parts_to_look_at() {
  const char* const lookAt =
      "[WARN] Ledger: picture wrong, look at Q1-2 Z5-6 Z8-12 Z26 Z29 Z32 Z50 Z57-58 Z65-66";
  std::string log = garbled(OFFERED, "picture=0", "picture=2");
  log.insert(log.find("[INFO] Ledger: map "), std::string(lookAt) + "\n");
  const LedgerReplay::Recorded recorded = readOf(log.c_str());
  TEST_ASSERT_TRUE(recorded.pictureWrong);
  replaysAsLogged(log.c_str());
  TEST_ASSERT_TRUE(anyHas(recorded.lines, "eye=0 "));

  LedgerReplay::Recorded right = readOf(garbled(OFFERED, "picture=0", "picture=1").c_str());
  const std::vector<std::string> lines = LedgerReplay::replay(right);
  TEST_ASSERT_FALSE(anyHas(lines, "picture wrong"));
  TEST_ASSERT_TRUE(anyHas(lines, "eye=17 "));
  TEST_ASSERT_TRUE(anyHas(lines, "Ledger: BY EYE: Q1-2 Z5-6 Z8-12 Z26 Z29 Z32 Z50 Z57-58 Z65-66"));

  // Without a table there is nothing to name.
  const std::vector<std::string> none =
      LedgerReplay::replay(readOf(garbled(NO_TABLE, "picture=0", "picture=2").c_str()));
  TEST_ASSERT_FALSE(anyHas(none, "picture wrong"));
}

// A log of a firmware before 1.3.0 has no evidence lines: nothing to replay,
// and no reason but that.
void test_a_ledger_without_evidence_lines_is_not_replayed() {
  const LedgerReplay::Recorded recorded = readOf(
      "[INFO] Ledger: BEGIN board=Rev G passed=1 failed=0 ran=no target=Model I\n"
      "[INFO] Ledger: END\n");
  TEST_ASSERT_FALSE(recorded.found);
  TEST_ASSERT_TRUE(recorded.why.empty());
}

// An Expansion Interface alone is computed on its own table, whatever board
// revision is set: a clock that never sets its bit has suspects there.
void test_an_interface_alone_is_computed_on_its_own_table() {
  LedgerReplay::Recorded recorded;
  recorded.found = true;
  recorded.target = (uint8_t)Target::Kind::EI_ALONE;
  recorded.board = (uint8_t)BoardRevision::UNKNOWN;
  recorded.targetName = "EI alone";
  recorded.boardName = "Unknown";
  recorded.evidence.note(Probes::id(Probes::EI_CHECK, Probes::EI_TIMER_SETS), false);
  const std::vector<std::string> lines = LedgerReplay::replay(recorded);
  TEST_ASSERT_FALSE(anyHas(lines, "no table"));
  TEST_ASSERT_TRUE(anyHas(lines, "Ledger: suspect ei."));
}

// A set of one digit too few or too many - a character lost or doubled in
// the capture - and one with a character that is no digit are refused, with
// the field and what is wrong with it. Before 1.8.0 one digit lost read as
// another set, "differs from the log"; two, as no evidence lines; three, past
// the end of the line.
void test_a_set_of_another_width_or_garbled_is_refused_as_malformed() {
  const char* const passed = "passed=FFFFFFFFFFFFFFFF8FFFF7";
  refusedFor(garbled(OFFERED, passed, "passed=FFFFFFFFFFFFFFFF8FFF7"), "passed= has 39 digits");
  refusedFor(garbled(OFFERED, passed, "passed=FFFFFFFFFFFFFFFF8FF7"), "passed= has 38 digits");
  refusedFor(garbled(OFFERED, passed, "passed=FFFFFFFFFFFFFFFF8F7"), "passed= has 37 digits");
  refusedFor(garbled(OFFERED, "failed=0000", "failed=00000"), "failed= has 41 digits, not 40");
  refusedFor(garbled(OFFERED, passed, "passed=FFFFFFFFFFFFFFFF8FFFG7"), "passed= has 'G'");
  refusedFor(garbled(OFFERED, "picture=0", "picture="), "target= to areas= do not read");
  refusedFor(garbled(OFFERED, passed, "passed=FFFFFFFFFFFFFFFF8FFF7"), MALFORMED);
}

// A log of 1.3.0 to 1.5.x has sets of 32 digits, of 128 probes numbered
// otherwise: its version's tool replays it. Before 1.8.0 the replay said the
// log had no evidence lines (as the example of docs/conventions.md, 3.1).
void test_a_log_of_1_5_0_or_earlier_is_refused_for_its_version() {
  const std::string log =
      "[INFO] Ledger: BEGIN board=Rev G passed=98 failed=1 ran=no target=Model I\n"
      "[INFO] Ledger: evidence target=2 board=4 ran=0 picture=0 results=13 areas=13 "
      "passed=FFFFFFFFFFFFFFFFFFFFF70000FF0700 failed=00000000000000000000080000000000\n"
      "[INFO] Ledger: suspect=1 undecided=0 untested=0 partly=0 good=124 seen=0 eye=0 "
      "unreached=31\n"
      "[INFO] Ledger: END\n";
  refusedFor(log, "a log of 1.5.0 or earlier");
  TEST_ASSERT_TRUE(readOf(log.c_str()).why.find("malformed") == std::string::npos);
}

// A swap that names a part past its table - the board's 156 - is refused
// before anything reads that part. Before 1.8.0 the replay read the table
// past its end (ASan: global-buffer-overflow in FaultDictionary::partAt).
void test_a_swap_past_its_table_is_refused() {
  const std::string parts = std::to_string(DictionaryRevG::PART_COUNT);
  refusedFor(garbled(JUDGED, "with=28", ("with=" + parts).c_str()),
             ("part " + parts + ", past the " + parts + " parts of its table").c_str());
  refusedFor(garbled(JUDGED, "from=29", "from=255"), "part 255, past the 156 parts");
  refusedFor(garbled(JUDGED, "cleared=-", ("cleared=12," + parts).c_str()), "past the 156 parts");
  refusedFor(garbled(JUDGED, "from=29", "from=300"), "from=300 is past the 255 parts");
  refusedFor(garbled(JUDGED, "cleared=-", "cleared=12,,13"), "cleared=12,,13 is neither");
  refusedFor(garbled(JUDGED, "with=28", "wiht=28"), "the swap's pending= to areas= do not read");
  // Every part on the table, the last one included: replayed.
  const std::string last = std::to_string(DictionaryRevG::PART_COUNT - 1);
  TEST_ASSERT_TRUE(
      readOf(garbled(JUDGED, "cleared=-", ("cleared=0," + last).c_str()).c_str()).found);
}

// Where the last ledger of a log cannot be read, the one before it is not
// replayed in its place: the replay would answer for another ledger.
void test_an_earlier_ledger_is_not_replayed_for_the_last() {
  TEST_ASSERT_TRUE(readOf(JUDGED).swap.pending);
  refusedFor(garbled(JUDGED, "passed=FFFFFFFFFFFFFFFF8FFFFB", "passed=FFFFFFFFFFFFFFFF8FFFB"),
             "passed= has 39 digits");
}

// The longest swap line - three digits wherever a number can have them, every
// probe set and every socket cleared - is written whole into LINE_SIZE: the
// sockets' text holds CLEARED_MAX of them and nothing is cut.
void test_the_longest_swap_line_is_written_whole() {
  SwapCheck::Swap swap;
  swap.clear();
  swap.pending = true;
  swap.from = 255;
  swap.with = 255;
  swap.areasFailedBefore = 0x1FF;  // the nine areas the ledger keeps
  memset(swap.ranBefore.bits, 0xFF, Probes::Set::BYTES);
  memset(swap.failedBefore.bits, 0xFF, Probes::Set::BYTES);
  std::string cleared;
  for (uint8_t i = 0; i < SwapCheck::CLEARED_MAX; i++) {
    swap.cleared[i] = 255;
    cleared += i == 0 ? "255" : ",255";
  }
  swap.clearedCount = SwapCheck::CLEARED_MAX;
  const std::string all(2 * Probes::Set::BYTES, 'F');
  const std::string expected =
      "Ledger: evidence swap pending=1 from=255 with=255 areas=1FF ran=" + all + " failed=" + all +
      " cleared=" + cleared;

  char line[Ledger::LINE_SIZE];
  TEST_ASSERT_TRUE(Ledger::swapLine(line, sizeof(line), swap));
  TEST_ASSERT_EQUAL_STRING(expected.c_str(), line);
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_a_set_is_written_byte_by_byte_the_first_first);
  RUN_TEST(test_the_evidence_lines_read_back_as_they_are_written);
  RUN_TEST(test_the_longest_swap_line_is_written_whole);
  RUN_TEST(test_a_board_without_a_table_replays_as_logged);
  RUN_TEST(test_a_swap_offered_replays_as_logged);
  RUN_TEST(test_the_last_ledger_of_a_log_replays_as_logged);
  RUN_TEST(test_a_report_without_map_lines_replays_as_logged);
  RUN_TEST(test_a_report_with_map_lines_replays_as_logged);
  RUN_TEST(test_the_picture_reads_back_as_none_right_or_wrong);
  RUN_TEST(test_a_picture_judged_wrong_names_the_parts_to_look_at);
  RUN_TEST(test_the_bridged_lines_are_read_as_evidence_and_replay_as_logged);
  RUN_TEST(test_the_bridged_line_names_the_first_two_pairs);
  RUN_TEST(test_a_garbled_bridges_count_is_refused);
  RUN_TEST(test_a_ledger_without_evidence_lines_is_not_replayed);
  RUN_TEST(test_an_interface_alone_is_computed_on_its_own_table);
  RUN_TEST(test_a_set_of_another_width_or_garbled_is_refused_as_malformed);
  RUN_TEST(test_a_log_of_1_5_0_or_earlier_is_refused_for_its_version);
  RUN_TEST(test_a_swap_past_its_table_is_refused);
  RUN_TEST(test_an_earlier_ledger_is_not_replayed_for_the_last);
  return UNITY_END();
}
