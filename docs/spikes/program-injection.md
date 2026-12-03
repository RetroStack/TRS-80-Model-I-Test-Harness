# Spike: Loading Programs from SD

**Maturity: Spike.** Research with explicit go/no-go gates. Nothing here should be
treated as designed until the gates below are passed on real hardware.

Prerequisite reading: [../constraints.md](../constraints.md), particularly
[the two cassette APIs](../constraints.md#12-the-two-cassette-apis-are-electrically-disjoint).

The library's file and line numbers on this page (`M1Shield.cpp`, `Model1.cpp`) are those of
commit `a2b61ed` (1.4.0), when the spike was written, not of the commit the firmware is built
with now.

## Goal

Put a program from the SD card into the machine and run it. Useful for loading a
known-good diagnostic, for reproducing a customer's failure, and for confirming a repair
with real software rather than synthetic patterns.

Two paths, deliberately sequenced: **cassette replay first**, direct bus write second.
They share a parsing layer.

## What is already available

Nothing needs to be invented for storage or file browsing:

- The shield has an SD slot; `M1Shield::getSDCardSelectPin()` (pin 49) and
  `isSDCardInserted()` exist, and the `SD` library is already linked into the build.
- The library provides `FileBrowser` (a `MenuScreen`-based browser with type dispatch),
  `TextFileViewer`, and `BinaryFileViewer`.
- **The application uses none of it.** There is no SD code in `M1TestHarness/` at all.

What does not exist anywhere: any `.CAS` or `.CMD` parsing, and any bit-level cassette
encoding. `Cassette::play()` is monophonic tone generation for music, not data-accurate
pulse encoding. This is greenfield work, not an incremental step.

## The constraint that shapes everything

**The harness cannot type for the operator.** `Keyboard` is read-only, and the matrix is
not reachable from the edge connector. Both paths therefore end with the operator entering
a command on the real machine. Design the UX around that rather than fighting it.

## Path 1: cassette replay (primary)

The machine loads the program through its own ROM cassette loader, exactly as if a tape
were playing. Nothing about the bus is disturbed.

### Why this path is safer than it first appears

It uses `M1Shield::writeCassetteIn()`, which writes pin A14 directly and **never touches
the bus** (`M1Shield.cpp:599-601`). Consequences:

- **No `TEST*` acquisition**, so the TESTMod takeover flaw does not apply at all.
- **The refresh ISR is not armed**, because it is armed only by `activateTestSignal()`
  (`Model1.cpp:783-787`). So there is no ISR jitter competing with bit timing.
- **The live Z80 refreshes its own DRAM** through normal instruction fetch, so a multi-
  minute load carries no decay risk.

This is the single strongest argument for doing cassette first. Note the trap: the
similarly-named `Cassette::writeRaw()` goes through `Model1.writeIO()` and **does**
require `TEST*` held. It is the wrong API for this job.

### Format

Use `.CAS` - the byte stream the cassette hardware would produce, not sampled audio. It
is the de facto preservation format, so the SD card gains access to a large existing
software archive for free.

Structure, with confidence levels stated honestly:

- **Leader** - a long run of zero bytes so the machine's edge detection settles.
- **Sync byte** `0xA5` - well documented, high confidence.
- **Header** - a SYSTEM-tape marker plus a six-character program name.
- **Data blocks** - length, two-byte load address, payload, checksum.
- **End marker and two-byte transfer address.**

**The transfer address solves vectoring for free.** The ROM loader jumps there itself once
loading completes. This path needs no interrupt tricks and no bus access to start the
program.

Encoding is a 500-baud bit-cell scheme where a one-bit carries twice the transitions of a
zero-bit in an equal-duration cell. **Treat the exact cell duration and pulse counts as
PROGMEM-tunable constants**, so calibration against a real machine is a bring-up task
rather than a rewrite. `Cassette::play()` is a useful shape reference - half-period
toggling with `delayMicroseconds()` - even though it targets the wrong pin and encodes a
fixed tone rather than data.

### Operator flow

1. Pick a `.CAS` file with `FileBrowser`.
2. The harness instructs the operator to type `SYSTEM` and press Enter twice.
3. The operator presses a harness button to confirm the machine is at the prompt.
4. The harness streams leader, sync, header, blocks, and transfer address, showing
   progress and an estimate.
5. The ROM jumps to the transfer address. Nothing further is required.

Expect **tens of seconds to over a minute** at roughly 50-60 bytes per second. Surface
this prominently; it is the entire motivation for wanting path 2.

A possible refinement, worth deferring: `CR1`/`CR2` mirror the real cassette remote motor
lines, so the harness could plausibly detect the ROM entering its cassette routine and
drop the manual confirmation in step 3. Ship the button first, since it works regardless
of whether that behaviour holds on real hardware.

### Go/no-go gates

- **Waveform.** Confirm on a scope that a 0/5 V square wave from A14 reliably trips the
  cassette-in comparator. A14 is not PWM-capable, so `analogWrite` degrades to a threshold
  `digitalWrite` - which *should* suit a zero-crossing comparator, but this is genuinely
  unverified and the `uint8_t value` signature hints the API originally intended analog
  shaping.
- **Timing under SD latency.** 500-baud cells need roughly millisecond-scale accuracy. SD
  block reads can spike into tens of milliseconds on cheap cards or across a cluster
  boundary, and SD shares the SPI bus with the TFT
  ([constraints.md](../constraints.md#7-spi-is-shared-between-the-display-and-the-sd-card)),
  so a screen redraw serialises against a read. **Measure worst-case latency and size the
  streaming buffer from that measurement** - likely 1-4 KB, not a single 512-byte block.
  That is a real claim on what heap and stack share - at least the 4,096 B that
  `scripts/size_check.sh` keeps free of static data
  ([../README.md](../README.md#build-footprint)) - and must be budgeted before committing.

## Path 2: direct bus write (secondary)

Hold `TEST*`, write the payload straight into DRAM with `Model1::writeMemory()`, release
the bus. Far faster than tape, and it works on a machine whose cassette circuit is dead -
which is itself a plausible repair scenario.

### The vectoring problem, and the answer

Getting bytes into RAM is easy. Getting the running Z80 to *execute* them is the hard
part, and an earlier proposal for this design was simply wrong. Candidates, rated:

| Mechanism | Verdict |
| --- | --- |
| **`SYSTEM` then `/<address>`** | **Recommended.** Level II BASIC's `SYSTEM` command accepts `/` followed by an address at the `*?` prompt and jumps to resident code. ROM-native, needs no bus trickery, and costs one keystroke sequence the operator is already typing |
| IM0 RST injection via `triggerInterrupt()` | **Dead end.** The library can drive a byte during `INT_ACK*` (`Model1.cpp:689`), but Level II ROM runs in **IM1**, where the CPU ignores that byte and always vectors to 0x0038 - which is ROM. And every RST target is in ROM regardless |
| IM2 RAM vector table | **Not usable.** Depends on the running program having switched to IM2 and on register `I`, which the harness cannot read non-invasively |
| RAM hook-vector patching | **Possible but fragile.** The 0x4000-0x41FF system region holds RAM vectors, but the specific layout is ROM-version-specific and would need verification against a disassembly. Strictly worse than `SYSTEM /` for more effort |
| Reset-synchronised takeover | **Deferred.** Detect `SYS_RES*` release, grab the bus at a known state, patch, release. Needs an interrupt-latency budget against ROM cold-start timing |
| NMI injection | **Ruled out.** `NMI` is not in the harness pin set, and its vector 0x0066 is in ROM anyway - it would fix neither half of the problem |

So the honest summary: **vectoring is solved, but it costs one manual keystroke sequence**
- the same keyboard limitation that already applies to path 1. Fully unattended,
keyboard-free injection remains unsolved and would need hardware tapping the keyboard
matrix directly, which is a different connector than any currently in scope.

### Go/no-go gates

- **Takeover reliability.** This path inherits the TESTMod flaw in full. It should be
  sequenced *after* the takeover corruption-rate test in
  [../test-catalog.md](../test-catalog.md), so its risk can be quoted as a measured
  per-machine number rather than a generic estimate.
- **Scope.** Restrict to a stock Level II machine at the BASIC prompt, and verify the
  `SYSTEM /` entry behaviour against the target ROM before relying on it.

## Shared parsing layer

Both paths consume the same thing: a sequence of `(address, length, data)` blocks plus an
optional transfer address. `.CMD` (the disk-native load-module format, using tag bytes for
object code, transfer address, and entry name) reduces to the same shape.

```cpp
class TapeImage {
 public:
  virtual bool open(const char* path) = 0;
  virtual bool nextBlock(uint16_t& loadAddr, uint8_t* buf, uint8_t& len) = 0;
  virtual bool hasTransferAddress(uint16_t& addr) = 0;
};
```

`CasParser` and `CmdParser` implement it; the cassette encoder and the DMA writer consume
it. Neither backend needs to know which format produced the blocks.

Exact `.CMD` tag values need the same pre-implementation verification as the `.CAS`
constants. State them as needing a reference capture rather than asserting them from
memory.

## Sequencing

1. SD plumbing - wire up `FileBrowser`, which is needed by both paths and also unlocks
   SD-backed result persistence.
2. `TapeImage` plus `CasParser`.
3. Cassette encoder, gated on the waveform and latency measurements above.
4. `CmdParser`, reusing the same interface.
5. Direct bus write, after the takeover corruption-rate data exists.

## Open questions

- Exact `.CAS` bit-cell timing constants and `.CMD` tag values - verify against a
  reference capture before implementation.
- Whether `CR1`/`CR2` can reliably detect the ROM entering its cassette routine.
- Worst-case SD read latency on representative cards, which sets the buffer size and
  therefore whether this fits the SRAM budget at all.
- Whether `SYSTEM /<address>` behaves identically across the ROM revisions in
  `System_ROMs`.
