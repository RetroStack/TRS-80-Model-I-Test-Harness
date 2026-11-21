#include "./globals.h"

#include "./AutoForward.h"

#include "./BusScope.h"
#include "./ScreenFactory.h"

// Store version string in PROGMEM to save RAM
const char GlobalsClass::VERSION[] PROGMEM = "1.1.0";

GlobalsClass Globals;

// See ScreenFactory.h. Written straight to the serial port, in the logger's
// format, because the logger's own formatting needs stack that may not be
// there when an allocation has just failed.
void reportScreenAllocationFailure() {
  Serial.println(F("[ERR ] Out of memory: screen not opened"));
}

// See BusScope.h.
void reportBusRefused(const __FlashStringHelper* who) {
  Globals.logger.errF(F("%S: TEST* already asserted - bus not acquired"), who);
}

// See AutoForward.h. The text names the duration, so the two are tied here.
static_assert(BOOT_AUTO_FORWARD_MS == 5000, "the auto-forward notice says 5 seconds");
const __FlashStringHelper* autoForwardNotice() {
  return F("Auto-forward in 5 seconds");
}

const __FlashStringHelper* powerCycleNotice() {
  return F("Power-cycle Model I after tests");
}

const __FlashStringHelper* busRefusedText() {
  return F("Bus not available - skipped");
}

GlobalsClass::GlobalsClass()
    : _boardRevision(BoardRevision::UNKNOWN),
      _hasLowerCaseMod(false),
      _charGenWritten(CharGen::UNKNOWN),
      _charModeWritten(CharMode::UNKNOWN),
      _dramSizeKB(0),
      _detectedDRAMSizeKB(0) {}

void GlobalsClass::begin() {
  Model1.setLogger(logger);
  M1Shield.setLogger(logger);

  cassette.setLogger(logger);
  keyboard.setLogger(logger);
  rom.setLogger(logger);
  video.setLogger(logger);
}

BoardRevision GlobalsClass::getBoardRevision() const {
  return _boardRevision;
}

void GlobalsClass::setBoardRevision(BoardRevision rev) {
  _boardRevision = rev;
}

const __FlashStringHelper* GlobalsClass::getBoardRevisionString(BoardRevision rev) const {
  switch (rev) {
    case BoardRevision::REV_A:
      return F("Rev A");
    case BoardRevision::REV_D:
      return F("Rev D");
    case BoardRevision::REV_E:
      return F("Rev E");
    case BoardRevision::REV_G:
      return F("Rev G");
    case BoardRevision::REV_TEC_10:
      return F("TEC 10");
    case BoardRevision::REV_TEC_20:
      return F("TEC 20");
    case BoardRevision::REV_TEC_30:
      return F("TEC 30");
    case BoardRevision::REV_TEC_40:
      return F("TEC 40");
    case BoardRevision::REV_TEC_50:
      return F("TEC 50");
    case BoardRevision::UNKNOWN:
    default:
      return F("Unknown");
  }
}

const __FlashStringHelper* GlobalsClass::getBoardRevisionString() const {
  return getBoardRevisionString(_boardRevision);
}

bool GlobalsClass::getHasLowerCaseMod() const {
  return _hasLowerCaseMod;
}

void GlobalsClass::setHasLowerCaseMod(bool hasLowerCase) {
  _hasLowerCaseMod = hasLowerCase;
}

CharGen GlobalsClass::getCharGenWritten() const {
  return _charGenWritten;
}

void GlobalsClass::setCharGenWritten(CharGen charGen) {
  _charGenWritten = charGen;
}

CharMode GlobalsClass::getCharModeWritten() const {
  return _charModeWritten;
}

void GlobalsClass::setCharModeWritten(CharMode charMode) {
  _charModeWritten = charMode;
}

uint16_t GlobalsClass::getDRAMSizeKB() const {
  return _dramSizeKB;
}

void GlobalsClass::setDRAMSizeKB(uint16_t sizeKB) {
  _dramSizeKB = sizeKB;
}

uint16_t GlobalsClass::getDetectedDRAMSizeKB() const {
  return _detectedDRAMSizeKB;
}

void GlobalsClass::setDetectedDRAMSizeKB(uint16_t sizeKB) {
  // Records only the detected size. This used to also write _dramSizeKB when
  // that was still zero, so the setter's name did not describe what it did
  // and the two fields could silently diverge. Callers that want detection to
  // seed the configured size do it explicitly.
  _detectedDRAMSizeKB = sizeKB;
}