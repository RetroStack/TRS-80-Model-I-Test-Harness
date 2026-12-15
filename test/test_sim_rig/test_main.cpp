// The simulated bench's reader of the firmware image (sim/IntelHex.h),
// which needs no simavr: it refuses an image it cannot read in full, each
// for its reason.
#include <stdint.h>
#include <stdio.h>
#include <unity.h>

#include <sstream>
#include <string>
#include <vector>

#include "IntelHex.h"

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

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_an_image_is_read_into_one_block_from_where_it_begins);
  RUN_TEST(test_an_image_not_read_in_full_is_refused_with_its_reason);
  return UNITY_END();
}
