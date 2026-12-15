#ifndef SIM_INTEL_HEX_H
#define SIM_INTEL_HEX_H

// The firmware image as the bench reads it: Intel HEX, as avr-objcopy
// writes it, into one block. No simavr here, so the host tests read it too
// (test/test_sim_rig), and refuse each malformed image once.

#include <stdint.h>
#include <stdlib.h>

#include <fstream>
#include <istream>
#include <string>
#include <vector>

namespace SimBench {

// Reads a firmware image in Intel HEX as avr-objcopy writes it, into one
// block that begins at `start`. Every line is checked: its form, its
// checksum, an address that continues the block, and the end-of-file record.
// On failure `why` says what was wrong. simavr's own reader stops quietly at
// the first bad line and keeps only the first block, so a truncated image
// would run as far as it went.
inline bool readIntelHex(std::istream& file, std::vector<uint8_t>& image, uint32_t& start,
                         std::string& why) {
  image.clear();
  start = 0;
  uint32_t base = 0;
  uint32_t next = 0;
  bool ended = false;
  std::string line;
  for (unsigned number = 1; std::getline(file, line); number++) {
    if (!line.empty() && line[line.size() - 1] == '\r') {
      line.erase(line.size() - 1);
    }
    if (line.empty()) {
      continue;
    }
    const std::string where = "line " + std::to_string(number) + ": ";
    if (ended) {
      why = where + "data after the end-of-file record";
      return false;
    }
    if (line[0] != ':' || line.size() < 11 || line.size() % 2 == 0) {
      why = where + "not a record";
      return false;
    }
    std::vector<uint8_t> bytes;
    for (size_t i = 1; i + 1 < line.size(); i += 2) {
      char* end = nullptr;
      const std::string pair = line.substr(i, 2);
      const unsigned long value = strtoul(pair.c_str(), &end, 16);
      if (end != pair.c_str() + 2) {
        why = where + "not hexadecimal";
        return false;
      }
      bytes.push_back((uint8_t)value);
    }
    const uint8_t count = bytes[0];
    if (bytes.size() != (size_t)count + 5) {
      why = where + "its length does not match its byte count";
      return false;
    }
    uint8_t sum = 0;
    for (size_t i = 0; i < bytes.size(); i++) {
      sum = (uint8_t)(sum + bytes[i]);
    }
    if (sum != 0) {
      why = where + "wrong checksum";
      return false;
    }
    const uint16_t offset = (uint16_t)((bytes[1] << 8) | bytes[2]);
    const uint8_t type = bytes[3];
    if (type == 0x00) {
      const uint32_t address = base + offset;
      if (image.empty()) {
        start = address;
      } else if (address != next) {
        why = where + "a gap in the image: it is not one block";
        return false;
      }
      image.insert(image.end(), bytes.begin() + 4, bytes.begin() + 4 + count);
      next = address + count;
    } else if (type == 0x01) {
      ended = true;
    } else if (type == 0x02 && count == 2) {
      base = (uint32_t)((bytes[4] << 8) | bytes[5]) << 4;
    } else if (type == 0x04 && count == 2) {
      base = (uint32_t)((bytes[4] << 8) | bytes[5]) << 16;
    } else if (type == 0x03 || type == 0x05) {
      // a start address: the Mega starts at 0 whatever it says
    } else {
      why = where + "a record of a type this reader does not know";
      return false;
    }
  }
  if (!ended) {
    why = "no end-of-file record: the image is cut short";
    return false;
  }
  if (image.empty()) {
    why = "no data in it";
    return false;
  }
  return true;
}

// The same, from the file at `path`.
inline bool readIntelHex(const char* path, std::vector<uint8_t>& image, uint32_t& start,
                         std::string& why) {
  std::ifstream file(path);
  if (!file) {
    why = "cannot open it";
    return false;
  }
  return readIntelHex(file, image, start, why);
}

}  // namespace SimBench

#endif  // SIM_INTEL_HEX_H
