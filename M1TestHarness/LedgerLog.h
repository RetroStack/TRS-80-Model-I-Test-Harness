#ifndef LEDGER_LOG_H
#define LEDGER_LOG_H

// The parts ledger as lines of the serial log, a line per call of the
// reader: "Ledger: suspect Z19 4116 explains "DRAM 4000 bit 3" alone=1". The
// firmware's log (Ledger.cpp) and the replay of a log on a PC
// (scripts/diagnosis/replay.cpp) both write them with LineWriter, so that a
// ledger replayed reads as the harness wrote it.
//
// And the evidence behind a ledger, in a line or two after "Ledger: BEGIN":
//
//   Ledger: evidence target=2 board=4 ran=0 picture=0 results=05 areas=05
//           bridges=1 passed=<40 hex digits> failed=<40 hex digits>
//   Ledger: evidence swap pending=1 from=40 with=39 areas=04
//           ran=<40 hex digits> failed=<40 hex digits> cleared=12,41
//   Ledger: bridged D3 D4
//
// (each one line in the log). target is a Target::Kind and board a
// BoardRevision, by number. A set of probes is its Probes::Set::BYTES bytes
// (20, so 40 hex digits, since 1.6.0; 16 before), the first first: probe n
// is bit (n % 8) of byte n / 8. picture is the answer on Test Screens: 0
// none, 1 right, 2 wrong (1.8.0; 0 before, as none). results has bit a set
// when test area a (TestArea) has a result from its last run, areas when it
// has recorded something since the evidence was last forgotten. bridges (1.8.0) counts
// the pairs of lines the last Bus Check found following each other, which
// the bridged line names (BridgedLines.h): said, not judged, and so not
// computed again by a replay. The swap line comes while a swap is being
// judged, or once one has cleared a socket. With these and the tables of the
// same firmware a ledger can be computed again; which probes the target lets
// a test record follows from target.
//
// No Arduino dependency.

#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "./BridgedLines.h"
#include "./Diagnosis.h"
#include "./FlashData.h"
#include "./FlashList.h"
#include "./LedgerRead.h"
#include "./Probes.h"
#include "./SwapCheck.h"
#include "./TextBuilder.h"
#include "./test_types.h"

// A format, or a text, in flash on the Mega and an ordinary string on a PC;
// LEDGER_FS the conversion for a text in flash, which avr-libc writes %S.
// PSTR(), snprintf_P() and vsnprintf_P() come with FlashData.h.
#ifdef __AVR__
#define LEDGER_P(text) PSTR(text)
#define LEDGER_FS "%S"
#define LEDGER_FORMAT(out, size, format, ...) snprintf_P(out, size, PSTR(format), ##__VA_ARGS__)
#define LEDGER_VFORMAT vsnprintf_P
#define LEDGER_PRINTF_LIKE(formatAt, argsAt)
#else
#define LEDGER_P(text) (text)
#define LEDGER_FS "%s"
#define LEDGER_FORMAT(out, size, format, ...) snprintf(out, size, format, ##__VA_ARGS__)
#define LEDGER_VFORMAT vsnprintf
#define LEDGER_PRINTF_LIKE(formatAt, argsAt) __attribute__((format(printf, formatAt, argsAt)))
#endif

namespace Ledger {

enum class Level : uint8_t { INFO, WARN, ERR };

// The longest line: the swap's evidence - 82 characters of its own, two
// sets of probes in hexadecimal, up to CLEARED_MAX sockets of three digits
// and a comma, and the end. It grows with the probes; the library formats a
// line into 255 bytes (ILogger.h).
const uint8_t LINE_SIZE = 83 + 4 * Probes::Set::BYTES + 4 * SwapCheck::CLEARED_MAX;
static_assert(LINE_SIZE <= 255, "the library cuts a longer line off");

// ---------------------------------------------------------------------------
// Names, in flash. Lists, not switches: a switch that only returns addresses
// becomes a table of its own, in RAM (Texts.cpp).
// ---------------------------------------------------------------------------

// By PartState; NOT_REACHED, and anything beyond, is "OUT OF REACH".
inline const char* stateNameOf(Diagnosis::PartState state) {
  static constexpr char NAMES[] PROGMEM =
      "SUSPECT\0"
      "UNDECIDED\0"
      "NOT TESTED\0"
      "PARTLY TESTED\0"
      "TESTED GOOD\0"
      "SEEN WORKING\0"
      "BY EYE\0"
      "OUT OF REACH\0";
  static_assert((uint8_t)Diagnosis::PartState::NOT_REACHED == 7 &&
                    FlashList::entries(NAMES) == (uint8_t)Diagnosis::PartState::COUNT,
                "the names are in the order of Diagnosis::PartState");
  const uint8_t row = (uint8_t)state < (uint8_t)Diagnosis::PartState::COUNT
                          ? (uint8_t)state
                          : (uint8_t)Diagnosis::PartState::NOT_REACHED;
  return FlashList::nth(NAMES, row);
}

// A test by the area its result is kept under (TestArea): "DRAM Tests".
// Anything beyond is "EI Writes".
inline const char* areaNameOf(uint8_t area) {
  static constexpr char NAMES[] PROGMEM =
      "Bus Check\0"
      "HW Detection\0"
      "DRAM Tests\0"
      "VRAM Tests\0"
      "ROM Detection\0"
      "EI Check\0"
      "EI RAM\0"
      "Keyboard\0"
      "EI Writes\0";
  static_assert((uint8_t)TestArea::EI_WRITES == 8 && LEDGER_AREA_COUNT == 9 &&
                    FlashList::entries(NAMES) == LEDGER_AREA_COUNT,
                "the names are in the order of TestArea");
  return FlashList::nth(NAMES, area < LEDGER_AREA_COUNT ? area : LEDGER_AREA_COUNT - 1);
}

// By Diagnosis::Test: the name of the area its result is kept under
// (SwapCheck::areaOfTest), so that a test is named alike wherever the
// ledger names it. NONE, and anything beyond, is "none".
inline const char* testNameOf(Diagnosis::Test test) {
  static const char NONE[] PROGMEM = "none";
  return test < Diagnosis::Test::NONE ? areaNameOf((uint8_t)SwapCheck::areaOfTest(test)) : NONE;
}

// ---------------------------------------------------------------------------
// The ledger, a line per call
// ---------------------------------------------------------------------------

class LineWriter : public Reader {
 public:
  // Where each line goes, with its level.
  typedef void (*Sink)(Level level, const char* text);

  // `target` and `board`: the names of what is set, in flash, for the line
  // that says there is no table.
  LineWriter(Sink sink, const char* target, const char* board)
      : _sink(sink),
        _target(target),
        _board(board),
        _state(Diagnosis::PartState::SUSPECT),
        _used(0) {}

  void noTable() override {
    _put(Level::WARN,
         LEDGER_P("Ledger: no table of parts for target " LEDGER_FS ", board " LEDGER_FS), _target,
         _board);
  }

  void counts(const uint8_t* byState) override {
    _put(Level::INFO,
         LEDGER_P("Ledger: suspect=%u undecided=%u untested=%u partly=%u good=%u seen=%u eye=%u "
                  "unreached=%u"),
         (unsigned)byState[0], (unsigned)byState[1], (unsigned)byState[2], (unsigned)byState[3],
         (unsigned)byState[4], (unsigned)byState[5], (unsigned)byState[6], (unsigned)byState[7]);
  }

  void nothingAnswers() override {
    _put(Level::WARN,
         LEDGER_P("Ledger: nothing answers - is the Model I on, the connector seated?"));
  }

  void answeredSince() override {
    _put(Level::WARN, LEDGER_P("Ledger: everything failed once and has answered since"));
  }

  void interfaceSilent() override {
    _put(Level::WARN, LEDGER_P("Ledger: the Expansion Interface gives no sign of itself - is it "
                               "there, has it power?"));
  }

  void swapPending(const char* from, const char* with, SwapCheck::Outcome outcome,
                   uint8_t runAgain) override {
    if (outcome == SwapCheck::Outcome::WAITING) {
      _put(Level::INFO, LEDGER_P("Ledger: swapped %s and %s: waiting, run again " LEDGER_FS), from,
           with, areaNameOf(runAgain));
      return;
    }
    // The line that convicts a chip is an error.
    _put(outcome == SwapCheck::Outcome::FOLLOWED ? Level::ERR : Level::WARN,
         LEDGER_P("Ledger: swapped %s and %s: " LEDGER_FS), from, with,
         outcome == SwapCheck::Outcome::FOLLOWED ? LEDGER_P("went with the chip")
         : outcome == SwapCheck::Outcome::STAYED ? LEDGER_P("stayed")
         : outcome == SwapCheck::Outcome::GONE   ? LEDGER_P("gone")
                                                 : LEDGER_P("unclear"));
  }

  void swapOffer(const char* part, const char* with, const char* value, uint8_t, uint8_t) override {
    _put(Level::INFO, LEDGER_P("Ledger: swap %s with %s (%s)"), part, with, value);
  }

  void suspect(const char* part, const char* value, const char* explains, bool alone) override {
    _put(Level::ERR, LEDGER_P("Ledger: suspect %s %s explains \"%s\" alone=%u"), part, value,
         explains, alone ? 1u : 0u);
  }

  void moreSuspects(uint8_t count) override {
    _put(Level::ERR, LEDGER_P("Ledger: and %u more suspects"), (unsigned)count);
  }

  void failure(const char* what, Failure kind) override {
    _put(Level::WARN, LEDGER_P("Ledger: " LEDGER_FS " \"%s\""),
         kind == Failure::COMES_AND_GOES  ? LEDGER_P("comes and goes")
         : kind == Failure::NOT_EXPLAINED ? LEDGER_P("not explained")
                                          : LEDGER_P("failed"),
         what);
  }

  // The test asked for, and - where it does not stand - what the screen
  // offers instead: "Ledger: then DRAM Tests", "Ledger: then nothing".
  void next(Diagnosis::Test test, uint16_t decides, uint8_t then) override {
    _put(Level::INFO, LEDGER_P("Ledger: next " LEDGER_FS " decides=%u"), testNameOf(test),
         (unsigned)decides);
    if (then == SwapCheck::NO_AREA) {
      _put(Level::INFO, LEDGER_P("Ledger: then nothing"));
    } else if (then != NO_SUITE_OFFERED) {
      _put(Level::INFO, LEDGER_P("Ledger: then " LEDGER_FS), areaNameOf(then));
    }
  }

  void stateBegin(Diagnosis::PartState state, uint8_t) override {
    _state = state;
    _used = 0;
  }

  // A state's parts go out a line at a time: a log line is kept short.
  void word(const char* text) override {
    const uint8_t length = (uint8_t)strlen(text);
    if ((size_t)(_used + length + 2) > sizeof(_line)) {
      _flush();
    }
    if (_used != 0) {
      _line[_used++] = ' ';
    }
    memcpy(&_line[_used], text, length);
    _used = (uint8_t)(_used + length);
  }

  void stateEnd() override {
    _flush();
  }

  // A picture judged wrong on Video > Test Screens: the parts a picture
  // found right would put BY EYE, to look at - after the monitor itself.
  // In lines as a state's parts, after them: "Ledger: picture wrong, look
  // at Q1-2 Z5-6 ...".
  void lookAt(const FaultDictionary::Dictionary& dictionary) {
    _state = Diagnosis::PartState::COUNT;  // _flush()'s mark for these lines
    _used = 0;
    forEachByEyeWord(
        dictionary, [](const char* text, void* writer) { ((LineWriter*)writer)->word(text); },
        this);
    _flush();
  }

 private:
  // A line from a format in flash.
  LEDGER_PRINTF_LIKE(3, 4) void _put(Level level, const char* format, ...) {
    char text[LINE_SIZE];
    va_list args;
    va_start(args, format);
    LEDGER_VFORMAT(text, sizeof(text), format, args);
    va_end(args);
    _sink(level, text);
  }

  void _flush() {
    if (_used == 0) {
      return;
    }
    _line[_used] = '\0';
    if (_state == Diagnosis::PartState::COUNT) {
      _put(Level::WARN, LEDGER_P("Ledger: picture wrong, look at %s"), _line);
    } else if (_state == CLEARED_BY_SWAP) {
      // The suspects a swap the fault went with has cleared, in lines as a
      // state's parts (LedgerRead.h).
      _put(Level::INFO, LEDGER_P("Ledger: cleared by swap %s"), _line);
    } else {
      _put(Level::INFO, LEDGER_P("Ledger: " LEDGER_FS ": %s"), stateNameOf(_state), _line);
    }
    _used = 0;
  }

  Sink _sink;
  const char* _target;
  const char* _board;
  Diagnosis::PartState _state;
  char _line[64];
  uint8_t _used;
};

// ---------------------------------------------------------------------------
// The evidence behind a ledger
// ---------------------------------------------------------------------------

// A set of probes as 2 x Probes::Set::BYTES hexadecimal digits (40), the
// first byte first.
const uint8_t SET_TEXT_SIZE = 2 * Probes::Set::BYTES + 1;

inline void setText(const Probes::Set& set, char* out) {
  for (uint8_t i = 0; i < Probes::Set::BYTES; i++) {
    out = putHex(out, set.bits[i], 2);
  }
  *out = '\0';
}

// "Ledger: evidence target=2 board=4 ran=0 ...", the first line. `bridges`:
// the pairs the last Bus Check found (BridgedLines::pairs()); pictureWrong:
// the picture was judged wrong, which the evidence does not keep.
inline void evidenceLine(char* out, size_t size, uint8_t target, uint8_t board,
                         const Diagnosis::Evidence& evidence, uint16_t results, uint16_t areas,
                         uint8_t bridges, bool pictureWrong) {
  char passed[SET_TEXT_SIZE];
  char failed[SET_TEXT_SIZE];
  setText(evidence.passed, passed);
  setText(evidence.failed, failed);
  LEDGER_FORMAT(out, size,
                "Ledger: evidence target=%u board=%u ran=%u picture=%u results=%02X areas=%02X "
                "bridges=%u passed=%s failed=%s",
                (unsigned)target, (unsigned)board, evidence.machineRan ? 1u : 0u,
                evidence.pictureGood ? 1u
                : pictureWrong       ? 2u
                                     : 0u,
                (unsigned)results, (unsigned)areas, (unsigned)bridges, passed, failed);
}

// "Ledger: bridged D3 D4, A5 WR* +1": the pairs the last Bus Check found
// following each other, the first two by their lines (BridgedLines.h). With
// the evidence: said, not judged. At most BRIDGED_LINE_SIZE with its end.
// Not inlined, as describe(): nothing of it on the frame that writes the
// ledger's BEGIN line.
const uint8_t BRIDGED_LINE_SIZE = sizeof("Ledger: bridged ") - 1 + BridgedLines::TEXT_SIZE;
__attribute__((noinline)) inline void bridgedLine(char* out, uint8_t size,
                                                  const BridgedLines::Record& bridged) {
  static constexpr char PREFIX[] PROGMEM = "Ledger: bridged ";
  TextBuilder text(out, size);
  text.addFlash(PREFIX);
  BridgedLines::describe(bridged, text);
}
static_assert(BRIDGED_LINE_SIZE <= LINE_SIZE, "the bridged line fits a ledger line");

// "Ledger: evidence swap pending=1 ...": false when there is no swap to tell
// of - none is being judged and none has cleared a socket.
inline bool swapLine(char* out, size_t size, const SwapCheck::Swap& swap) {
  if (!swap.pending && swap.clearedCount == 0) {
    return false;
  }
  char ran[SET_TEXT_SIZE];
  char failed[SET_TEXT_SIZE];
  setText(swap.ranBefore, ran);
  setText(swap.failedBefore, failed);
  // Three digits and a comma a socket, the last comma's place the end: no
  // more, so that GCC's bound on the line is the one LINE_SIZE is made for.
  char cleared[4 * SwapCheck::CLEARED_MAX] = "-";
  size_t used = 0;
  for (uint8_t i = 0; i < swap.clearedCount && i < SwapCheck::CLEARED_MAX; i++) {
    if (i != 0) {
      cleared[used++] = ',';
    }
    used += (size_t)LEDGER_FORMAT(&cleared[used], sizeof(cleared) - used, "%u",
                                  (unsigned)swap.cleared[i]);
  }
  LEDGER_FORMAT(out, size,
                "Ledger: evidence swap pending=%u from=%u with=%u areas=%02X ran=%s failed=%s "
                "cleared=%s",
                swap.pending ? 1u : 0u, (unsigned)swap.from, (unsigned)swap.with,
                (unsigned)swap.areasFailedBefore, ran, failed, cleared);
  return true;
}

}  // namespace Ledger

#endif  // LEDGER_LOG_H
