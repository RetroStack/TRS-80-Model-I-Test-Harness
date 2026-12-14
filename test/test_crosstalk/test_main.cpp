// Finding lines of the expansion bus that follow each other
// (M1TestHarness/Crosstalk.h).
//
// The check pulls one line LOW at a time, with every other line an input
// that is pulled up, and looks for lines that go LOW with it. The bus here
// is a model: lines that are pulled up, bridges between them, lines that
// something holds LOW, and a Model I that answers a read. The last tests
// run it on the board models (test/support/boardsim), whose healthy boards
// it has to leave without a pair.
#include <stdint.h>
#include <stdio.h>
#include <unity.h>

#include <set>
#include <utility>
#include <vector>

#include "Crosstalk.h"
#include "Target.h"
#include "boardsim/BoardSim.h"
#include "boardsim/ModelIMachine.h"
#include "boardsim/ProbeRun.h"
#include "boardsim/SimBus.h"
#include "boardsim/boards/BoardEi.h"

void setUp() {}
void tearDown() {}

namespace {

using namespace Crosstalk;

struct ModelBus {
  std::vector<std::pair<uint8_t, uint8_t> > bridges;
  std::set<uint8_t> heldLow;  // by a fault, or by something that drives the line
  bool modelIAnswersReads;    // RD* or IN* LOW: the Model I drives D6 and D7 LOW
  uint8_t flaky;              // a line that goes LOW with every second pull of anything
  bool prepared;
  bool finished;
  int16_t pulled;  // the line the check holds LOW, or -1
  uint16_t pulls;
  std::set<uint8_t> everPulled;

  ModelBus()
      : modelIAnswersReads(false),
        flaky(LINE_COUNT),
        prepared(false),
        finished(false),
        pulled(-1),
        pulls(0) {}

  void bridge(uint8_t a, uint8_t b) {
    bridges.push_back(std::make_pair(a, b));
  }

  // --- what the check calls -------------------------------------------------
  void prepare() {
    prepared = true;
  }

  void pull(uint8_t line) {
    TEST_ASSERT_TRUE_MESSAGE(prepared && !finished, "pull() outside prepare()..finish()");
    TEST_ASSERT_EQUAL_INT16_MESSAGE(-1, pulled, "two lines pulled at once");
    pulled = line;
    pulls++;
    everPulled.insert(line);
  }

  void release(uint8_t line) {
    TEST_ASSERT_EQUAL_INT16_MESSAGE(line, pulled, "release() of a line that is not pulled");
    pulled = -1;
  }

  void finish() {
    TEST_ASSERT_EQUAL_INT16_MESSAGE(-1, pulled, "a line is still pulled at the end");
    finished = true;
  }

  Levels read() const {
    // LOW: what is pulled or held, and everything bridged to it.
    bool low[LINE_COUNT] = {false};
    if (pulled >= 0) {
      low[pulled] = true;
    }
    for (std::set<uint8_t>::const_iterator it = heldLow.begin(); it != heldLow.end(); ++it) {
      low[*it] = true;
    }
    low[TEST] = true;  // the harness holds the bus
    for (bool changed = true; changed;) {
      changed = false;
      for (size_t i = 0; i < bridges.size(); i++) {
        const uint8_t a = bridges[i].first;
        const uint8_t b = bridges[i].second;
        if (low[a] != low[b]) {
          low[a] = low[b] = true;
          changed = true;
        }
      }
    }
    if (modelIAnswersReads && (low[RD] || low[IN])) {
      low[6] = low[7] = true;
    }
    if (flaky < LINE_COUNT && pulled >= 0 && pulls % 2 == 0) {
      low[flaky] = true;
    }

    Levels levels = {0xFF, 0xFFFF, 0x0FFF};
    for (uint8_t line = 0; line < LINE_COUNT; line++) {
      if (low[line]) {
        clear(levels, line);
      }
    }
    return levels;
  }
};

Result check(ModelBus& bus, bool boardDrivesDramControl = false, uint16_t leftOut = 0) {
  Result result;
  run(bus, boardDrivesDramControl, leftOut, result);
  TEST_ASSERT_TRUE(bus.prepared);
  TEST_ASSERT_TRUE(bus.finished);
  return result;
}

bool hasPair(const Result& result, uint8_t a, uint8_t b) {
  for (uint8_t i = 0; i < result.count; i++) {
    if (result.pairs[i].a == a && result.pairs[i].b == b) {
      return true;
    }
  }
  return false;
}

}  // namespace

void test_a_good_bus_has_no_lines_that_follow_each_other() {
  ModelBus bus;
  const Result result = check(bus);
  TEST_ASSERT_EQUAL_UINT8(0, result.count);
  // Nothing was LOW before the check pulled anything.
  TEST_ASSERT_TRUE(none(result.idleLow));
  // 8 data, 16 address and 7 of the 12 control lines are pulled.
  TEST_ASSERT_EQUAL_UINT(31, bus.everPulled.size());
}

void test_the_lines_that_must_not_be_pulled_never_are() {
  ModelBus bus;
  bus.bridge(3, 4);
  check(bus);
  // A write strobe: with it LOW, whatever the address and data lines read is
  // written - to a port, or to the floppy controller.
  TEST_ASSERT_EQUAL_UINT(0, bus.everPulled.count(WR));
  TEST_ASSERT_EQUAL_UINT(0, bus.everPulled.count(OUT));
  // TEST* holds the bus; SYS_RES* and INT_ACK* are inputs of the harness.
  TEST_ASSERT_EQUAL_UINT(0, bus.everPulled.count(TEST));
  TEST_ASSERT_EQUAL_UINT(0, bus.everPulled.count(SYS_RES));
  TEST_ASSERT_EQUAL_UINT(0, bus.everPulled.count(INT_ACK));
  TEST_ASSERT_FALSE(isSource(WR, false));
  TEST_ASSERT_FALSE(isSource(OUT, false));
  TEST_ASSERT_FALSE(isSource(LINE_COUNT, false));
}

void test_two_bridged_data_lines_are_found_once() {
  ModelBus bus;
  bus.bridge(3, 4);  // D3 and D4
  const Result result = check(bus);
  // D3 follows D4 and D4 follows D3: one bridge, reported once.
  TEST_ASSERT_EQUAL_UINT8(1, result.count);
  TEST_ASSERT_FALSE(result.more);
  TEST_ASSERT_TRUE(hasPair(result, 3, 4));
}

void test_a_bridge_between_two_buses_is_found() {
  ModelBus bus;
  bus.bridge(ADDRESS_FIRST + 15, RD);  // A15 and RD*
  bus.bridge(0, ADDRESS_FIRST);        // D0 and A0
  const Result result = check(bus);
  TEST_ASSERT_EQUAL_UINT8(2, result.count);
  TEST_ASSERT_TRUE(hasPair(result, ADDRESS_FIRST + 15, RD));
  TEST_ASSERT_TRUE(hasPair(result, 0, ADDRESS_FIRST));
}

void test_a_bridge_to_a_write_strobe_is_found_from_the_other_side() {
  ModelBus bus;
  bus.bridge(ADDRESS_FIRST + 5, WR);  // A5 and WR*: WR* is never pulled, A5 is
  bus.bridge(SYS_RES, WAIT);          // an input of the harness and WAIT*
  const Result result = check(bus);
  TEST_ASSERT_EQUAL_UINT8(2, result.count);
  TEST_ASSERT_TRUE(hasPair(result, ADDRESS_FIRST + 5, WR));
  TEST_ASSERT_TRUE(hasPair(result, SYS_RES, WAIT));
}

void test_a_bridge_between_two_lines_that_are_not_pulled_is_not_found() {
  // The limit of the check, and why the screen names it: neither WR* nor
  // OUT* is pulled, so nothing shows that one follows the other.
  ModelBus bus;
  bus.bridge(WR, OUT);
  TEST_ASSERT_EQUAL_UINT8(0, check(bus).count);
}

void test_a_line_that_is_low_at_rest_is_not_judged() {
  // INT* with an Expansion Interface attached: LOW whenever the bus is held.
  ModelBus bus;
  bus.heldLow.insert(INT);
  bus.heldLow.insert(2);  // D2 stuck LOW
  const Result result = check(bus);
  TEST_ASSERT_EQUAL_UINT8(0, result.count);
  TEST_ASSERT_EQUAL_UINT(0, bus.everPulled.count(INT));
  TEST_ASSERT_EQUAL_UINT(0, bus.everPulled.count(2));
  // They are named as not judged. TEST* is LOW too, and is not: the harness
  // holds it there.
  TEST_ASSERT_FALSE(has(result.idleLow, 0));
  TEST_ASSERT_TRUE(has(result.idleLow, INT));
  TEST_ASSERT_TRUE(has(result.idleLow, 2));
  TEST_ASSERT_FALSE(has(result.idleLow, TEST));
}

void test_a_line_bridged_to_one_that_is_held_low_is_low_at_rest_too() {
  ModelBus bus;
  bus.heldLow.insert(ADDRESS_FIRST + 3);
  bus.bridge(ADDRESS_FIRST + 3, ADDRESS_FIRST + 4);
  const Result result = check(bus);
  // Both read LOW from the start: the stuck-line checks report that. Nothing
  // can follow anything here.
  TEST_ASSERT_EQUAL_UINT8(0, result.count);
  TEST_ASSERT_TRUE(has(result.idleLow, ADDRESS_FIRST + 3));
  TEST_ASSERT_TRUE(has(result.idleLow, ADDRESS_FIRST + 4));
}

void test_the_answer_of_the_model_i_to_a_read_is_not_a_bridge() {
  // RD* or IN* pulled LOW is a read, and the Model I drives the data bus.
  ModelBus bus;
  bus.modelIAnswersReads = true;
  TEST_ASSERT_EQUAL_UINT8(0, check(bus).count);
  TEST_ASSERT_FALSE(isVictimOf(7, RD));
  TEST_ASSERT_FALSE(isVictimOf(0, RAS));
  // A data line is still judged against the other data and address lines.
  TEST_ASSERT_TRUE(isVictimOf(7, 6));
  TEST_ASSERT_TRUE(isVictimOf(7, ADDRESS_FIRST));
  TEST_ASSERT_TRUE(isVictimOf(RD, ADDRESS_FIRST));
}

void test_a_bridge_from_a_data_line_to_a_strobe_is_still_found() {
  // Not from the strobe's side, where data lines are not judged, but from
  // the data line's. Pulling D5 pulls IN*, the Model I answers the read and
  // drives D6 and D7 LOW: those two went LOW because of the read, and are
  // not reported as bridged to D5.
  ModelBus bus;
  bus.modelIAnswersReads = true;
  bus.bridge(5, IN);  // D5 and IN*
  const Result result = check(bus);
  TEST_ASSERT_EQUAL_UINT8(1, result.count);
  TEST_ASSERT_TRUE(hasPair(result, 5, IN));
}

void test_an_address_line_bridged_to_a_strobe_is_found_with_the_answer_on_the_bus() {
  ModelBus bus;
  bus.modelIAnswersReads = true;
  bus.bridge(ADDRESS_FIRST + 2, RD);  // A2 and RD*
  bus.bridge(ADDRESS_FIRST + 2, ADDRESS_FIRST + 3);
  const Result result = check(bus);
  // The three lines are one net: three pairs, and no data line among them.
  TEST_ASSERT_EQUAL_UINT8(3, result.count);
  TEST_ASSERT_TRUE(hasPair(result, ADDRESS_FIRST + 2, RD));
  TEST_ASSERT_TRUE(hasPair(result, ADDRESS_FIRST + 2, ADDRESS_FIRST + 3));
  TEST_ASSERT_TRUE(hasPair(result, ADDRESS_FIRST + 3, RD));
}

void test_a_line_that_goes_low_only_now_and_then_is_not_reported() {
  // Noise on a line: LOW with every second pull, whatever is pulled. Only a
  // line that follows every time is reported.
  ModelBus bus;
  bus.flaky = ADDRESS_FIRST + 9;
  TEST_ASSERT_EQUAL_UINT8(0, check(bus).count);
}

void test_three_lines_bridged_together_are_three_pairs() {
  ModelBus bus;
  bus.bridge(0, 1);
  bus.bridge(1, 2);
  const Result result = check(bus);
  TEST_ASSERT_EQUAL_UINT8(3, result.count);
  TEST_ASSERT_TRUE(hasPair(result, 0, 1));
  TEST_ASSERT_TRUE(hasPair(result, 0, 2));
  TEST_ASSERT_TRUE(hasPair(result, 1, 2));
}

void test_when_there_are_more_pairs_than_are_kept_the_result_says_so() {
  // Six lines bridged together: 15 pairs. The first eight are kept, each
  // once, and the result says that there are more.
  ModelBus bus;
  for (uint8_t line = 0; line < 5; line++) {
    bus.bridge(line, (uint8_t)(line + 1));
  }
  const Result result = check(bus);
  TEST_ASSERT_EQUAL_UINT8(8, MAX_PAIRS);
  TEST_ASSERT_EQUAL_UINT8(MAX_PAIRS, result.count);
  TEST_ASSERT_TRUE(result.more);
  TEST_ASSERT_TRUE(hasPair(result, 0, 1));
  TEST_ASSERT_TRUE(hasPair(result, 0, 5));
  TEST_ASSERT_FALSE(hasPair(result, 4, 5));  // the fifteenth

  // Exactly eight is not "more".
  ModelBus four;
  four.bridge(0, 1);
  four.bridge(1, 2);
  four.bridge(2, 3);  // four lines: six pairs
  four.bridge(8, 9);
  four.bridge(10, 11);  // and two more
  const Result eight = check(four);
  TEST_ASSERT_EQUAL_UINT8(8, eight.count);
  TEST_ASSERT_FALSE(eight.more);
}

void test_on_a_rev_a_board_the_lines_it_keeps_driving_are_not_pulled() {
  // Rev A drives RAS*, CAS* and MUX whatever TEST* says: pulling them LOW
  // would be pulling against its buffer.
  ModelBus bus;
  check(bus, true);
  TEST_ASSERT_EQUAL_UINT(0, bus.everPulled.count(RAS));
  TEST_ASSERT_EQUAL_UINT(0, bus.everPulled.count(MUX));
  TEST_ASSERT_EQUAL_UINT(0, bus.everPulled.count(CAS));
  TEST_ASSERT_EQUAL_UINT(1, bus.everPulled.count(RD));
  TEST_ASSERT_EQUAL_UINT(28, bus.everPulled.size());
}

// ---------------------------------------------------------------------------
// On the board models
// ---------------------------------------------------------------------------

// The check's bus on a SimBus, the harness's pins on a connector of the
// models: an input whose latch is high has its pull-up on, as on the Mega.
// SYS_RES* and INT_ACK* are left as they are, as the bus check leaves them.
// The models keep no charge, so nothing is waited for.
struct BoardBus {
  explicit BoardBus(BoardSim::SimBus& bus) : bus_(bus) {}

  void prepare() {
    bus_.configDataBus(false);
    bus_.writeDataBus(0xFF);
    bus_.configAddressBus(false);
    bus_.writeAddressBus(0xFFFF);
    for (uint8_t i = 0; i < ControlLines::COUNT; i++) {
      if (control(i) != BoardSim::BusLine::TEST && control(i) != BoardSim::BusLine::SYS_RES &&
          control(i) != BoardSim::BusLine::INT_ACK) {
        bus_.configLine(control(i), false);
        bus_.writeLine(control(i), true);
      }
    }
  }

  Levels read() const {
    Levels levels;
    levels.data = bus_.readDataBus();
    levels.address = bus_.readAddressBus();
    levels.control = 0;
    for (uint8_t i = 0; i < ControlLines::COUNT; i++) {
      if (bus_.readLine(control(i))) {
        levels.control = (uint16_t)(levels.control | (1U << i));
      }
    }
    return levels;
  }

  // Level before direction, as the firmware does it.
  void pull(uint8_t line) {
    if (line < ADDRESS_FIRST) {
      bus_.writeDataBus((uint8_t)~(1U << line));
      bus_.configDataPins((uint8_t)(1U << line));
    } else if (line < CONTROL_FIRST) {
      bus_.writeAddressBus((uint16_t)~(1U << (line - ADDRESS_FIRST)));
      bus_.configAddressPins((uint16_t)(1U << (line - ADDRESS_FIRST)));
    } else {
      bus_.writeLine(control(line - CONTROL_FIRST), false);
      bus_.configLine(control(line - CONTROL_FIRST), true);
    }
  }

  void release(uint8_t line) {
    if (line < ADDRESS_FIRST) {
      bus_.configDataPins(0);
      bus_.writeDataBus(0xFF);
    } else if (line < CONTROL_FIRST) {
      bus_.configAddressPins(0);
      bus_.writeAddressBus(0xFFFF);
    } else {
      bus_.configLine(control(line - CONTROL_FIRST), false);
      bus_.writeLine(control(line - CONTROL_FIRST), true);
    }
  }

  void finish() {}

 private:
  // A control line in the check's order, which is ControlLine's.
  static BoardSim::BusLine control(uint8_t line) {
    return BoardSim::LinePins::lineOf(line);
  }

  BoardSim::SimBus& bus_;
};

Result checkOnBoard(BoardSim::SimBus& bus, bool revA = false, uint16_t leftOut = 0) {
  BoardBus io(bus);
  Result result;
  run(io, revA, leftOut, result);
  return result;
}

// A line as the check numbers it, for a failure's message.
void assertNoPair(const Result& result, const char* board) {
  char message[96];
  snprintf(message, sizeof(message), "%s: first pair %u-%u", board,
           result.count != 0 ? (unsigned)result.pairs[0].a : 0U,
           result.count != 0 ? (unsigned)result.pairs[0].b : 0U);
  TEST_ASSERT_EQUAL_UINT8_MESSAGE(0, result.count, message);
  TEST_ASSERT_FALSE_MESSAGE(result.more, board);
}

void test_healthy_model_i_boards_have_no_lines_that_follow_each_other() {
  // Rev A keeps driving RAS*, CAS* and MUX: not pulled there, as the bus
  // check does it on a board set to Rev A.
  const struct {
    BoardSim::Revision revision;
    const char* name;
  } boards[] = {{BoardSim::Revision::A, "Rev A"},
                {BoardSim::Revision::D, "Rev D"},
                {BoardSim::Revision::E, "Rev E"},
                {BoardSim::Revision::G, "Rev G"}};
  for (size_t i = 0; i < sizeof(boards) / sizeof(boards[0]); i++) {
    BoardSim::ModelIMachine machine(boards[i].revision);
    assertNoPair(checkOnBoard(machine.bus, boards[i].revision == BoardSim::Revision::A),
                 boards[i].name);
  }
}

void test_a_healthy_interface_has_no_lines_that_follow_each_other() {
  BoardSim::ModelIMachine withModelI(BoardSim::Revision::G, true, true);
  assertNoPair(checkOnBoard(withModelI.bus), "Rev G with its interface");

  BoardSim::Board board;
  const uint8_t ei = board.add(BoardEi::DEF);
  BoardSim::SimBus bus(board, ei, "J2");
  board.powerUp();
  bus.begin();
  bus.releaseSharedLines();
  TEST_ASSERT_TRUE(bus.takeBus());
  assertNoPair(checkOnBoard(bus), "interface alone");
}

void test_two_bridged_data_lines_on_a_rev_g_are_found() {
  BoardSim::ModelIMachine machine(BoardSim::Revision::G);
  machine.board.bridge(machine.bus.netOfData(3), machine.bus.netOfData(4));
  const Result result = checkOnBoard(machine.bus);
  TEST_ASSERT_EQUAL_UINT8(1, result.count);
  TEST_ASSERT_TRUE(hasPair(result, DATA_FIRST + 3, DATA_FIRST + 4));
}

void test_an_address_line_bridged_to_wr_on_a_rev_g_is_found() {
  // WR* is never pulled; the bridge is found from A5's side.
  BoardSim::ModelIMachine machine(BoardSim::Revision::G);
  machine.board.bridge(machine.bus.netOfAddress(5), machine.bus.netOfLine(BoardSim::BusLine::WR));
  const Result result = checkOnBoard(machine.bus);
  TEST_ASSERT_EQUAL_UINT8(1, result.count);
  TEST_ASSERT_TRUE(hasPair(result, ADDRESS_FIRST + 5, WR));
}

void test_a_line_nothing_holds_is_left_out_on_an_interface_alone() {
  // INT_ACK* on an Expansion Interface alone: no gate drives it, and the
  // harness has no pull-up for it. A line that floats next to RD* on the
  // ribbon may copy it. The bus check does not judge the line there, and
  // neither does this check.
  const uint16_t leftOut =
      linesNothingHolds(Target::busCheckPlan(Target::Kind::EI_ALONE).judgeIntAck);
  TEST_ASSERT_EQUAL_HEX16(1U << (INT_ACK - CONTROL_FIRST), leftOut);
  ModelBus bus;
  bus.bridge(INT_ACK, RD);
  const Result result = check(bus, false, leftOut);
  TEST_ASSERT_EQUAL_UINT8(0, result.count);
  TEST_ASSERT_FALSE(result.more);
  TEST_ASSERT_EQUAL_HEX16(leftOut, result.leftOut);
  TEST_ASSERT_EQUAL_UINT(0, bus.everPulled.count(INT_ACK));

  // Read LOW at rest, it is still not among the lines that were LOW: it is
  // left out, not judged by its level.
  ModelBus low;
  low.heldLow.insert(INT_ACK);
  const Result atRest = check(low, false, leftOut);
  TEST_ASSERT_EQUAL_UINT8(0, atRest.count);
  TEST_ASSERT_FALSE(has(atRest.idleLow, INT_ACK));
  TEST_ASSERT_TRUE(none(atRest.idleLow));

  // A bridge between two lines that are judged is found there as anywhere.
  ModelBus bridged;
  bridged.bridge(INT_ACK, RD);
  bridged.bridge(3, 4);
  const Result judged = check(bridged, false, leftOut);
  TEST_ASSERT_EQUAL_UINT8(1, judged.count);
  TEST_ASSERT_TRUE(hasPair(judged, 3, 4));
}

void test_on_a_model_i_every_line_is_judged_as_before() {
  // A main board drives INT_ACK*: nothing is left out, and a line that
  // follows RD* there is a pair.
  const uint16_t leftOut =
      linesNothingHolds(Target::busCheckPlan(Target::Kind::MODEL_I).judgeIntAck);
  TEST_ASSERT_EQUAL_HEX16(0, leftOut);
  ModelBus bus;
  bus.bridge(INT_ACK, RD);
  const Result result = check(bus, false, leftOut);
  TEST_ASSERT_EQUAL_UINT8(1, result.count);
  TEST_ASSERT_TRUE(hasPair(result, RD, INT_ACK));
  TEST_ASSERT_EQUAL_HEX16(0, result.leftOut);

  // The bridges of the board models are still found.
  BoardSim::ModelIMachine data(BoardSim::Revision::G);
  data.board.bridge(data.bus.netOfData(3), data.bus.netOfData(4));
  const Result d3d4 = checkOnBoard(data.bus, false, leftOut);
  TEST_ASSERT_EQUAL_UINT8(1, d3d4.count);
  TEST_ASSERT_TRUE(hasPair(d3d4, DATA_FIRST + 3, DATA_FIRST + 4));
  BoardSim::ModelIMachine write(BoardSim::Revision::G);
  write.board.bridge(write.bus.netOfAddress(5), write.bus.netOfLine(BoardSim::BusLine::WR));
  const Result a5wr = checkOnBoard(write.bus, false, leftOut);
  TEST_ASSERT_EQUAL_UINT8(1, a5wr.count);
  TEST_ASSERT_TRUE(hasPair(a5wr, ADDRESS_FIRST + 5, WR));
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_a_good_bus_has_no_lines_that_follow_each_other);
  RUN_TEST(test_the_lines_that_must_not_be_pulled_never_are);
  RUN_TEST(test_two_bridged_data_lines_are_found_once);
  RUN_TEST(test_a_bridge_between_two_buses_is_found);
  RUN_TEST(test_a_bridge_to_a_write_strobe_is_found_from_the_other_side);
  RUN_TEST(test_a_bridge_between_two_lines_that_are_not_pulled_is_not_found);
  RUN_TEST(test_a_line_that_is_low_at_rest_is_not_judged);
  RUN_TEST(test_a_line_bridged_to_one_that_is_held_low_is_low_at_rest_too);
  RUN_TEST(test_the_answer_of_the_model_i_to_a_read_is_not_a_bridge);
  RUN_TEST(test_a_bridge_from_a_data_line_to_a_strobe_is_still_found);
  RUN_TEST(test_an_address_line_bridged_to_a_strobe_is_found_with_the_answer_on_the_bus);
  RUN_TEST(test_a_line_that_goes_low_only_now_and_then_is_not_reported);
  RUN_TEST(test_three_lines_bridged_together_are_three_pairs);
  RUN_TEST(test_when_there_are_more_pairs_than_are_kept_the_result_says_so);
  RUN_TEST(test_on_a_rev_a_board_the_lines_it_keeps_driving_are_not_pulled);
  RUN_TEST(test_healthy_model_i_boards_have_no_lines_that_follow_each_other);
  RUN_TEST(test_a_healthy_interface_has_no_lines_that_follow_each_other);
  RUN_TEST(test_two_bridged_data_lines_on_a_rev_g_are_found);
  RUN_TEST(test_an_address_line_bridged_to_wr_on_a_rev_g_is_found);
  RUN_TEST(test_a_line_nothing_holds_is_left_out_on_an_interface_alone);
  RUN_TEST(test_on_a_model_i_every_line_is_judged_as_before);
  return UNITY_END();
}
