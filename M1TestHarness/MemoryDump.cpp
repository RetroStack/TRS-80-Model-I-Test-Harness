#include "./MemoryDump.h"

#include <ContentScreen.h>
#include <Model1.h>

#include "./Buttons.h"
#include "./MemoryViewer.h"

MemoryDump dumpMemoryToSerial(uint16_t start, uint32_t end, ContentScreen* bar) {
  MemoryDump result = {0, 0, false};

  for (uint32_t address = start; address < end;) {
    if (menuHeld()) {
      result.stopped = true;
      break;
    }
    if (bar != nullptr && MemoryViewer::dumpPieceStarts(address)) {
      bar->setProgressValue(MemoryViewer::dumpPercent(start, address, end));
    }

    const uint8_t count = MemoryViewer::dumpLineBytes((uint16_t)address, end);
    uint8_t bytes[MemoryViewer::DUMP_BYTES_PER_LINE];
    for (uint8_t i = 0; i < count; i++) {
      bytes[i] = Model1.readMemory((uint16_t)(address + i));
      result.checksum = (uint16_t)(result.checksum + bytes[i]);
    }

    char line[MemoryViewer::DUMP_LINE_SIZE];
    MemoryViewer::formatDumpLine((uint16_t)address, count, bytes, line);
    Serial.println(line);

    address += count;
    result.bytes += count;
  }
  return result;
}
