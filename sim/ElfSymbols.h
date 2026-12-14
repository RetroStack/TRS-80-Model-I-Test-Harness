#ifndef SIM_ELF_SYMBOLS_H
#define SIM_ELF_SYMBOLS_H

// The addresses of named symbols in an AVR ELF file: the one avr-gcc writes
// next to the image the bench runs. The bench asks it for the heap's
// variables (Bench::findHeap_()). Nothing else of the file is read.

#include <stdint.h>

#include <cstring>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

namespace ElfSymbols {

namespace detail {

inline uint32_t le(const std::vector<uint8_t>& file, size_t at, uint8_t bytes) {
  uint32_t value = 0;
  for (uint8_t i = 0; i < bytes; i++) {
    value |= (uint32_t)file[at + i] << (8 * i);
  }
  return value;
}

}  // namespace detail

// Fills `values` with the value of each symbol of `names` the file has, in
// the same order; a name it does not have is left as it was. False when the
// file cannot be read or is no 32-bit little-endian ELF with a symbol table.
inline bool find(const std::string& path, const std::vector<std::string>& names,
                 std::vector<uint32_t>& values) {
  std::ifstream in(path, std::ios::binary);
  if (!in) {
    return false;
  }
  const std::vector<uint8_t> file((std::istreambuf_iterator<char>(in)),
                                  std::istreambuf_iterator<char>());
  if (file.size() < 52 ||
      memcmp(file.data(),
             "\x7f"
             "ELF",
             4) != 0 ||
      file[4] != 1 || file[5] != 1) {
    return false;
  }
  const uint32_t sections = detail::le(file, 32, 4);
  const uint32_t sectionSize = detail::le(file, 46, 2);
  const uint32_t sectionCount = detail::le(file, 48, 2);
  if (sectionSize < 40 || sections + (uint64_t)sectionSize * sectionCount > file.size()) {
    return false;
  }
  for (uint32_t s = 0; s < sectionCount; s++) {
    const size_t header = sections + (size_t)s * sectionSize;
    if (detail::le(file, header + 4, 4) != 2) {  // SHT_SYMTAB
      continue;
    }
    const uint32_t offset = detail::le(file, header + 16, 4);
    const uint32_t size = detail::le(file, header + 20, 4);
    const uint32_t link = detail::le(file, header + 24, 4);
    if (link >= sectionCount || offset + (uint64_t)size > file.size()) {
      return false;
    }
    const size_t strings = sections + (size_t)link * sectionSize;
    const uint32_t stringsAt = detail::le(file, strings + 16, 4);
    const uint32_t stringsSize = detail::le(file, strings + 20, 4);
    if (stringsAt + (uint64_t)stringsSize > file.size()) {
      return false;
    }
    values.resize(names.size(), 0);
    for (uint32_t at = offset; at + 16 <= offset + size; at += 16) {
      const uint32_t name = detail::le(file, at, 4);
      if (name >= stringsSize) {
        continue;
      }
      const char* text = (const char*)file.data() + stringsAt + name;
      const size_t room = stringsSize - name;
      for (size_t n = 0; n < names.size(); n++) {
        if (names[n].size() < room && memcmp(text, names[n].c_str(), names[n].size() + 1) == 0) {
          values[n] = detail::le(file, at + 4, 4);
        }
      }
    }
    return true;
  }
  return false;
}

}  // namespace ElfSymbols

#endif  // SIM_ELF_SYMBOLS_H
