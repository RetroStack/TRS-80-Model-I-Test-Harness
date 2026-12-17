// EI Writes (EiWrites.h) on a model of the interface's latches that can be
// given faults: what each fault does to the result, that the controller's
// registers are left alone unless the status says no drive is ready, that
// the printer port is written only with the plug, that the motor timer is
// not started again once it is being timed, and that nothing is ever
// written that EiWriteList.h does not list.
#include <stdint.h>
#include <string.h>
#include <unity.h>

#include <vector>

#include "EiChecks.h"
#include "EiWriteList.h"
#include "EiWrites.h"
#include "memory_map.h"

void setUp() {}
void tearDown() {}

namespace {

struct Write {
  uint16_t address;
  uint8_t value;
};

// The latches as EiWrites.h describes them: Z47 and the one-shot Z33B that
// holds it out of reset for 2.97 s after each write to 37E0, READY from
// Z46A, the controller's three registers and its status, the printer latch
// and, with the plug, the port's status lines.
struct FakeEi {
  // Faults.
  bool readyStuck = false;     // Z46A's output low: READY whatever is selected
  uint8_t latchStuck = 0;      // Z47 outputs that never go high
  bool oneShotDead = false;    // Z33B's Q never high: Z47 held in reset
  bool oneShotStuck = false;   // and never low again
  uint8_t dataStuck = 0;       // data bits of the registers stuck low (Z50, Z51)
  bool sectorIsTrack = false;  // A0 lost: 37EE is 37ED
  bool leakToLatch = false;    // A2 and A3 lost: 37ED-37EF clock Z47 too
  bool noController = false;   // nothing drives a read of 37EC-37EF
  bool plug = false;           // the printer loopback plug

  uint8_t latch = 0;
  uint32_t oneShotUntil = 0;
  uint8_t track = 0x37;
  uint8_t sector = 0xFF;  // as it came up
  uint8_t data = 0x00;
  bool busy = true;
  uint8_t printer = 0;
  uint8_t pulled = 0xFF;
  uint32_t now = 0;
  std::vector<Write> writes;

  uint32_t millis() const {
    return now;
  }
  void pause(uint32_t ms) {
    now += ms;
  }
  void pull(uint8_t value) {
    pulled = value;
  }

  bool oneShot() const {
    return oneShotStuck || (!oneShotDead && now < oneShotUntil);
  }
  uint8_t drives() const {
    return oneShot() ? latch : 0;
  }
  bool readyLine() const {
    return readyStuck || drives() != 0;
  }

  void write(uint16_t address, uint8_t value) {
    writes.push_back(Write{address, value});
    if (address == 0x37E0 || (leakToLatch && address >= 0x37ED && address <= 0x37EF)) {
      oneShotUntil = now + 2970;  // the falling edge triggers, the rising one clocks
      latch = (uint8_t)(value & 0x0F & ~latchStuck);
    }
    if (address == 0x37EC) {
      busy = false;  // Force Interrupt, the only command written
    } else if (address == 0x37ED || (sectorIsTrack && address == 0x37EE)) {
      track = (uint8_t)(value & ~dataStuck);
    } else if (address == 0x37EE) {
      sector = (uint8_t)(value & ~dataStuck);
    } else if (address == 0x37EF) {
      data = (uint8_t)(value & ~dataStuck);
    } else if (address == 0x37E8) {
      printer = (uint8_t)(value & 0x0F);
    }
  }

  uint8_t read(uint16_t address) const {
    if (address >= 0x37EC && address <= 0x37EF && noController) {
      return pulled;
    }
    if (address == 0x37EC) {
      return (uint8_t)((readyLine() ? 0x00 : 0x80) | (busy ? 0x01 : 0x00));
    }
    if (address == 0x37ED || (sectorIsTrack && address == 0x37EE)) {
      return track;
    }
    if (address == 0x37EE) {
      return sector;
    }
    if (address == 0x37EF) {
      return data;
    }
    if (address == 0x37E8) {
      uint8_t lines = 0xF0;  // the port's pull-ups, with nothing on it
      if (plug) {
        lines = 0;
        for (uint8_t bit = 0; bit < 4; bit++) {
          if ((printer >> bit) & 1) {
            lines = (uint8_t)(lines | (0x80 >> bit));
          }
        }
      }
      return (uint8_t)(lines | (pulled & 0x0F));  // Z49 drives D7-D4 only
    }
    return pulled;
  }

  bool wrote(uint16_t first, uint16_t last) const {
    for (size_t i = 0; i < writes.size(); i++) {
      if (writes[i].address >= first && writes[i].address <= last) {
        return true;
      }
    }
    return false;
  }
};

EiWrites::Result runOn(FakeEi& ei, bool plug) {
  EiWrites::Result result;
  memset(&result, 0x5A, sizeof(result));
  EiWrites::run(ei, plug, result);
  // Whatever the fault: nothing written that the list does not have, and
  // the last write to 37E0 is the motor's select - the timer is not started
  // again while it is timed.
  TEST_ASSERT_FALSE(result.unlisted);
  int lastSelect = -1;
  for (size_t i = 0; i < ei.writes.size(); i++) {
    TEST_ASSERT_TRUE(EiWriteList::allowed(ei.writes[i].address, ei.writes[i].value));
    if (ei.writes[i].address == 0x37E0) {
      lastSelect = (int)i;
    }
  }
  TEST_ASSERT_TRUE(lastSelect >= 0);
  TEST_ASSERT_EQUAL_HEX8(0x01, ei.writes[(size_t)lastSelect].value);
  return result;
}

}  // namespace

// A sound interface without the plug: every check passes, the port is never
// written, and the motor timer lets go after its 2.97 s.
void test_a_sound_interface_passes_and_the_printer_port_is_not_written() {
  FakeEi ei;
  const EiWrites::Result result = runOn(ei, false);
  TEST_ASSERT_TRUE(result.statusDriven);
  TEST_ASSERT_FALSE(result.refused);
  TEST_ASSERT_TRUE(result.walked);
  TEST_ASSERT_EQUAL_HEX8(0x00, result.badBits);
  TEST_ASSERT_TRUE(result.apart);
  TEST_ASSERT_TRUE(result.busyClears);
  TEST_ASSERT_TRUE(result.writesApart);
  TEST_ASSERT_EQUAL_HEX8(0x0F, result.drives);
  TEST_ASSERT_TRUE(result.cassetteApart);
  TEST_ASSERT_FALSE(result.printerAsked);
  TEST_ASSERT_FALSE(ei.wrote(0x37E8, 0x37E8));
  TEST_ASSERT_TRUE(result.motorHolds);
  TEST_ASSERT_TRUE(result.motorReleases);
  TEST_ASSERT_TRUE(result.motorMs >= 2900 && result.motorMs <= 3050);
}

// With the plug each latch bit comes back on its status line.
void test_with_the_plug_each_printer_bit_comes_back() {
  FakeEi ei;
  ei.plug = true;
  const EiWrites::Result result = runOn(ei, true);
  TEST_ASSERT_TRUE(result.printerAsked);
  TEST_ASSERT_TRUE(result.printerSeen);
  TEST_ASSERT_EQUAL_HEX8(0x0F, result.printerBits);
  TEST_ASSERT_EQUAL_HEX8(0x00, ei.printer);  // left at 00
}

// The plug said fitted and not there: every read F0, and nothing noted.
void test_a_plug_said_fitted_but_missing_is_not_seen() {
  FakeEi ei;
  const EiWrites::Result result = runOn(ei, true);
  TEST_ASSERT_TRUE(result.printerAsked);
  TEST_ASSERT_FALSE(result.printerSeen);
  TEST_ASSERT_EQUAL_HEX8(0x00, result.printerBits);
}

// READY with no drive selected: the registers are not written at all - a
// write gone astray could start a command on a ready drive.
void test_ready_with_no_drive_selected_leaves_the_registers_alone() {
  FakeEi ei;
  ei.readyStuck = true;
  const EiWrites::Result result = runOn(ei, false);
  TEST_ASSERT_FALSE(result.statusDriven);
  TEST_ASSERT_TRUE(result.refused);
  TEST_ASSERT_FALSE(result.walked);
  TEST_ASSERT_FALSE(ei.wrote(0x37ED, 0x37EF));
  TEST_ASSERT_EQUAL_HEX8(0x00, result.drives);  // READY never goes
}

// Nothing answers at the controller's addresses: nothing to trust, nothing
// written there.
void test_a_controller_that_does_not_answer_is_left_alone() {
  FakeEi ei;
  ei.noController = true;
  const EiWrites::Result result = runOn(ei, false);
  TEST_ASSERT_FALSE(result.statusDriven);
  TEST_ASSERT_TRUE(result.refused);
  TEST_ASSERT_FALSE(ei.wrote(0x37ED, 0x37EF));
}

// One output of Z47 that never goes high: that drive alone fails.
void test_one_dead_latch_output_fails_its_drive_alone() {
  FakeEi ei;
  ei.latchStuck = 0x02;
  const EiWrites::Result result = runOn(ei, false);
  TEST_ASSERT_EQUAL_HEX8(0x0D, result.drives);
  TEST_ASSERT_TRUE(result.cassetteApart);
  TEST_ASSERT_TRUE(result.motorReleases);
}

// The motor timer dead: Z47 is held in reset, no drive comes ready, and
// there is nothing to time.
void test_a_dead_motor_timer_holds_every_drive_off() {
  FakeEi ei;
  ei.oneShotDead = true;
  const EiWrites::Result result = runOn(ei, false);
  TEST_ASSERT_EQUAL_HEX8(0x00, result.drives);
  TEST_ASSERT_FALSE(result.motorHolds);
  TEST_ASSERT_FALSE(result.motorReleases);
}

// The motor timer that never lets go: READY holds, and never goes.
void test_a_motor_timer_that_never_lets_go_fails_the_release() {
  FakeEi ei;
  ei.oneShotStuck = true;
  const EiWrites::Result result = runOn(ei, false);
  TEST_ASSERT_TRUE(result.motorHolds);
  TEST_ASSERT_FALSE(result.motorReleases);
  TEST_ASSERT_EQUAL_UINT16(EiWrites::MOTOR_RELEASES_MS, result.motorMs);
}

// A data bit stuck in Z51's half: the high bits fail, the low ones do not.
void test_a_stuck_data_bit_shows_in_its_half() {
  FakeEi ei;
  ei.dataStuck = 0x40;
  const EiWrites::Result result = runOn(ei, false);
  TEST_ASSERT_EQUAL_HEX8(0x40, result.badBits);
  ei = FakeEi();
  ei.dataStuck = 0x04;
  TEST_ASSERT_EQUAL_HEX8(0x04, runOn(ei, false).badBits);
}

// A0 lost: the sector register is the track register, and the three do not
// hold three values.
void test_registers_that_are_one_are_not_apart() {
  FakeEi ei;
  ei.sectorIsTrack = true;
  TEST_ASSERT_FALSE(runOn(ei, false).apart);
}

// A2 and A3 lost: a write to the registers selects drives too.
void test_writes_that_reach_the_drive_latch_are_not_apart() {
  FakeEi ei;
  ei.leakToLatch = true;
  TEST_ASSERT_FALSE(runOn(ei, false).writesApart);
}

// What the registers held is put back, a sector number above 1F as 01: the
// last write to 37EE is allowed either way.
void test_the_registers_are_put_back_within_the_list() {
  FakeEi ei;
  ei.sector = 0xFF;
  runOn(ei, false);
  uint8_t last = 0xEE;
  for (size_t i = 0; i < ei.writes.size(); i++) {
    if (ei.writes[i].address == 0x37EE) {
      last = ei.writes[i].value;
    }
  }
  TEST_ASSERT_EQUAL_HEX8(EiWrites::SECTOR_RESTORED, last);
  TEST_ASSERT_EQUAL_HEX8(0x37, ei.track);

  ei = FakeEi();
  ei.sector = 0x07;
  runOn(ei, false);
  TEST_ASSERT_EQUAL_HEX8(0x07, ei.sector);
}

// EiWriteList.h writes its addresses as numbers, so that the bench's rule
// (sim/Rules.h) does not take them from the code it checks. The names
// EiWrites.h writes through (memory_map.h) are those numbers, and the list
// allows each register the values EiWrites.h writes there.
void test_the_registers_named_are_the_addresses_the_list_allows() {
  TEST_ASSERT_EQUAL_HEX16(0x37E0, MemoryMap::EI_DRIVE_SELECT);
  TEST_ASSERT_EQUAL_HEX16(0x37E4, MemoryMap::EI_CASSETTE_SELECT);
  TEST_ASSERT_EQUAL_HEX16(0x37E8, MemoryMap::EI_PRINTER);
  TEST_ASSERT_EQUAL_HEX16(0x37EC, MemoryMap::EI_FDC_COMMAND);
  TEST_ASSERT_EQUAL_HEX16(0x37ED, MemoryMap::EI_FDC_TRACK);
  TEST_ASSERT_EQUAL_HEX16(0x37EE, MemoryMap::EI_FDC_SECTOR);
  TEST_ASSERT_EQUAL_HEX16(0x37EF, MemoryMap::EI_FDC_DATA);

  TEST_ASSERT_TRUE(EiWriteList::allowed(EiWrites::DRIVE_SELECT, 0x08));
  TEST_ASSERT_TRUE(EiWriteList::allowed(EiWrites::CASSETTE_SELECT, 0x00));
  TEST_ASSERT_TRUE(EiWriteList::allowed(EiWrites::PRINTER, 0x0F));
  TEST_ASSERT_TRUE(EiWriteList::allowed(EiWrites::COMMAND, EiWrites::FORCE_INTERRUPT));
  TEST_ASSERT_TRUE(EiWriteList::allowed(EiWrites::TRACK, 0xFF));
  TEST_ASSERT_TRUE(EiWriteList::allowed(EiWrites::SECTOR, EiWrites::SECTOR_LIMIT));
  TEST_ASSERT_FALSE(EiWriteList::allowed(EiWrites::SECTOR, EiWrites::SECTOR_LIMIT + 1));
  TEST_ASSERT_TRUE(EiWriteList::allowed(EiWrites::DATA, 0xA5));
  // The status the EI Check reads is the drive select's address, and its
  // mirror at 37F0 is never written.
  TEST_ASSERT_EQUAL_HEX16(EiWrites::DRIVE_SELECT, EiChecks::STATUS);
  TEST_ASSERT_EQUAL_HEX16(0x37F0, EiChecks::STATUS_MIRROR);
  TEST_ASSERT_FALSE(EiWriteList::allowed(EiChecks::STATUS_MIRROR, 0x00));
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_a_sound_interface_passes_and_the_printer_port_is_not_written);
  RUN_TEST(test_with_the_plug_each_printer_bit_comes_back);
  RUN_TEST(test_a_plug_said_fitted_but_missing_is_not_seen);
  RUN_TEST(test_ready_with_no_drive_selected_leaves_the_registers_alone);
  RUN_TEST(test_a_controller_that_does_not_answer_is_left_alone);
  RUN_TEST(test_one_dead_latch_output_fails_its_drive_alone);
  RUN_TEST(test_a_dead_motor_timer_holds_every_drive_off);
  RUN_TEST(test_a_motor_timer_that_never_lets_go_fails_the_release);
  RUN_TEST(test_a_stuck_data_bit_shows_in_its_half);
  RUN_TEST(test_registers_that_are_one_are_not_apart);
  RUN_TEST(test_writes_that_reach_the_drive_latch_are_not_apart);
  RUN_TEST(test_the_registers_are_put_back_within_the_list);
  RUN_TEST(test_the_registers_named_are_the_addresses_the_list_allows);
  return UNITY_END();
}
