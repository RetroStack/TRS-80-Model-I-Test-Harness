# Host tests

Unit tests that run on the development machine, not on the Arduino:

```sh
pio test -e native
```

They cover logic that needs neither the hardware nor the Arduino core: arithmetic, table
lookups, range checks, and the memory-test algorithms run against a model of the Model I's
memory. Each test folder (`test_<topic>/`) builds into its own program.

They are built with `-O1` (`platformio.ini`): the board model below is several times
slower without optimisation, and the whole run takes about three minutes with it where it
took nine. CI builds them with GCC; a Mac builds them with clang, which accepts a few things
GCC does not - a missing `#include <stdio.h>`, for one. If a GCC is installed, put it first
on the path as `gcc` and `g++` for a run before pushing.

CI also builds them against glibc, whose `<limits.h>` and `<stdint.h>` define the widths of
C2x and POSIX as macros - `CHAR_WIDTH`, `INT_WIDTH`, `LONG_BIT` and others - where the Mac's
SDK and avr-libc do not. A constant of such a name compiles here and stops the build on
Linux with "expected unqualified-id before numeric constant": `KeyGeometry::CHAR_WIDTH` did,
until 1.8.0 named the size-1 font's glyphs `GLYPH_WIDTH` and `GLYPH_HEIGHT`.
`scripts/check.sh` rule 24 refuses those names.

`pio test -e native_asan` builds and runs the same tests with AddressSanitizer and
UndefinedBehaviorSanitizer: a read past the end of a table or an overflow stops the test with
a report instead of passing by luck. CI runs both.

## The memory model

`support/Model1Memory.h` models the Model I's memory as the harness sees it while it holds
the bus: read-only ROM, the keyboard, seven-bit video RAM (eight with the lower-case
modification), DRAM of a given size, and what a read returns where nothing answers. Faults
can be injected: a stuck bit over a range, and memory that repeats. Code that is written
against "read a byte, write a byte" runs against this model unchanged.

The model's rules are tested in `test_memory_model/`. The rules that describe the Model I
are also put to the RetroStack emulator:

```sh
TRS80_EMULATOR=/path/to/trs80 python3 scripts/emu_facts.py
```

Without the emulator that script reports a skip and succeeds; it is not part of CI. The
emulator is RetroStack's, <https://github.com/RetroStack/TRS-80-Model-I-Emulator>, and
`cargo build --release` there builds `target/release/trs80`; the script asks its `tool`
command on the presets `base-4k`, `base-16k` and `ei-48k`, and last passed with its 0.3.0
(1.8.0). The emulator is built from the same schematics as the hardware reference, so it
corroborates a rule and does not prove it. One rule cannot be checked there at all: what the
harness reads where nothing answers depends on the shield and the library, not on the
Model I.

## The board model

`support/boardsim/` holds a second, much more detailed model: the main board at the level of
its parts. `boards/` holds every net and every part of the four US main boards (Rev A, D, E
and G), the Japanese board (TEC 20; the reference finds TEC 50's netlist electrically the
same), the keyboard, the Tandy-to-TEC keyboard adapter and the Expansion Interface,
generated from the KiCad netlists in RetroStack's hardware reference. `BoardSim.h` simulates
them at logic level, joined by their connectors: every gate, buffer channel, flip-flop,
counter, memory chip and key, with the nets between them. `ModelIMachine.h` puts them together as the machines the tests use.
Nothing about how the board behaves is written by hand except what a part type does
(`scripts/boardsim/parts.py`). The Z80, the video timing chain and everything analogue are
not simulated; of the floppy controller only its registers and its interrupt request are. The
Japanese board carries the ALPS keyboard on the adapter, since the reference has no netlist
of its own keyboard; of its jumpers the ROM selects (`JP1`-`JP3`) are set as a Level II
machine with ROM socket D at `3000` has them (`scripts/boardsim/parts.py`). No table of parts
is computed for it (the fault dictionary, below).

It exists so that faults can be put where faults are - an output pin stuck, a net shorted, a
chip missing - and the firmware's logic run against the result. What a test then reports
for a given fault is found out, not assumed.

`test_boardsim_reference`, `test_boardsim_japanese` and `test_boardsim_ei` are the models'
own tests: behaviours the reference documents for the real machine (port FF, the video RAM's
rebuilt bit - all eight bits stored on the Japanese board - the keyboard matrix and its
repeats, what answers where, ROM socket D at `3000` and the 4.7k pack on the Japanese
board's data lines, what `TEST*` switches off, the Expansion Interface's 40 Hz timer and how
it is acknowledged), each of which the model has to show without having been told. The firmware's keyboard table is checked there against the
netlists, key by key. Its tables of RAM chips (`RamIcNames.h`) are checked chip by chip in
`test_boardsim_faults` (the main board) and `test_boardsim_ei` (the interface's banks): each
chip is taken out of the model, and the bit it is named for has to be the one that goes
wrong.

Time exists only in the Expansion Interface: its 4 MHz oscillator turns over when a test says
so (`run()`), and its timer counts that. A simulated second costs several real ones in this
build, so the tests that need time take little of it.

The generated files are committed. To write them again, or to check that they are current,
with a clone of the reference at the commit `docs/README.md` names
([CONTRIBUTING.md](../CONTRIBUTING.md#checkouts-outside-this-repository) has the commands):

```sh
TRS80_M1_INFO=/path/to/TRS80_M1_Info python3 -B scripts/boardsim/gen_board.py
TRS80_M1_INFO=/path/to/TRS80_M1_Info sh scripts/check.sh
```

The model knows levels and nothing else: no voltages, no delays, no timing. A net that
nothing drives is "floating", and what an input pin of the Mega reads there is a setting of
the test, because on the real bus it is not known. A loop that never comes to rest - through
gates, or through a flip-flop's own preset and clear - is reported (`Board::unstable()`, and
the part it gave up at). A part the board does not have - `part()`'s -1 for a reference it
does not know - stops the program in any call that takes a part; a test looks parts up
with `test/support/PartLookup.h`, which fails it with the name instead.

## The fault dictionary

`scripts/diagnosis/gen_dictionary.py` puts every fault the board model can hold onto the
model - each pin of each part held low, high or open, each part out of its socket, each strap
and key the other way round, each line of the connector shorted - and runs every probe of
`Probes.h` against it. What fails for which fault becomes the tables the firmware's Diagnosis
eliminates with (`M1TestHarness/dictionaries/`) and `docs/reference/parts-coverage.md`.

```sh
python3 -B scripts/diagnosis/gen_dictionary.py                # write the tables and the document
python3 -B scripts/diagnosis/gen_dictionary.py --full-check   # compute again and compare
```

Four machines are computed: a Rev G with its keyboard, an Expansion Interface alone on the
cable, the two together, and a Rev D with its keyboard, whose table a Rev E is judged by too -
the two boards' models are the same, part for part and net for net. With the check of every
fault at the end, described below, that took about an hour on the 16 threads of the
development computer in 1.8.0 - 3,957 s to write the tables, 3,849 s for `--full-check` -
most of it for the machine of both boards. The weekly workflow runs `--full-check` (`sources`), with
rules 10 and 22 against the hardware reference and the KiCad boards it checks out.

Both generators need clang-format 19.1.7 - the version `scripts/check.sh` names - and refuse
another, before anything has run. The tables carry a hash of what they are computed from (the
`SOURCES` of the script: the probes, the board models, the tools and the formatter they are
written through); `scripts/check.sh` fails when a source has changed since (rule 11), so a
change to one of them - even to a comment - costs this run, and when the tools include a file
the list does not name (rule 30).
The script names the machine and the probes when something does not add up, reports the faults
with which the model does not settle (it does not leave them out), and writes the tables only to
keep them when the check of every fault below has passed. `test_fault_dictionary` checks that the tables hang together and hold a few
things the board model's own tests have established. `test_probes` runs the probes themselves.
`test_two_boards` is about the table of both boards, and shows why it is a table of its own
and not the other two side by side. `test_ledger_tables` holds which table the firmware
judges each board revision and target by (`LedgerTables.h`), and which of them have a map.

After writing the tables the script puts every fault back onto the model and takes it through
the firmware's own elimination (`Diagnosis.h`) with them: the part has to come out as a
suspect, one fault of it has to explain everything that failed, and nobody may be suspected
beside it but the parts no probe can tell from it. `test_diagnosis` holds the rules of the
elimination one by one, and does the same for every 89th fault.

A ledger in a serial log can be computed again: the harness writes what it is computed from
after `Ledger: BEGIN` (`M1TestHarness/LedgerLog.h`), and `scripts/diagnosis/replay.cpp` reads
the last ledger of a log back and writes it from the tables and rules of this tree. The same
lines as the log's mean that the rules say so for that evidence; others, that the tables or
the rules have changed since. `test_ledger_replay` replays ledgers the simulated bench logged,
line for line. A report of 1.6.0 to 1.7.0 has no `Ledger: map` lines in its ledger: the replay
leaves them out there too, and says so. A ledger of a Rev D or E has none either, as its table
has no map: the replay writes none, and has nothing to say about it.

```sh
c++ -std=gnu++11 -I M1TestHarness -I test/support scripts/diagnosis/replay.cpp -o replay
./replay serial.log
```

It first says what wrote the log, what replays it and which ledger it takes (1.8.0):
`replay: log: firmware 1.7.0 build 0c36106; this tree: 1.8.0` - the last firmware and build
the log names before the ledger, in the boot's first two lines or the report's `firmware=`
line, and the version in `M1TestHarness/globals.cpp`, read as the tool runs (build it again
after a checkout) - and `replay: the last ledger with evidence lines, Ledger: BEGIN at line
1234`. A warning follows where the log goes on in a way that ledger does not answer for: a
later ledger cut off before its `END`, or `Ledger: cleared` or `Ledger: empty` after it. On a
difference the first pair of lines that differ comes first, with its line in the log, and
then the log's ledger whole. The exit status is 0 for the same lines, 1 for others, 2 for a
log without a ledger with evidence lines or with one garbled in the capture, and 3 for
another firmware's evidence - sets of another width than this tree's, 32 digits up to 1.5.x
- with the tag or commit to build the tool from: `evidence of 128 probes, firmware 1.5.0
(build 2ee422b): build replay from tag or commit 2ee422b`. A release's build is its tag
(`v1.8.0`).

## The packed texts

`test_packed_text` takes every text the firmware writes as `TX("...")` from
`test/test_packed_text/texts.h`, which `scripts/texts/gen_texts.py` writes with the packed
texts themselves, and holds each one to what it was written as: unpacked, broken into the
lines of a panel of every width there is, and formatted as a log line as `vsnprintf()`
formats the text. A text added or reworded is in it once the generator has run.

## The panels

The layout tests - the keyboard tester, the oscilloscope and its bar, the video mirror, the
Help page, the board map and the boot logo - take their panels from `support/Panels.h`: the
seven sizes of `config.h`'s displays, and the content area, footer and notification band the
library lays out on each. Those are copied from the pinned library commit, which the header
names; `scripts/check.sh` rule 5 fails when the pin moves, until the copy has been compared
with the new commit. `test_panels` holds the copy to the areas the library draws.

## What these tests cannot see

- **Anything electrical.** The simulated bench ([docs/simulated-bench.md](../docs/simulated-bench.md))
  checks pin sequencing, contention against the board models and the DRAM refresh's gaps,
  in simulated time. Currents, real timing margins and what a display panel shows need a
  real machine, and none of it has been measured on one since 1.1.0
  ([TODO.md](../TODO.md#to-check-on-real-hardware)).
- **16-bit `int`.** On the AVR `int` is 16 bits; on the host it is 32. Arithmetic that
  overflows on the target can pass here. Code under test therefore uses explicitly sized
  types (`uint16_t`, `uint32_t`, ...) wherever a value can exceed 32767, and
  `test_host_env` records the difference so nobody relies on it by accident.
- **The library.** Screens derive from library classes and talk to library singletons. Tests
  only include headers written to be free of both.

## Writing a test

A bug fix starts with a test that fails for the reason the bug exists, then the fix. Code
that is to be tested lives in a header that includes neither `Arduino.h` nor a library
header, so the same file compiles for the AVR and for the host.

Each test is a `void test_...()` function and a `RUN_TEST(test_...)` line in its program's
`main()`. A function without its line compiles and never runs; `scripts/check.sh` (rule 16)
fails on one.

Every program has the same skeleton, in this order (`test_count_of` is the shortest):

```cpp
// What the program holds the code to - the header it tests - and why.
#include <stdint.h>
#include <unity.h>

#include <vector>

#include "CountOf.h"
#include "boardsim/SimBus.h"

using BoardSim::SimBus;

void setUp() {}
void tearDown() {}

namespace {

// The helpers: fakes, tables, assertions.

}  // namespace

void test_a_local_array_is_counted() {
  // ...
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_a_local_array_is_counted);
  return UNITY_END();
}
```

- The system's headers and `unity.h` come first, then the project's, quoted and by name
  (`docs/conventions.md`, 1.8); clang-format sorts them into those blocks.
- `using` declarations stand at file scope, before `setUp()`.
- Every helper - a function, a type, a table - is in the anonymous namespace. A group of
  tests with helpers of their own may open it again just before them: it is the same
  namespace. The tests are not in it, and are not `static`.
- What a class of a test program keeps private starts with an underscore (`_bus`), as in the
  firmware; the board model and the bench end theirs in one (`file_`).
