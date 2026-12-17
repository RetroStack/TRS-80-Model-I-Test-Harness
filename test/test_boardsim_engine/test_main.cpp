// The board simulator itself, on a board small enough to check by hand.
//
// The real boards are generated from netlists; what each kind of element
// does, how nets resolve and what a fault does to them is written in
// BoardSim.h and tested here, one behaviour at a time.
#include <signal.h>
#include <stdint.h>
#include <sys/wait.h>
#include <unistd.h>
#include <unity.h>

#include <string>

#include "CellPattern.h"
#include "boardsim/BoardSim.h"

using BoardSim::Board;
using BoardSim::Kind;
using BoardSim::L0;
using BoardSim::L1;
using BoardSim::Level;
using BoardSim::LZ;
using BoardSim::PinFault;

void setUp() {}
void tearDown() {}

namespace {

// ---------------------------------------------------------------------------
// The test board. Nets by number; the comment says what is on each.
// ---------------------------------------------------------------------------

enum Net : uint16_t {
  NONE,
  VCC,
  GND,
  A,  // inputs of the NAND
  B,
  NAND_Y,
  T_IN,  // two buffers onto one bus
  T_EN,
  T2_IN,
  T2_EN,
  BUS,    // has a pull-up
  OC_IN,  // open-collector inverter
  OC_Y,   // has a pull-up
  SEL_A,  // decoder
  SEL_B,
  DEC_C,
  DEC_G,
  Y0,
  Y1,
  Y2,
  Y3,
  MUX_S,  // multiplexer
  MUX_G,
  MUX_A,
  MUX_B,
  MUX_Y,
  FF_D,  // flip-flop
  FF_CLK,
  FF_PRE,
  FF_CLR,
  FF_Q,
  FF_QN,
  LINK_A,  // a strap between two nets
  LINK_B,
  RING,  // an inverter that feeds itself
  PULLED_DOWN,
  NET_COUNT
};

const BoardSim::NetDef NETS[NET_COUNT] = {
    {"", BoardSim::NET_PLAIN},        {"+5V", BoardSim::NET_HIGH},
    {"GND", BoardSim::NET_LOW},       {"/A", BoardSim::NET_PLAIN},
    {"/B", BoardSim::NET_PLAIN},      {"/Sheet/NAND_Y", BoardSim::NET_PLAIN},
    {"/T_IN", BoardSim::NET_PLAIN},   {"/T_EN", BoardSim::NET_PLAIN},
    {"/T2_IN", BoardSim::NET_PLAIN},  {"/T2_EN", BoardSim::NET_PLAIN},
    {"/BUS", BoardSim::NET_PULL_UP},  {"/OC_IN", BoardSim::NET_PLAIN},
    {"/OC_Y", BoardSim::NET_PULL_UP}, {"/SEL_A", BoardSim::NET_PLAIN},
    {"/SEL_B", BoardSim::NET_PLAIN},  {"/DEC_C", BoardSim::NET_PLAIN},
    {"/DEC_G", BoardSim::NET_PLAIN},  {"/Y0", BoardSim::NET_PULL_UP},
    {"/Y1", BoardSim::NET_PULL_UP},   {"/Y2", BoardSim::NET_PULL_UP},
    {"/Y3", BoardSim::NET_PULL_UP},   {"/MUX_S", BoardSim::NET_PLAIN},
    {"/MUX_G", BoardSim::NET_PLAIN},  {"/MUX_A", BoardSim::NET_PLAIN},
    {"/MUX_B", BoardSim::NET_PLAIN},  {"/MUX_Y", BoardSim::NET_PLAIN},
    {"/FF_D", BoardSim::NET_PLAIN},   {"/FF_CLK", BoardSim::NET_PLAIN},
    {"/FF_PRE", BoardSim::NET_PLAIN}, {"/FF_CLR", BoardSim::NET_PLAIN},
    {"/FF_Q", BoardSim::NET_PLAIN},   {"/FF_QN", BoardSim::NET_PLAIN},
    {"/LINK_A", BoardSim::NET_PLAIN}, {"/LINK_B", BoardSim::NET_PLAIN},
    {"/RING", BoardSim::NET_PLAIN},   {"/PULLED_DOWN", BoardSim::NET_PULL_DOWN},
};

enum Part : uint16_t { U_NAND, U_TRI, U_OC, U_DEC, U_MUX, U_FF, U_STRAP, U_RING, PART_COUNT };

const BoardSim::PartDef PARTS[PART_COUNT] = {
    {"U1", "74LS00", "Test", true},  {"U2", "74LS367", "Test", true},
    {"U3", "74LS05", "Test", true},  {"U4", "74LS156", "Test", true},
    {"U5", "74LS157", "Test", true}, {"U6", "74LS74", "Test", true},
    {"X1", "~", "Test", true},       {"U7", "74LS04", "Test", true},
};

const BoardSim::PinDef PINS[] = {
    {A, 1},      {B, 2},      {NAND_Y, 3},                                    // 0: NAND
    {T_IN, 2},   {T_EN, 1},   {BUS, 3},                                       // 3: buffer
    {T2_IN, 4},  {T2_EN, 15}, {BUS, 5},                                       // 6: second buffer
    {OC_IN, 1},  {OC_Y, 2},                                                   // 9: OC inverter
    {SEL_A, 13}, {SEL_B, 3},  {DEC_C, 1},  {DEC_G, 2},  {Y0, 7},    {Y1, 6},  // 11: decoder
    {Y2, 5},     {Y3, 4},     {MUX_S, 1},  {MUX_G, 15}, {MUX_A, 2}, {MUX_B, 3},
    {MUX_Y, 4},                                                                  // 19: multiplexer
    {FF_D, 2},   {FF_CLK, 3}, {FF_PRE, 4}, {FF_CLR, 1}, {FF_Q, 5},  {FF_QN, 6},  // 24: flip-flop
    {RING, 1},   {RING, 2},                                                      // 30: ring
};

const BoardSim::ElementDef ELEMENTS[] = {
    {Kind::NAND, 0, 0, U_NAND, 0, 3},
    {Kind::TRI, 0, 0, U_TRI, 3, 3},
    {Kind::TRI, 0, 0, U_TRI, 6, 3},
    {Kind::INV, BoardSim::OPEN_COLLECTOR, 0, U_OC, 9, 2},
    {Kind::DEC4, BoardSim::OPEN_COLLECTOR | BoardSim::ENABLE1_HIGH, 0, U_DEC, 11, 8},
    {Kind::MUX2, 0, 0, U_MUX, 19, 5},
    {Kind::DFF, 0, 0, U_FF, 24, 6},
    {Kind::INV, 0, 0, U_RING, 30, 2},
};

const BoardSim::LinkDef LINKS[] = {
    {LINK_A, LINK_B, U_STRAP, 1, true},
};

const uint16_t CONNECTOR_J1[] = {0, A, B, NAND_Y, BUS};

const BoardSim::ConnectorDef CONNECTORS[] = {
    {"J1", CONNECTOR_J1, 4},
};

BoardSim::BoardDef definition(bool withRing) {
  const BoardSim::BoardDef def = {
      NETS,
      NET_COUNT,
      PARTS,
      PART_COUNT,
      PINS,
      ELEMENTS,
      sizeof(ELEMENTS) / sizeof(ELEMENTS[0]) - (withRing ? 0 : 1),
      LINKS,
      sizeof(LINKS) / sizeof(LINKS[0]),
      CONNECTORS,
      sizeof(CONNECTORS) / sizeof(CONNECTORS[0]),
      nullptr,
      0,
  };
  return def;
}

const BoardSim::BoardDef DEF = definition(false);
const BoardSim::BoardDef DEF_WITH_RING = definition(true);

// A board of one definition with a driver on every one of its NETS nets,
// added in the nets' order, so a test sets a net by its number.
template <uint16_t NETS>
struct NetBench {
  explicit NetBench(const BoardSim::BoardDef& def) {
    board.add(def);
    for (uint16_t n = 0; n < NETS; n++) {
      drivers[n] = board.addDriver(n);
    }
    board.powerUp();
  }
  void set(uint16_t net, Level level) {
    board.drive(drivers[net], level);
  }
  Level at(uint16_t net) const {
    return board.level(net);
  }
  Board board;
  uint16_t drivers[NETS];
};

// The test board.
struct Bench : NetBench<NET_COUNT> {
  Bench() : NetBench<NET_COUNT>(DEF) {}
};

}  // namespace

// ---------------------------------------------------------------------------
// Gates and nets
// ---------------------------------------------------------------------------

void test_a_nand_gate() {
  Bench bench;
  const Level inputs[2] = {L0, L1};
  for (uint8_t a = 0; a < 2; a++) {
    for (uint8_t b = 0; b < 2; b++) {
      bench.set(A, inputs[a]);
      bench.set(B, inputs[b]);
      TEST_ASSERT_EQUAL((a && b) ? L0 : L1, bench.at(NAND_Y));
    }
  }
}

void test_changes_held_back_arrive_as_one() {
  // The pins of one port change with one instruction: between hold() and
  // release() the board sees nothing, then all of it.
  Bench bench;
  bench.set(A, L1);
  bench.set(B, L0);
  TEST_ASSERT_EQUAL(L1, bench.at(NAND_Y));
  bench.board.hold();
  bench.set(B, L1);
  TEST_ASSERT_EQUAL(L1, bench.at(NAND_Y));  // not yet
  bench.set(A, L0);
  bench.set(A, L1);
  bench.board.release();
  TEST_ASSERT_EQUAL(L0, bench.at(NAND_Y));
}

void test_an_input_nothing_drives_reads_high() {
  Bench bench;
  bench.set(A, L1);  // B is left alone
  TEST_ASSERT_EQUAL(LZ, bench.at(B));
  TEST_ASSERT_EQUAL(L0, bench.at(NAND_Y));
}

void test_rails_and_pulls() {
  Bench bench;
  TEST_ASSERT_EQUAL(L1, bench.at(VCC));
  TEST_ASSERT_EQUAL(L0, bench.at(GND));
  TEST_ASSERT_EQUAL(L0, bench.at(PULLED_DOWN));
  // A pull gives way to anything that drives.
  bench.set(PULLED_DOWN, L1);
  TEST_ASSERT_EQUAL(L1, bench.at(PULLED_DOWN));
  bench.set(PULLED_DOWN, LZ);
  TEST_ASSERT_EQUAL(L0, bench.at(PULLED_DOWN));
}

void test_a_driver_can_pull_up_what_it_does_not_drive() {
  Bench bench;
  TEST_ASSERT_EQUAL(LZ, bench.at(A));
  bench.board.drive(bench.drivers[A], LZ, true);
  TEST_ASSERT_EQUAL(L1, bench.at(A));
  bench.board.drive(bench.drivers[A], LZ, false);
  TEST_ASSERT_EQUAL(LZ, bench.at(A));
}

void test_a_tri_state_buffer_drives_only_while_enabled() {
  Bench bench;
  bench.set(T2_EN, L1);
  bench.set(T_IN, L0);
  bench.set(T_EN, L0);
  TEST_ASSERT_EQUAL(L0, bench.at(BUS));
  bench.set(T_IN, L1);
  TEST_ASSERT_EQUAL(L1, bench.at(BUS));
  // Disabled: the bus goes to its pull-up, whatever the input is.
  bench.set(T_IN, L0);
  bench.set(T_EN, L1);
  TEST_ASSERT_EQUAL(L1, bench.at(BUS));
}

void test_two_outputs_against_each_other_are_counted_and_read_low() {
  Bench bench;
  bench.set(T_IN, L0);
  bench.set(T2_IN, L1);
  bench.set(T_EN, L1);
  bench.set(T2_EN, L1);
  bench.board.resetContentions();
  bench.set(T_EN, L0);
  TEST_ASSERT_EQUAL_UINT32(0, bench.board.contentions());
  TEST_ASSERT_FALSE(bench.board.contends(BUS));
  bench.set(T2_EN, L0);
  TEST_ASSERT_TRUE(bench.board.contentions() > 0);
  TEST_ASSERT_TRUE(bench.board.contends(BUS));
  TEST_ASSERT_EQUAL(L0, bench.at(BUS));
  // Two outputs that agree are not a contention.
  bench.set(T2_IN, L0);
  TEST_ASSERT_FALSE(bench.board.contends(BUS));
}

void test_an_open_collector_output_only_pulls_low() {
  Bench bench;
  bench.set(OC_IN, L1);
  TEST_ASSERT_EQUAL(L0, bench.at(OC_Y));
  bench.set(OC_IN, L0);
  TEST_ASSERT_EQUAL(L1, bench.at(OC_Y));  // by the pull-up, not by the gate
  // Something else may pull the same net low: that is what it is for.
  bench.board.resetContentions();
  bench.set(OC_Y, L0);
  TEST_ASSERT_EQUAL(L0, bench.at(OC_Y));
  TEST_ASSERT_EQUAL_UINT32(0, bench.board.contentions());
}

void test_a_decoder_pulls_the_chosen_output_low() {
  Bench bench;
  const uint16_t outputs[4] = {Y0, Y1, Y2, Y3};
  bench.set(DEC_C, L1);  // enable 1 is active high on this section
  bench.set(DEC_G, L0);
  for (uint8_t chosen = 0; chosen < 4; chosen++) {
    bench.set(SEL_A, (chosen & 1) ? L1 : L0);
    bench.set(SEL_B, (chosen & 2) ? L1 : L0);
    for (uint8_t i = 0; i < 4; i++) {
      TEST_ASSERT_EQUAL(i == chosen ? L0 : L1, bench.at(outputs[i]));
    }
  }
  // Either enable taken away: no output is low.
  bench.set(DEC_G, L1);
  TEST_ASSERT_EQUAL(L1, bench.at(Y3));
  bench.set(DEC_G, L0);
  bench.set(DEC_C, L0);
  TEST_ASSERT_EQUAL(L1, bench.at(Y3));
}

void test_a_multiplexer_passes_a_or_b() {
  Bench bench;
  bench.set(MUX_G, L0);
  bench.set(MUX_A, L1);
  bench.set(MUX_B, L0);
  bench.set(MUX_S, L0);
  TEST_ASSERT_EQUAL(L1, bench.at(MUX_Y));
  bench.set(MUX_S, L1);
  TEST_ASSERT_EQUAL(L0, bench.at(MUX_Y));
  // Its strobe taken away: the output is low, not released.
  bench.set(MUX_B, L1);
  TEST_ASSERT_EQUAL(L1, bench.at(MUX_Y));
  bench.set(MUX_G, L1);
  TEST_ASSERT_EQUAL(L0, bench.at(MUX_Y));
}

void test_a_flip_flop_takes_d_on_the_rising_edge_only() {
  Bench bench;
  bench.set(FF_PRE, L1);
  bench.set(FF_CLR, L1);
  bench.set(FF_CLK, L0);
  bench.set(FF_D, L1);
  TEST_ASSERT_EQUAL(L0, bench.at(FF_Q));  // nothing yet
  bench.set(FF_CLK, L1);
  TEST_ASSERT_EQUAL(L1, bench.at(FF_Q));
  TEST_ASSERT_EQUAL(L0, bench.at(FF_QN));
  bench.set(FF_D, L0);  // D changing with the clock high does nothing
  TEST_ASSERT_EQUAL(L1, bench.at(FF_Q));
  bench.set(FF_CLK, L0);  // nor does the falling edge
  TEST_ASSERT_EQUAL(L1, bench.at(FF_Q));
  bench.set(FF_CLK, L1);
  TEST_ASSERT_EQUAL(L0, bench.at(FF_Q));
  TEST_ASSERT_EQUAL(L1, bench.at(FF_QN));
}

void test_a_flip_flop_clear_and_preset() {
  Bench bench;
  bench.set(FF_CLR, L1);
  bench.set(FF_PRE, L0);
  TEST_ASSERT_EQUAL(L1, bench.at(FF_Q));
  bench.set(FF_PRE, L1);
  TEST_ASSERT_EQUAL(L1, bench.at(FF_Q));  // it stays
  bench.set(FF_CLR, L0);
  TEST_ASSERT_EQUAL(L0, bench.at(FF_Q));
  // Held clear wins over the clock.
  bench.set(FF_D, L1);
  bench.set(FF_CLK, L0);
  bench.set(FF_CLK, L1);
  TEST_ASSERT_EQUAL(L0, bench.at(FF_Q));
}

void test_a_closed_link_makes_two_nets_one() {
  Bench bench;
  bench.set(LINK_A, L0);
  TEST_ASSERT_EQUAL(L0, bench.at(LINK_B));
  bench.set(LINK_A, L1);
  TEST_ASSERT_EQUAL(L1, bench.at(LINK_B));
  bench.board.setLink(bench.board.part("X1"), 1, false);
  TEST_ASSERT_EQUAL(L1, bench.at(LINK_A));
  TEST_ASSERT_EQUAL(LZ, bench.at(LINK_B));
  bench.board.setLink(bench.board.part("X1"), 1, true);
  TEST_ASSERT_EQUAL(L1, bench.at(LINK_B));
}

void test_a_loop_that_cannot_rest_is_reported() {
  Bench quiet;
  TEST_ASSERT_FALSE(quiet.board.unstable());

  Board ring;
  ring.add(DEF_WITH_RING);
  ring.powerUp();
  TEST_ASSERT_TRUE(ring.unstable());
}

namespace {

// A flip-flop that clears itself while it is set and sets itself while it is
// clear: Q on its own PRE*, Q-bar on its own CLR*, D and CLK on +5 V. There
// is no gate in the loop, only the two inputs that act without a clock.
enum LoopNet : uint16_t { LOOP_NONE, LOOP_VCC, LOOP_Q, LOOP_QN, LOOP_NET_COUNT };

const BoardSim::NetDef LOOP_NETS[LOOP_NET_COUNT] = {
    {"", BoardSim::NET_PLAIN},
    {"+5V", BoardSim::NET_HIGH},
    {"/Q", BoardSim::NET_PLAIN},
    {"/QN", BoardSim::NET_PLAIN},
};

const BoardSim::PartDef LOOP_PARTS[] = {{"U30", "74LS74", "Test", true}};

const BoardSim::PinDef LOOP_PINS[] = {
    {LOOP_VCC, 2}, {LOOP_VCC, 3}, {LOOP_Q, 4}, {LOOP_QN, 1}, {LOOP_Q, 5}, {LOOP_QN, 6},
};

const BoardSim::ElementDef LOOP_ELEMENTS[] = {{Kind::DFF, 0, 0, 0, 0, 6}};

const BoardSim::BoardDef LOOP_DEF = {
    LOOP_NETS, LOOP_NET_COUNT, LOOP_PARTS, 1,       LOOP_PINS, LOOP_ELEMENTS, 1, nullptr,
    0,         nullptr,        0,          nullptr, 0,
};

}  // namespace

void test_a_loop_through_a_flip_flops_preset_and_clear_is_reported() {
  // The flip-flop is looked at once the gates are at rest, and each of its
  // turns makes it due again: a loop with no gate in it goes round there.
  Board loop;
  loop.add(LOOP_DEF);
  loop.powerUp();
  TEST_ASSERT_TRUE(loop.unstable());
  TEST_ASSERT_EQUAL_STRING("U30", loop.unstableAt());
}

// ---------------------------------------------------------------------------
// Finding things
// ---------------------------------------------------------------------------

void test_nets_and_parts_are_found_by_name() {
  Bench bench;
  TEST_ASSERT_EQUAL_UINT16(A, bench.board.net("/A"));
  TEST_ASSERT_EQUAL_UINT16(A, bench.board.net("A"));
  TEST_ASSERT_EQUAL_UINT16(NAND_Y, bench.board.net("NAND_Y"));  // without its sheet
  TEST_ASSERT_EQUAL_UINT16(NAND_Y, bench.board.net("/Sheet/NAND_Y"));
  TEST_ASSERT_EQUAL_UINT16(0, bench.board.net("NO_SUCH_NET"));
  TEST_ASSERT_EQUAL(U_FF, bench.board.part("U6"));
  TEST_ASSERT_EQUAL(-1, bench.board.part("U99"));
  // By what the schematic calls it: a key is found by its legend.
  TEST_ASSERT_EQUAL(U_FF, bench.board.partByValue("74LS74"));
  TEST_ASSERT_EQUAL(-1, bench.board.partByValue("74LS74", 0, 1));  // there is only one
  TEST_ASSERT_EQUAL(-1, bench.board.partByValue("7400"));
  TEST_ASSERT_EQUAL_UINT16(NAND_Y, bench.board.connectorNet(0, "J1", 3));
  TEST_ASSERT_EQUAL_UINT16(0, bench.board.connectorNet(0, "J1", 5));
  TEST_ASSERT_EQUAL_UINT16(0, bench.board.connectorNet(0, "J9", 1));
}

namespace {

// A call on the test board, made in a child process - this program forked,
// so that a stop ends the child and not the tests: whether it stopped the
// child (abort()), and what the child wrote to stderr.
bool stops(void (*call)(Board&), std::string& said) {
  int ends[2];
  TEST_ASSERT_EQUAL_INT(0, pipe(ends));
  fflush(stdout);
  fflush(stderr);
  const pid_t child = fork();
  TEST_ASSERT_TRUE(child >= 0);
  if (child == 0) {
    close(ends[0]);
    dup2(ends[1], 2);
    Bench bench;
    call(bench.board);
    _exit(0);
  }
  close(ends[1]);
  char buffer[128];
  ssize_t got;
  while ((got = read(ends[0], buffer, sizeof(buffer))) > 0) {
    said.append(buffer, (size_t)got);
  }
  close(ends[0]);
  int status = 0;
  waitpid(child, &status, 0);
  return WIFSIGNALED(status) && WTERMSIG(status) == SIGABRT;
}

}  // namespace

void test_a_part_the_board_does_not_have_stops_the_model() {
  // part() answers -1 for a reference it does not know. A fault put on that
  // went nowhere - out of its socket, one byte before the list of parts - and
  // a test of what the fault changes passed without one. Every call that
  // takes a part stops instead, and says what it was asked.
  const struct {
    void (*call)(Board&);
    const char* said;
  } CALLS[] = {
      {[](Board& board) { board.removePart(-1); }, "removePart(-1)"},
      {[](Board& board) { board.removePart(PART_COUNT); }, "removePart(8)"},
      {[](Board& board) { board.faultPin(-1, 3, PinFault::STUCK_LOW); }, "faultPin(-1)"},
      {[](Board& board) { board.openPull(-1, 1); }, "openPull(-1)"},
      {[](Board& board) { board.setLink(-1, 1, false); }, "setLink(-1)"},
      {[](Board& board) { board.linkClosed(-1, 1); }, "linkClosed(-1)"},
      {[](Board& board) { board.setRom(-1, nullptr, 0); }, "setRom(-1)"},
      {[](Board& board) { board.setInterruptRequest(-1, true); }, "setInterruptRequest(-1)"},
      {[](Board& board) { board.pinNet(-1, 3); }, "pinNet(-1)"},
      {[](Board& board) { board.partDef(-1); }, "partDef(-1)"},
      {[](Board& board) { board.boardOf(-1); }, "boardOf(-1)"},
      {[](Board& board) { board.pinsOf(-1); }, "pinsOf(-1)"},
      {[](Board& board) { board.pullsOf(-1); }, "pullsOf(-1)"},
      {[](Board& board) { board.linksOf(-1); }, "linksOf(-1)"},
      {[](Board& board) { board.clockOf(-1); }, "clockOf(-1)"},
      {[](Board& board) { board.tick(-1); }, "tick(-1)"},
  };
  for (const auto& call : CALLS) {
    std::string said;
    TEST_ASSERT_TRUE_MESSAGE(stops(call.call, said), call.said);
    TEST_ASSERT_TRUE_MESSAGE(
        said.find(std::string("BoardSim: ") + call.said + ": no such") != std::string::npos,
        said.c_str());
  }
}

void test_two_boards_joined_by_a_cable() {
  // The same board twice, J1 to J1: A, B, the NAND's output and BUS of the
  // two are one net each.
  Board pair;
  const uint8_t first = pair.add(DEF);
  const uint8_t second = pair.add(DEF);
  pair.join(first, "J1", second, "J1");
  const uint16_t a = pair.addDriver(pair.net("A", first));
  const uint16_t b = pair.addDriver(pair.net("B", first));
  pair.powerUp();
  TEST_ASSERT_TRUE(pair.net("A", second) != pair.net("A", first));
  pair.drive(a, L1);
  pair.drive(b, L1);
  TEST_ASSERT_EQUAL(L1, pair.level(pair.net("A", second)));
  // Both NANDs see the same inputs and drive the one output net the same way.
  TEST_ASSERT_EQUAL(L0, pair.level(pair.net("NAND_Y", second)));
  TEST_ASSERT_FALSE(pair.contends(pair.net("NAND_Y", first)));
  // The parts are two of each.
  TEST_ASSERT_TRUE(pair.part("U1", first) != pair.part("U1", second));
}

// ---------------------------------------------------------------------------
// Faults
// ---------------------------------------------------------------------------

void test_an_output_stuck_low_or_high() {
  Bench bench;
  const int nand = bench.board.part("U1");
  bench.set(A, L0);
  bench.set(B, L0);
  TEST_ASSERT_EQUAL(L1, bench.at(NAND_Y));
  bench.board.faultPin(nand, 3, PinFault::STUCK_LOW);
  TEST_ASSERT_EQUAL(L0, bench.at(NAND_Y));
  bench.board.faultPin(nand, 3, PinFault::STUCK_HIGH);
  bench.set(A, L1);
  bench.set(B, L1);
  TEST_ASSERT_EQUAL(L1, bench.at(NAND_Y));
  bench.board.clearFaults();
  TEST_ASSERT_EQUAL(L0, bench.at(NAND_Y));
}

void test_an_open_output_drives_nothing() {
  Bench bench;
  bench.set(A, L1);
  bench.set(B, L1);
  bench.board.faultPin(bench.board.part("U1"), 3, PinFault::OPEN);
  TEST_ASSERT_EQUAL(LZ, bench.at(NAND_Y));
}

void test_a_stuck_input_is_what_the_gate_sees() {
  Bench bench;
  const int nand = bench.board.part("U1");
  bench.set(A, L1);
  bench.set(B, L1);
  bench.board.faultPin(nand, 1, PinFault::STUCK_LOW);
  TEST_ASSERT_EQUAL(L1, bench.at(NAND_Y));
  TEST_ASSERT_EQUAL(L1, bench.at(A));  // the net itself is as it was
  // An open input floats, and reads high.
  bench.set(A, L0);
  bench.board.faultPin(nand, 1, PinFault::OPEN);
  TEST_ASSERT_EQUAL(L0, bench.at(NAND_Y));
}

void test_a_net_shorted_to_a_rail() {
  Bench bench;
  bench.set(T_IN, L1);
  bench.set(T_EN, L0);
  bench.set(T2_EN, L1);
  TEST_ASSERT_EQUAL(L1, bench.at(BUS));
  bench.board.stickNet(BUS, L0);
  TEST_ASSERT_EQUAL(L0, bench.at(BUS));
  TEST_ASSERT_TRUE(bench.board.contends(BUS));  // the buffer still drives against it
  bench.board.stickNet(BUS, LZ);
  TEST_ASSERT_EQUAL(L1, bench.at(BUS));

  // To +5 V: the rail wins against an output that pulls low, which between
  // two outputs would win.
  bench.set(T_IN, L0);
  TEST_ASSERT_EQUAL(L0, bench.at(BUS));
  bench.board.stickNet(BUS, L1);
  TEST_ASSERT_EQUAL(L1, bench.at(BUS));
  TEST_ASSERT_TRUE(bench.board.contends(BUS));
}

void test_two_nets_bridged() {
  Bench bench;
  bench.set(A, L1);
  bench.set(B, L1);
  bench.set(MUX_G, L0);
  bench.set(MUX_S, L0);
  bench.set(MUX_A, L1);
  TEST_ASSERT_EQUAL(L1, bench.at(MUX_Y));
  // The NAND's output (low) shorted to the multiplexer's (high): low wins.
  bench.board.bridge(NAND_Y, MUX_Y);
  TEST_ASSERT_EQUAL(L0, bench.at(MUX_Y));
  TEST_ASSERT_TRUE(bench.board.contends(MUX_Y));
  bench.board.clearFaults();
  TEST_ASSERT_EQUAL(L1, bench.at(MUX_Y));
  TEST_ASSERT_EQUAL(L0, bench.at(NAND_Y));
}

void test_a_part_that_is_not_there() {
  Bench bench;
  bench.set(T2_EN, L1);
  bench.set(T_IN, L0);
  bench.set(T_EN, L0);
  TEST_ASSERT_EQUAL(L0, bench.at(BUS));
  bench.board.removePart(bench.board.part("U2"));
  TEST_ASSERT_EQUAL(L1, bench.at(BUS));  // only the pull-up is left
  bench.board.clearFaults();
  TEST_ASSERT_EQUAL(L0, bench.at(BUS));
}

// ---------------------------------------------------------------------------
// Memories: a 2102, a 4116 and a ROM on one set of address lines. What the
// two RAM chips do is tested in test_boardsim_chips; here, that the
// simulator connects their pins in the order their kind says.
// ---------------------------------------------------------------------------

namespace {

enum MemoryNet : uint16_t {
  M_NONE,
  AD0,  // AD0..AD9 follow each other
  AD9 = AD0 + 9,
  M_DIN,
  S_ENABLE,  // the 2102
  S_WRITE,
  S_OUT,
  D_WRITE,  // the 4116
  D_RAS,
  D_CAS,
  D_OUT,
  R_SELECT_LOW,  // the ROM: selected by one line low and one high
  R_SELECT_HIGH,
  R_D0,  // R_D0..R_D7 follow each other
  R_D7 = R_D0 + 7,
  MEMORY_NET_COUNT
};

const BoardSim::NetDef MEMORY_NETS[MEMORY_NET_COUNT] = {
    {"", 0},       {"/AD0", 0},  {"/AD1", 0},   {"/AD2", 0},  {"/AD3", 0},   {"/AD4", 0},
    {"/AD5", 0},   {"/AD6", 0},  {"/AD7", 0},   {"/AD8", 0},  {"/AD9", 0},   {"/DIN", 0},
    {"/S_EN", 0},  {"/S_WR", 0}, {"/S_OUT", 0}, {"/D_WR", 0}, {"/D_RAS", 0}, {"/D_CAS", 0},
    {"/D_OUT", 0}, {"/R_SL", 0}, {"/R_SH", 0},  {"/R_D0", 0}, {"/R_D1", 0},  {"/R_D2", 0},
    {"/R_D3", 0},  {"/R_D4", 0}, {"/R_D5", 0},  {"/R_D6", 0}, {"/R_D7", 0},
};

const BoardSim::PartDef MEMORY_PARTS[] = {
    {"U10", "2102", "Test", true},
    {"U11", "4116", "Test", true},
    {"U12", "ROM", "Test", true},
};

const BoardSim::PinDef MEMORY_PINS[] = {
    // 0: the 2102 - ten address pins, data in, enable, write, data out
    {AD0, 8},
    {AD0 + 1, 4},
    {AD0 + 2, 5},
    {AD0 + 3, 6},
    {AD0 + 4, 7},
    {AD0 + 5, 2},
    {AD0 + 6, 1},
    {AD0 + 7, 16},
    {AD0 + 8, 15},
    {AD9, 14},
    {M_DIN, 11},
    {S_ENABLE, 13},
    {S_WRITE, 3},
    {S_OUT, 12},
    // 14: the 4116 - seven address pins, data in, write, RAS, CAS, data out
    {AD0, 5},
    {AD0 + 1, 7},
    {AD0 + 2, 6},
    {AD0 + 3, 12},
    {AD0 + 4, 11},
    {AD0 + 5, 10},
    {AD0 + 6, 13},
    {M_DIN, 2},
    {D_WRITE, 3},
    {D_RAS, 4},
    {D_CAS, 15},
    {D_OUT, 14},
    // 26: the ROM - four address pins, two selects, eight data pins
    {AD0, 8},
    {AD0 + 1, 7},
    {AD0 + 2, 6},
    {AD0 + 3, 5},
    {R_SELECT_LOW, 20},
    {R_SELECT_HIGH, 21},
    {R_D0, 9},
    {R_D0 + 1, 10},
    {R_D0 + 2, 11},
    {R_D0 + 3, 13},
    {R_D0 + 4, 14},
    {R_D0 + 5, 15},
    {R_D0 + 6, 16},
    {R_D7, 17},
};

const BoardSim::ElementDef MEMORY_ELEMENTS[] = {
    {Kind::RAM1, 0, 0, 0, 0, 14},
    {Kind::DRAM, 0, 0, 1, 14, 12},
    {Kind::ROM, 2, 4 | (2 << 4), 2, 26, 14},  // the second select is active high
};

const BoardSim::BoardDef MEMORY_DEF = {
    MEMORY_NETS,
    MEMORY_NET_COUNT,
    MEMORY_PARTS,
    sizeof(MEMORY_PARTS) / sizeof(MEMORY_PARTS[0]),
    MEMORY_PINS,
    MEMORY_ELEMENTS,
    sizeof(MEMORY_ELEMENTS) / sizeof(MEMORY_ELEMENTS[0]),
    nullptr,
    0,
    nullptr,
    0,
    nullptr,
    0,
};

const uint8_t ROM_IMAGE[16] = {0x00, 0xFF, 0x55, 0xAA, 0x01, 0x02, 0x04, 0x08,
                               0x10, 0x20, 0x40, 0x80, 0xC3, 0x3C, 0x7E, 0x81};

struct MemoryBench : NetBench<MEMORY_NET_COUNT> {
  MemoryBench() : NetBench<MEMORY_NET_COUNT>(MEMORY_DEF) {
    // Everything idle: strobes and enables at their inactive level.
    set(S_ENABLE, L1);
    set(S_WRITE, L1);
    set(D_WRITE, L1);
    set(D_RAS, L1);
    set(D_CAS, L1);
    set(R_SELECT_LOW, L1);
    set(R_SELECT_HIGH, L0);
  }
  void address(uint16_t value) {
    for (uint8_t i = 0; i < 10; i++) {
      set((uint16_t)(AD0 + i), ((value >> i) & 1) ? L1 : L0);
    }
  }

  // The 2102, as the video circuit uses it.
  void staticWrite(uint16_t cell, uint8_t bit) {
    address(cell);
    set(M_DIN, bit ? L1 : L0);
    set(S_ENABLE, L0);
    set(S_WRITE, L0);
    set(S_WRITE, L1);
    set(S_ENABLE, L1);
  }
  Level staticRead(uint16_t cell) {
    address(cell);
    set(S_ENABLE, L0);
    const Level value = at(S_OUT);
    set(S_ENABLE, L1);
    return value;
  }

  // The 4116: row with RAS, column with CAS. `late` asserts the write line
  // after CAS instead of before it.
  void dynamicWrite(uint8_t row, uint8_t column, uint8_t bit, bool late = false) {
    address(row);
    set(D_RAS, L0);
    address(column);
    set(M_DIN, bit ? L1 : L0);
    if (!late) {
      set(D_WRITE, L0);
    }
    set(D_CAS, L0);
    if (late) {
      set(D_WRITE, L0);
    }
    set(D_WRITE, L1);
    set(D_CAS, L1);
    set(D_RAS, L1);
  }
  Level dynamicRead(uint8_t row, uint8_t column) {
    address(row);
    set(D_RAS, L0);
    address(column);
    set(D_CAS, L0);
    const Level value = at(D_OUT);
    set(D_CAS, L1);
    set(D_RAS, L1);
    return value;
  }

  uint8_t romData() const {
    uint8_t value = 0;
    for (uint8_t i = 0; i < 8; i++) {
      value = (uint8_t)(value | ((at((uint16_t)(R_D0 + i)) == L1 ? 1 : 0) << i));
    }
    return value;
  }
};

}  // namespace

void test_a_static_ram_keeps_every_cell_apart() {
  MemoryBench bench;
  for (uint16_t cell = 0; cell < 1024; cell++) {
    bench.staticWrite(cell, CellPattern::bitOf(cell));
  }
  for (uint16_t cell = 0; cell < 1024; cell++) {
    TEST_ASSERT_EQUAL(CellPattern::bitOf(cell) ? L1 : L0, bench.staticRead(cell));
  }
}

void test_a_dynamic_ram_keeps_every_cell_apart() {
  MemoryBench bench;
  for (uint16_t cell = 0; cell < 16384; cell++) {
    bench.dynamicWrite((uint8_t)(cell >> 7), (uint8_t)(cell & 0x7F), CellPattern::bitOf(cell));
  }
  for (uint16_t cell = 0; cell < 16384; cell++) {
    TEST_ASSERT_EQUAL(CellPattern::bitOf(cell) ? L1 : L0,
                      bench.dynamicRead((uint8_t)(cell >> 7), (uint8_t)(cell & 0x7F)));
  }
}

void test_a_rom_answers_when_every_select_is_at_its_level() {
  MemoryBench bench;
  bench.board.setRom(bench.board.part("U12"), ROM_IMAGE, sizeof(ROM_IMAGE));
  bench.address(2);
  TEST_ASSERT_EQUAL(LZ, bench.at(R_D0));  // not selected
  bench.set(R_SELECT_LOW, L0);
  TEST_ASSERT_EQUAL(LZ, bench.at(R_D0));  // one of two is not enough
  bench.set(R_SELECT_HIGH, L1);
  for (uint8_t address = 0; address < 16; address++) {
    bench.address(address);
    TEST_ASSERT_EQUAL_HEX8(ROM_IMAGE[address], bench.romData());
  }
  bench.set(R_SELECT_LOW, L1);
  TEST_ASSERT_EQUAL(LZ, bench.at(R_D7));
}

void test_an_empty_rom_socket_drives_nothing() {
  MemoryBench bench;
  bench.set(R_SELECT_LOW, L0);
  bench.set(R_SELECT_HIGH, L1);
  for (uint8_t i = 0; i < 8; i++) {
    TEST_ASSERT_EQUAL(LZ, bench.at((uint16_t)(R_D0 + i)));
  }
}

void test_a_fault_on_a_memory_pin() {
  MemoryBench bench;
  bench.board.setRom(bench.board.part("U12"), ROM_IMAGE, sizeof(ROM_IMAGE));
  bench.set(R_SELECT_LOW, L0);
  bench.set(R_SELECT_HIGH, L1);
  bench.address(1);                                                        // 0xFF
  bench.board.faultPin(bench.board.part("U12"), 13, PinFault::STUCK_LOW);  // D3
  TEST_ASSERT_EQUAL_HEX8(0xF7, bench.romData());
  bench.board.clearFaults();
  // An address pin of the 4116 that sees low: the cells with that bit set
  // fall onto the ones without it.
  bench.dynamicWrite(0, 0, 1);
  bench.board.faultPin(bench.board.part("U11"), 5, PinFault::STUCK_LOW);  // A0
  bench.dynamicWrite(1, 0, 0);                                            // lands on row 0
  bench.board.clearFaults();
  TEST_ASSERT_EQUAL(L0, bench.dynamicRead(0, 0));
}

// ---------------------------------------------------------------------------
// Time: an oscillator, a counter behind it, a delay line, a transceiver
// ---------------------------------------------------------------------------

namespace {

enum TimeNet : uint16_t {
  T_NONE,
  T_OSC,  // the oscillator's output, into the counter's first clock
  T_Q0,   // the counter's Q0, wired back into its second clock
  T_Q3,   // a tenth of the oscillator
  T_GND,
  T_LINE_IN,  // the delay line
  T_TAP1,
  T_TAP2,
  T_TAP3,
  T_SEEN1,  // flip-flops that note what the taps looked like when one rose
  T_SEEN2,
  T_HIGH,
  T_SIDE_A,  // a transceiver channel
  T_SIDE_B,
  T_TO_B,  // its enables: low passes A to B, high passes B to A
  T_TO_A,
  TIME_NET_COUNT
};

const BoardSim::NetDef TIME_NETS[TIME_NET_COUNT] = {
    {"", 0},
    {"/OSC", 0},
    {"/Q0", 0},
    {"/Q3", 0},
    {"GND", BoardSim::NET_LOW},
    {"/LINE_IN", 0},
    {"/TAP1", 0},
    {"/TAP2", 0},
    {"/TAP3", 0},
    {"/SEEN1", 0},
    {"/SEEN2", 0},
    {"+5V", BoardSim::NET_HIGH},
    {"/SIDE_A", 0},
    {"/SIDE_B", 0},
    {"/TO_B", 0},
    {"/TO_A", 0},
};

const BoardSim::PartDef TIME_PARTS[] = {
    {"U20", "4049B", "Test", true},   {"U21", "74LS90", "Test", true},
    {"U22", "DELAY", "Test", true},   {"U23", "74LS74", "Test", true},
    {"U24", "74LS243", "Test", true},
};

const BoardSim::PinDef TIME_PINS[] = {
    // 0: the oscillator
    {T_OSC, 12},
    // 1: the 7490 - cp0, cp1, r0a, r0b, r9a, r9b, q0, q1, q2, q3
    {T_OSC, 14},
    {T_Q0, 1},
    {T_GND, 2},
    {T_GND, 3},
    {T_GND, 6},
    {T_GND, 7},
    {T_Q0, 12},
    {T_NONE, 9},
    {T_NONE, 8},
    {T_Q3, 11},
    // 11: the delay line - in, three taps
    {T_LINE_IN, 1},
    {T_TAP1, 12},
    {T_TAP2, 4},
    {T_TAP3, 6},
    // 15: a flip-flop clocked by tap 2 that takes tap 1; 21: by tap 2, taking tap 3
    {T_TAP1, 2},
    {T_TAP2, 3},
    {T_HIGH, 4},
    {T_HIGH, 1},
    {T_SEEN1, 5},
    {T_NONE, 6},
    {T_TAP3, 12},
    {T_TAP2, 11},
    {T_HIGH, 10},
    {T_HIGH, 13},
    {T_SEEN2, 9},
    {T_NONE, 8},
    // 27: the transceiver - A to B (enable low), B to A (enable high)
    {T_SIDE_A, 3},
    {T_TO_B, 1},
    {T_SIDE_B, 11},
    {T_SIDE_B, 11},
    {T_TO_A, 13},
    {T_SIDE_A, 3},
};

const BoardSim::ElementDef TIME_ELEMENTS[] = {
    {Kind::CLOCK, 0, 0, 0, 0, 1},
    {Kind::DIV_2_5, 0, 0, 1, 1, 10},
    {Kind::DELAY_LINE, 0, 3, 2, 11, 4},
    {Kind::DFF, 0, 0, 3, 15, 6},
    {Kind::DFF, 0, 0, 3, 21, 6},
    {Kind::TRI, 0, 0, 4, 27, 3},
    {Kind::TRI, BoardSim::ENABLE1_HIGH, 0, 4, 30, 3},
};

const BoardSim::BoardDef TIME_DEF = {
    TIME_NETS,
    TIME_NET_COUNT,
    TIME_PARTS,
    sizeof(TIME_PARTS) / sizeof(TIME_PARTS[0]),
    TIME_PINS,
    TIME_ELEMENTS,
    sizeof(TIME_ELEMENTS) / sizeof(TIME_ELEMENTS[0]),
    nullptr,
    0,
    nullptr,
    0,
    nullptr,
    0,
};

struct TimeBench : NetBench<TIME_NET_COUNT> {
  TimeBench() : NetBench<TIME_NET_COUNT>(TIME_DEF) {
    set(T_TO_B, L1);  // the transceiver off both ways
    set(T_TO_A, L0);
  }
};

}  // namespace

void test_an_oscillator_turns_over_when_it_is_told_to() {
  TimeBench bench;
  const int clock = bench.board.clockOf(bench.board.part("U20"));
  TEST_ASSERT_TRUE(clock >= 0);
  TEST_ASSERT_EQUAL(-1, bench.board.clockOf(bench.board.part("U21")));
  const Level before = bench.at(T_OSC);
  TEST_ASSERT_TRUE(before != LZ);
  bench.board.tick(clock);
  TEST_ASSERT_TRUE(bench.at(T_OSC) != before && bench.at(T_OSC) != LZ);
  bench.board.tick(clock);
  TEST_ASSERT_EQUAL(before, bench.at(T_OSC));
}

void test_a_counter_behind_an_oscillator_divides_it() {
  // The 7490 with Q0 into its second clock: Q3 falls once in ten periods of
  // the oscillator, which is twenty ticks. Where it starts is not known.
  TimeBench bench;
  const int clock = bench.board.clockOf(bench.board.part("U20"));
  uint32_t falls = 0;
  Level last = bench.at(T_Q3);
  for (uint32_t tick = 0; tick < 2000; tick++) {
    bench.board.tick(clock);
    const Level now = bench.at(T_Q3);
    falls += (last == L1 && now == L0) ? 1 : 0;
    last = now;
  }
  TEST_ASSERT_EQUAL_UINT32(100, falls);
  TEST_ASSERT_FALSE(bench.board.unstable());
}

void test_the_taps_of_a_delay_line_follow_each_other() {
  // All three taps end where the input is. On the way, tap 2 rises when tap 1
  // has and tap 3 has not: the two flip-flops clocked by tap 2 see just that.
  TimeBench bench;
  bench.set(T_LINE_IN, L0);
  TEST_ASSERT_EQUAL(L0, bench.at(T_TAP1));
  TEST_ASSERT_EQUAL(L0, bench.at(T_TAP3));
  bench.set(T_LINE_IN, L1);
  TEST_ASSERT_EQUAL(L1, bench.at(T_TAP1));
  TEST_ASSERT_EQUAL(L1, bench.at(T_TAP2));
  TEST_ASSERT_EQUAL(L1, bench.at(T_TAP3));
  TEST_ASSERT_EQUAL(L1, bench.at(T_SEEN1));  // tap 1 was already up
  TEST_ASSERT_EQUAL(L0, bench.at(T_SEEN2));  // tap 3 was not yet
}

void test_a_stuck_tap_does_not_hold_the_ones_after_it() {
  TimeBench bench;
  bench.set(T_LINE_IN, L0);
  bench.board.faultPin(bench.board.part("U22"), 12, PinFault::STUCK_LOW);  // tap 1
  bench.set(T_LINE_IN, L1);
  TEST_ASSERT_EQUAL(L0, bench.at(T_TAP1));
  TEST_ASSERT_EQUAL(L1, bench.at(T_TAP2));
  TEST_ASSERT_EQUAL(L1, bench.at(T_TAP3));
}

void test_a_transceiver_passes_each_way_on_its_own_enable() {
  TimeBench bench;
  bench.set(T_SIDE_A, L0);
  TEST_ASSERT_EQUAL(LZ, bench.at(T_SIDE_B));
  bench.set(T_TO_B, L0);  // A to B: enabled by a low
  TEST_ASSERT_EQUAL(L0, bench.at(T_SIDE_B));
  bench.set(T_TO_B, L1);
  bench.set(T_SIDE_A, LZ);
  bench.set(T_SIDE_B, L1);
  TEST_ASSERT_EQUAL(LZ, bench.at(T_SIDE_A));
  bench.set(T_TO_A, L1);  // B to A: enabled by a high
  TEST_ASSERT_EQUAL(L1, bench.at(T_SIDE_A));
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_a_nand_gate);
  RUN_TEST(test_changes_held_back_arrive_as_one);
  RUN_TEST(test_an_input_nothing_drives_reads_high);
  RUN_TEST(test_rails_and_pulls);
  RUN_TEST(test_a_driver_can_pull_up_what_it_does_not_drive);
  RUN_TEST(test_a_tri_state_buffer_drives_only_while_enabled);
  RUN_TEST(test_two_outputs_against_each_other_are_counted_and_read_low);
  RUN_TEST(test_an_open_collector_output_only_pulls_low);
  RUN_TEST(test_a_decoder_pulls_the_chosen_output_low);
  RUN_TEST(test_a_multiplexer_passes_a_or_b);
  RUN_TEST(test_a_flip_flop_takes_d_on_the_rising_edge_only);
  RUN_TEST(test_a_flip_flop_clear_and_preset);
  RUN_TEST(test_a_closed_link_makes_two_nets_one);
  RUN_TEST(test_a_loop_that_cannot_rest_is_reported);
  RUN_TEST(test_a_loop_through_a_flip_flops_preset_and_clear_is_reported);
  RUN_TEST(test_nets_and_parts_are_found_by_name);
  RUN_TEST(test_a_part_the_board_does_not_have_stops_the_model);
  RUN_TEST(test_two_boards_joined_by_a_cable);
  RUN_TEST(test_an_output_stuck_low_or_high);
  RUN_TEST(test_an_open_output_drives_nothing);
  RUN_TEST(test_a_stuck_input_is_what_the_gate_sees);
  RUN_TEST(test_a_net_shorted_to_a_rail);
  RUN_TEST(test_two_nets_bridged);
  RUN_TEST(test_a_part_that_is_not_there);
  RUN_TEST(test_an_oscillator_turns_over_when_it_is_told_to);
  RUN_TEST(test_a_counter_behind_an_oscillator_divides_it);
  RUN_TEST(test_the_taps_of_a_delay_line_follow_each_other);
  RUN_TEST(test_a_stuck_tap_does_not_hold_the_ones_after_it);
  RUN_TEST(test_a_transceiver_passes_each_way_on_its_own_enable);
  RUN_TEST(test_a_static_ram_keeps_every_cell_apart);
  RUN_TEST(test_a_dynamic_ram_keeps_every_cell_apart);
  RUN_TEST(test_a_rom_answers_when_every_select_is_at_its_level);
  RUN_TEST(test_an_empty_rom_socket_drives_nothing);
  RUN_TEST(test_a_fault_on_a_memory_pin);
  return UNITY_END();
}
