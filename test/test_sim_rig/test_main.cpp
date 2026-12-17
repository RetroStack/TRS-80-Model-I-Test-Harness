// The simulated bench's parts that need no simavr beside its rules: the
// reader of the firmware image (sim/IntelHex.h), which refuses an image it
// cannot read in full, each for its reason, and the rig (sim/Rig.h) - a
// ROM's contents set to the sums ROM Detection reads, and the Z80 of a
// Model I, whose keyboard scan Target and the bus check listen for.
#include <stdint.h>
#include <stdio.h>
#include <unity.h>

#include <sstream>
#include <string>
#include <vector>

#include "IntelHex.h"
#include "PinMap.h"
#include "Rig.h"
#include "boardsim/SimBus.h"

using BoardSim::Revision;
using SimBench::Rig;
using SimBench::Target;

void setUp() {}
void tearDown() {}

namespace {

// One record of Intel HEX, with its checksum.
std::string record(uint16_t address, uint8_t type, const std::vector<uint8_t>& data) {
  std::vector<uint8_t> bytes = {(uint8_t)data.size(), (uint8_t)(address >> 8), (uint8_t)address,
                                type};
  bytes.insert(bytes.end(), data.begin(), data.end());
  uint8_t sum = 0;
  for (size_t i = 0; i < bytes.size(); i++) {
    sum = (uint8_t)(sum + bytes[i]);
  }
  bytes.push_back((uint8_t)(0x100 - sum));
  std::string text = ":";
  for (size_t i = 0; i < bytes.size(); i++) {
    char pair[3];
    snprintf(pair, sizeof(pair), "%02X", bytes[i]);
    text += pair;
  }
  return text + "\n";
}

const char END_OF_FILE[] = ":00000001FF\n";

// Why the reader refuses an image of this text, or "read" when it reads it.
std::string refusalOf(const std::string& text) {
  std::istringstream file(text);
  std::vector<uint8_t> image;
  uint32_t start = 0;
  std::string why;
  return SimBench::readIntelHex(file, image, start, why) ? "read" : why;
}

// The bytes of an area added in 16 bits, as ROM Detection sums a 4K part.
uint16_t sumOf(const std::vector<uint8_t>& area) {
  uint16_t sum = 0;
  for (size_t i = 0; i < area.size(); i++) {
    sum = (uint16_t)(sum + area[i]);
  }
  return sum;
}

}  // namespace

// Records that continue each other are one block, which begins where the
// first one says, behind an extended linear or segment address; a start
// address, Windows line ends and a blank line change nothing.
void test_an_image_is_read_into_one_block_from_where_it_begins() {
  const std::string text = record(0x0000, 0x04, {0x00, 0x01}) + record(0x0010, 0x00, {1, 2, 3}) +
                           "\n" + record(0x0013, 0x00, {4, 5}) +
                           record(0x0000, 0x05, {0x00, 0x00, 0x00, 0x00}) + END_OF_FILE;
  std::string windows = text;
  for (size_t at = windows.find('\n'); at != std::string::npos; at = windows.find('\n', at + 2)) {
    windows.insert(at, "\r");
  }
  const std::string texts[] = {text, windows};
  for (size_t i = 0; i < 2; i++) {
    std::istringstream file(texts[i]);
    std::vector<uint8_t> image;
    uint32_t start = 0;
    std::string why;
    TEST_ASSERT_TRUE(SimBench::readIntelHex(file, image, start, why));
    TEST_ASSERT_EQUAL_HEX32(0x10010, start);
    const uint8_t expected[] = {1, 2, 3, 4, 5};
    TEST_ASSERT_EQUAL_UINT32(sizeof(expected), image.size());
    TEST_ASSERT_EQUAL_HEX8_ARRAY(expected, image.data(), sizeof(expected));
  }

  std::istringstream segment(record(0x0000, 0x02, {0x10, 0x00}) + record(0x0004, 0x00, {9}) +
                             END_OF_FILE);
  std::vector<uint8_t> image;
  uint32_t start = 0;
  std::string why;
  TEST_ASSERT_TRUE(SimBench::readIntelHex(segment, image, start, why));
  TEST_ASSERT_EQUAL_HEX32(0x10004, start);
  TEST_ASSERT_EQUAL_UINT32(1, image.size());
}

// simavr's own reader stops quietly at a bad line: a truncated image would
// run as far as it went. This one says what is wrong, and where.
void test_an_image_not_read_in_full_is_refused_with_its_reason() {
  const std::string one = record(0x0000, 0x00, {1});
  TEST_ASSERT_EQUAL_STRING("line 3: data after the end-of-file record",
                           refusalOf(one + END_OF_FILE + record(0x0001, 0x00, {2})).c_str());
  TEST_ASSERT_EQUAL_STRING("line 1: not a record", refusalOf("00000001FF\n").c_str());
  TEST_ASSERT_EQUAL_STRING("line 1: not a record", refusalOf(":00000001F\n").c_str());
  TEST_ASSERT_EQUAL_STRING("line 1: not a record", refusalOf(":00000001FF0\n").c_str());
  TEST_ASSERT_EQUAL_STRING("line 1: not hexadecimal", refusalOf(":00000001FG\n").c_str());
  TEST_ASSERT_EQUAL_STRING("line 1: its length does not match its byte count",
                           refusalOf(":02000000AAFF\n").c_str());
  TEST_ASSERT_EQUAL_STRING("line 1: wrong checksum", refusalOf(":00000001FE\n").c_str());
  TEST_ASSERT_EQUAL_STRING(
      "line 2: a gap in the image: it is not one block",
      refusalOf(record(0x0000, 0x00, {1, 2}) + record(0x0003, 0x00, {3}) + END_OF_FILE).c_str());
  TEST_ASSERT_EQUAL_STRING("line 1: a record of a type this reader does not know",
                           refusalOf(record(0x0000, 0x06, {}) + END_OF_FILE).c_str());
  TEST_ASSERT_EQUAL_STRING("line 2: a record of a type this reader does not know",
                           refusalOf(one + record(0x0000, 0x04, {0x01}) + END_OF_FILE).c_str());
  TEST_ASSERT_EQUAL_STRING("no end-of-file record: the image is cut short", refusalOf(one).c_str());
  TEST_ASSERT_EQUAL_STRING("no data in it", refusalOf(END_OF_FILE).c_str());

  std::vector<uint8_t> image;
  uint32_t start = 0;
  std::string why;
  TEST_ASSERT_FALSE(SimBench::readIntelHex("no-such-folder/no-such-image.hex", image, start, why));
  TEST_ASSERT_EQUAL_STRING("cannot open it", why.c_str());
}

// sumTo() changes the bytes of a 4K area from its end, each as far toward FF
// (or 00) as it goes, the shorter way round to the sum.
void test_sum_to_changes_an_area_from_its_end_until_it_sums_to_the_target() {
  std::vector<uint8_t> up(0x1000, 0x00);
  TEST_ASSERT_TRUE(Rig::sumTo(up.data(), 0x0300));
  TEST_ASSERT_EQUAL_HEX16(0x0300, sumOf(up));
  TEST_ASSERT_EQUAL_HEX8(0xFF, up[0xFFF]);
  TEST_ASSERT_EQUAL_HEX8(0xFF, up[0xFFE]);
  TEST_ASSERT_EQUAL_HEX8(0xFF, up[0xFFD]);
  TEST_ASSERT_EQUAL_HEX8(0x03, up[0xFFC]);
  TEST_ASSERT_EQUAL_HEX8(0x00, up[0xFFB]);

  // 80 in every byte sums to 0000 in 16 bits; FF00 is 256 below it.
  std::vector<uint8_t> down(0x1000, 0x80);
  TEST_ASSERT_TRUE(Rig::sumTo(down.data(), 0xFF00));
  TEST_ASSERT_EQUAL_HEX16(0xFF00, sumOf(down));
  TEST_ASSERT_EQUAL_HEX8(0x00, down[0xFFF]);
  TEST_ASSERT_EQUAL_HEX8(0x00, down[0xFFE]);
  TEST_ASSERT_EQUAL_HEX8(0x80, down[0xFFD]);
}

void test_sum_to_refuses_a_sum_the_area_cannot_reach() {
  std::vector<uint8_t> full(0x1000, 0xFF);  // F000: no byte can go up
  TEST_ASSERT_FALSE(Rig::sumTo(full.data(), 0xF001));
}

// The "rom sums" step: the three 4K areas of a Rev G's ROMs, read through
// the edge connector and added up as ROM Detection adds them, are the sums
// asked for - those of Level II 1.3 here. The same on the Japanese board,
// whose ROMs are in other sockets (Z42, Z43). The older boards hold 8K.
void test_rom_sums_are_what_the_roms_read_through_the_connector_add_up_to() {
  const Revision boards[] = {Revision::G, Revision::JAP20};
  for (uint8_t b = 0; b < 2; b++) {
    Rig rig(Target::MODEL_I, boards[b]);
    TEST_ASSERT_TRUE(rig.setRomSums(0xB078, 0xDA45, 0x4006));
    BoardSim::SimBus bus(rig.board, rig.cable, rig.connector);
    bus.begin();
    bus.releaseSharedLines();
    TEST_ASSERT_TRUE(bus.takeBus());
    const uint16_t expected[] = {0xB078, 0xDA45, 0x4006};
    for (uint8_t part = 0; part < 3; part++) {
      std::vector<uint8_t> area(0x1000);
      for (uint16_t i = 0; i < 0x1000; i++) {
        area[i] = bus.readMemory((uint16_t)(part * 0x1000 + i));
      }
      TEST_ASSERT_EQUAL_HEX16(expected[part], sumOf(area));
    }
    bus.releaseBus();
  }

  Rig revD(Target::MODEL_I, Revision::D);
  TEST_ASSERT_FALSE(revD.setRomSums(0xB078, 0xDA45, 0x4006));
}

// The Japanese board's keyboard is the ALPS keyboard on the Tandy-to-TEC
// adapter, on CN1: a key reads at its row through the edge connector.
void test_the_japanese_board_has_its_keyboard_on_the_adapter() {
  Rig rig(Target::MODEL_I, Revision::JAP20);
  TEST_ASSERT_TRUE(rig.keyboard != SimBench::NO_BOARD);
  BoardSim::SimBus bus(rig.board, rig.cable, rig.connector);
  bus.begin();
  bus.releaseSharedLines();
  TEST_ASSERT_TRUE(bus.takeBus());
  TEST_ASSERT_EQUAL_HEX8(0x00, bus.readMemory(0x3801));
  rig.board.setLink(rig.board.partByValue("A", rig.keyboard), 0, true);
  TEST_ASSERT_EQUAL_HEX8(0x02, bus.readMemory(0x3801));
  bus.releaseBus();
}

// The Z80 of a Model I at the ROM's prompt, as the edge connector shows it:
// a loop of 55 T-states shaped like the ROM's keyboard routine, which reads
// one row of the keyboard - 3800 with the row's bit set - in each pass, RD*
// low for two T-states. Target and the bus check listen for those reads
// before they take the bus.
void test_the_z80_on_the_board_reads_a_row_of_the_keyboard_every_55_t_states() {
  Rig rig(Target::MODEL_I, Revision::G);
  TEST_ASSERT_TRUE(rig.startZ80OnBoard());
  TEST_ASSERT_TRUE(rig.z80OnBoard());
  TEST_ASSERT_FALSE(rig.z80OnBoardStill());
  const uint16_t rd =
      rig.board.connectorNet(rig.cable, rig.connector, SimBench::busLine("RD*")->connectorPin);
  uint16_t address[16];
  for (uint8_t bit = 0; bit < 16; bit++) {
    address[bit] =
        rig.board.connectorNet(rig.cable, rig.connector, SimBench::addressLine(bit).connectorPin);
  }

  // Each read the connector shows: its address, when RD* fell and how long
  // it stayed low, in half T-states.
  std::vector<uint16_t> at;
  std::vector<uint32_t> fell;
  std::vector<uint32_t> low;
  uint32_t now = 0;
  uint32_t fellAt = 0;
  bool wasLow = false;
  uint16_t readAt = 0;
  for (uint32_t event = 0; event < 4000; event++) {
    const uint8_t wait = rig.turnZ80OnBoard();
    const bool isLow = rig.board.level(rd) == BoardSim::L0;
    if (isLow && !wasLow) {
      fellAt = now;
      readAt = 0;
      for (uint8_t bit = 0; bit < 16; bit++) {
        if (rig.board.level(address[bit]) == BoardSim::L1) {
          readAt = (uint16_t)(readAt | (1u << bit));
        }
      }
    } else if (!isLow && wasLow && readAt >= 0x3800 && readAt <= 0x3BFF) {
      at.push_back(readAt);
      fell.push_back(fellAt);
      low.push_back(now - fellAt);
    }
    wasLow = isLow;
    now += wait;
  }

  TEST_ASSERT_TRUE(at.size() >= 16);
  for (size_t i = 0; i < at.size(); i++) {
    TEST_ASSERT_EQUAL_HEX16(0x3800 | (1u << (i % 8)), at[i]);
    TEST_ASSERT_EQUAL_UINT32(4, low[i]);
    if (i > 0) {
      TEST_ASSERT_EQUAL_UINT32(110, fell[i] - fell[i - 1]);
    }
  }
}

// The RS-232 card in the interface's J10 (Rs232Card.h), through the Model
// I's connector as an IN cycle sees it, with the lines pulled low and then
// high as Rs232Check::readPort() reads a port: E8 drives D7-D4 and D0, EA
// D7-D3, EB all eight; E9, EC-EF and every other port nothing, and an OUT
// cycle or a memory read at E8 nothing either. The card answers only once
// it is fitted, and only on a target with an interface.
void test_the_rs232_card_answers_in_cycles_at_e8_to_eb() {
  Rig alone(Target::MODEL_I, Revision::G);
  TEST_ASSERT_FALSE(alone.fitRs232Card());

  Rig rig(Target::MODEL_I_WITH_EI, Revision::G);
  BoardSim::SimBus bus(rig.board, rig.cable, rig.connector);
  bus.begin();
  bus.releaseSharedLines();
  TEST_ASSERT_TRUE(bus.takeBus());
  // One IN cycle, the card told of each pin the Mega sets, as Bench.h does;
  // what the data lines read with the pull-ups of `pulled`.
  struct Cycle {
    Rig& rig;
    BoardSim::SimBus& bus;
    uint8_t in(uint8_t port, uint8_t pulled, BoardSim::BusLine strobe = BoardSim::BusLine::IN) {
      bus.pull(pulled);
      bus.writeAddressBus(port);
      rig.rs232.update(rig.board);
      bus.writeLine(strobe, false);
      rig.rs232.update(rig.board);
      const uint8_t data = bus.readDataBus();
      bus.writeLine(strobe, true);
      rig.rs232.update(rig.board);
      return data;
    }
  } cycle = {rig, bus};
  TEST_ASSERT_EQUAL_HEX8(0x00, cycle.in(0xE8, 0x00));  // not fitted yet: nothing drives
  TEST_ASSERT_TRUE(rig.fitRs232Card());

  const uint8_t driven[4] = {0xF1, 0x00, 0xF8, 0xFF};
  const uint8_t value[4] = {0xA1, 0x00, 0x40, 0x55};
  for (uint16_t port = 0; port < 256; port++) {
    const uint8_t low = cycle.in((uint8_t)port, 0x00);
    const uint8_t high = cycle.in((uint8_t)port, 0xFF);
    const uint8_t mask = (uint8_t)~(low ^ high);
    char where[8];
    snprintf(where, sizeof(where), "port %02X", (unsigned)port);
    if (port >= 0xE8 && port <= 0xEB) {
      TEST_ASSERT_EQUAL_HEX8_MESSAGE(driven[port - 0xE8], mask, where);
      TEST_ASSERT_EQUAL_HEX8_MESSAGE(value[port - 0xE8] | (uint8_t)~driven[port - 0xE8], high,
                                     where);
    } else if (port != 0xFF) {  // FF: the Model I's own port
      TEST_ASSERT_EQUAL_HEX8_MESSAGE(0x00, mask, where);
    }
  }
  // An OUT cycle and a memory read at E8 find nothing driven by the card.
  TEST_ASSERT_EQUAL_HEX8(0x00, cycle.in(0xE8, 0x00, BoardSim::BusLine::OUT));
  TEST_ASSERT_EQUAL_HEX8(0xFF, cycle.in(0xE8, 0xFF, BoardSim::BusLine::OUT));
  bus.releaseBus();
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_an_image_is_read_into_one_block_from_where_it_begins);
  RUN_TEST(test_an_image_not_read_in_full_is_refused_with_its_reason);
  RUN_TEST(test_sum_to_changes_an_area_from_its_end_until_it_sums_to_the_target);
  RUN_TEST(test_sum_to_refuses_a_sum_the_area_cannot_reach);
  RUN_TEST(test_rom_sums_are_what_the_roms_read_through_the_connector_add_up_to);
  RUN_TEST(test_the_japanese_board_has_its_keyboard_on_the_adapter);
  RUN_TEST(test_the_z80_on_the_board_reads_a_row_of_the_keyboard_every_55_t_states);
  RUN_TEST(test_the_rs232_card_answers_in_cycles_at_e8_to_eb);
  return UNITY_END();
}
