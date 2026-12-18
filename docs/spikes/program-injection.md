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

A refinement that the existing sensing makes feasible: `CR1`/`CR2` are the contacts of the
cassette motor relay, and the ROM switches the motor on as it enters its cassette routine
(port `FF` bit 2: the hardware reference's assertion `rom-cason-sets-bit-2`). The harness
reads the relay as Cass. Tests does, with no bus taken
(`CassetteTestSuiteConsole::_relayClosed()`: `CR1` driven LOW, `CR2` an input with its
pull-up), so it could see the ROM start reading and drop the manual confirmation in
step 3. Keep the button as the fallback, since it works regardless of whether a relay and
its contacts behave so on real hardware.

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
| IM0 RST injection via `triggerInterrupt()` | **Dead end.** The library can drive a byte during `INT_ACK*` (`Model1.cpp:689`). The Level II ROM holds no `IM` instruction, so the Z80 stays in **IM 0** from its reset - where it would execute that byte - but at the `READY` prompt interrupts are disabled (`IFF1=0`), so no interrupt is taken there at all. And every RST target is in ROM regardless. (An earlier revision said the ROM runs in IM 1: the emulator, below, finds no `IM` instruction) |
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
  `SYSTEM /` entry behaviour against the target ROM before relying on it. Level II 1.3 does
  it on the emulator (below).

### What the emulator shows

RetroStack's TRS-80 Model I emulator (`trs80` 0.3.0, its built-in Level II 1.3, preset
`base-16k`), run from a scratch folder. Each reply's status line, the screen it echoes and
the CPU's further lines are left out.

**No `IM` instruction, and interrupts off at the prompt.** A search of all of memory for
`IM 0`, `IM 1` and `IM 2` (`ED 46`, `ED 56`, `ED 5E`), and the CPU at `READY`:

```sh
trs80 tool --preset base-16k '{"tool":"trs80_mem","addr":"0x0000","find":"ED 46"}' \
  '{"tool":"trs80_mem","addr":"0x0000","find":"ED 56"}' \
  '{"tool":"trs80_mem","addr":"0x0000","find":"ED 5E"}' '{"tool":"trs80_state","what":["cpu"]}'
```

```text
not found in 0000-FFFF
not found in 0000-FFFF
not found in 0000-FFFF
PC=03E6 SP=7FB5 AF=0193 BC=0100 DE=4015 HL=4036 IX=4015 IY=FFFF I=00 R=21 IM=0 IFF1=0 halted=0
```

`--preset ei-48k` shows `IM=0 IFF1=0` at the prompt as well.

**`SYSTEM` then `/24576` runs code at `6000`.** A routine that writes `X` to `3C00` and
loops (`3E 58 32 00 3C 18 FE`), put at `6000`:

```sh
trs80 tool --preset base-16k '{"tool":"trs80_mem","addr":"0x6000","data":"3E58 32003C 18FE"}' \
  '{"tool":"trs80_key","text":"SYSTEM\n"}' '{"tool":"trs80_key","text":"/24576\n","settle":"none"}' \
  '{"tool":"trs80_run","ms":200}' '{"tool":"trs80_state","what":["cpu"]}' \
  '{"tool":"trs80_mem","addr":"0x3C00","len":1}'
```

```text
PC=6005 SP=4288 AF=5842 BC=02B2 DE=41EE HL=6000 IX=FFFF IY=FFFF I=00 R=21 IM=0 IFF1=0 halted=0
3C00: 58
```

The Z80 loops at `6005` (the `JR` to itself), and `58` - `X` - is at the top left of the
screen.

**`SYSTEM` and a name start the cassette motor.** The ROM waits in its tape read (the
emulator names the routine at `0235` CASRD) with the motor on:

```sh
trs80 tool --preset base-16k '{"tool":"trs80_state","what":["tape"]}' \
  '{"tool":"trs80_key","text":"SYSTEM\n"}' '{"tool":"trs80_key","text":"PROG\n","settle":"none"}' \
  '{"tool":"trs80_run","ms":300}' '{"tool":"trs80_state","what":["tape","cpu"]}'
```

```text
deck0 empty
motor=off unit=deck0
PC=0246 SP=427E AF=FE6C BC=02B2 DE=401D HL=41E8 IX=FFFF IY=FFFF I=00 R=1E IM=0 IFF1=0 halted=0
deck0 empty
motor=on unit=deck0
```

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
- Whether the relay's contacts, read through `CR1`/`CR2`, follow the motor bit on a real
  machine closely enough to replace the button (feasible with the existing sensing, path 1).
- Worst-case SD read latency on representative cards, which sets the buffer size and
  therefore whether this fits the SRAM budget at all.
- Whether `SYSTEM /<address>` behaves identically across the ROM revisions in
  `System_ROMs`.
