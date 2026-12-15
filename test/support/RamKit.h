#ifndef RAM_KIT_H
#define RAM_KIT_H

// The chip the firmware names for a data bit of a bank of memory, read from
// its own tables (RamIcNames.h) as it reads them: for the host tests that put
// a fault on that chip of the board model and look for the bit. Apart from
// ModelIo.h, which the RAM algorithms' own tests include without the tables.

#include <stdint.h>
#include <string.h>

#include "RamIcNames.h"

namespace RamKit {

struct ChipName {
  char text[4];
};

inline ChipName chipOf(const RamIcNames::RamBankInfo* bank, uint8_t bit) {
  RamIcNames::RamBankInfo info;
  memcpy_P(&info, bank, sizeof(info));
  ChipName name;
  memcpy(name.text, info.ics[bit], sizeof(name.text));
  return name;
}

}  // namespace RamKit

#endif  // RAM_KIT_H
