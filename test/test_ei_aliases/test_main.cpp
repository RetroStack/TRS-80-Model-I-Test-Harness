// The clock's aliases at 37E1-37E3 (EiAliases.h) on a fake interface: a
// latch the clock sets every 25 ms and any read of its group clears. An
// interface that decodes A0 or A1 there, or none at all, does not answer as
// 37E0 does.
#include <stdint.h>
#include <unity.h>

#include "EiAliases.h"

void setUp() {}
void tearDown() {}

namespace {

struct FakeInterface {
  uint32_t now;          // ms
  uint32_t cleared;      // when a read last cleared the latch
  uint8_t bus;           // what a read nobody answers returns: the last value
  uint16_t decodedMask;  // the low address bits the group decodes (0: none)
  bool present;

  FakeInterface() : now(0), cleared(0), bus(0x00), decodedMask(0), present(true) {}

  void pause(uint32_t ms) {
    now += ms;
  }
  uint8_t read(uint16_t address) {
    const bool inGroup = (address & 0xFFF0) == 0x37E0 && (address & 0x000C) == 0;
    if (present && inGroup && (address & decodedMask) == 0) {
      const bool set = now - cleared >= 25;
      cleared = now;
      bus = set ? 0x80 : 0x00;
    }
    return bus;
  }
};

}  // namespace

void test_each_alias_answers_as_37e0_on_a_stock_interface() {
  FakeInterface ei;
  TEST_ASSERT_EQUAL_HEX8(EiAliases::ALL, EiAliases::check(ei));
}

void test_an_interface_that_decodes_a0_answers_only_at_37e2() {
  FakeInterface ei;
  ei.decodedMask = 0x0001;
  TEST_ASSERT_EQUAL_HEX8(0x02, EiAliases::check(ei));
}

void test_a_bus_nobody_drives_never_answers_however_it_floats() {
  FakeInterface absent;
  absent.present = false;
  absent.bus = 0x80;
  TEST_ASSERT_EQUAL_HEX8(0x00, EiAliases::check(absent));
  absent.bus = 0x00;
  TEST_ASSERT_EQUAL_HEX8(0x00, EiAliases::check(absent));
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_each_alias_answers_as_37e0_on_a_stock_interface);
  RUN_TEST(test_an_interface_that_decodes_a0_answers_only_at_37e2);
  RUN_TEST(test_a_bus_nobody_drives_never_answers_however_it_floats);
  return UNITY_END();
}
