# Hardware and Toolchain Constraints

**Maturity: Binding.**

Every entry here is a trap that already exists in the tree or in the hardware. They are
recorded because each one fails *silently* - the build stays green, the screen looks
right, and something else breaks. Read this before designing anything new.

## Table of contents

- [1. The TEST\* bus-takeover flaw](#1-the-test-bus-takeover-flaw)
- [2. DRAM refresh margin is about 20 percent](#2-dram-refresh-margin-is-about-20-percent)
- [3. Pin 10 is OC2A and will silently reprogram refresh](#3-pin-10-is-oc2a-and-will-silently-reprogram-refresh)
- [4. Model1.begin(2) resets the refresh period](#4-model1begin2-resets-the-refresh-period)
- [5. Who refreshes DRAM, and when](#5-who-refreshes-dram-and-when)
- [6. There is no spare hardware UART](#6-there-is-no-spare-hardware-uart)
- [7. SPI is shared between the display and the SD card](#7-spi-is-shared-between-the-display-and-the-sd-card)
- [8. The library PinMapping.md is stale and wrong](#8-the-library-pinmappingmd-is-stale-and-wrong)
- [9. -flto is load-bearing](#9--flto-is-load-bearing)
- [10. "No malloc" is already false](#10-no-malloc-is-already-false)
- [11. New .cpp files must be registered twice](#11-new-cpp-files-must-be-registered-twice)
- [12. The two cassette APIs are electrically disjoint](#12-the-two-cassette-apis-are-electrically-disjoint)
- [13. Things that simply are not reachable](#13-things-that-simply-are-not-reachable)
- [14. Writing 0x37EC issues a floppy command](#14-writing-0x37ec-issues-a-floppy-command---it-is-not-a-register-write)
- [15. Reading 0x37E0 has a side effect](#15-reading-0x37e0-has-a-side-effect)
- [16. readIO() has no settle delay](#16-readio-has-no-settle-delay)
- [17. asmWait() truncates above 255](#17-asmwait-truncates-above-255)
- [18. The harness destroys the target's software state](#18-the-harness-destroys-the-targets-software-state)

## 1. The TEST\* bus-takeover flaw

`TEST*` is the only bus-takeover primitive available. Asserting it floats the Z80 off
the bus and hands address, data, and control to the Arduino.

The Model I has a documented hardware design flaw here, described in the library's
`docs/TESTMod.md`: `TEST*` gates the bus buffers directly and **does not wait for
BUSACK**. The CPU may be mid-instruction when the buffers switch. The library's own
measurement: takeover works in roughly 70-80% of attempts; in the remainder the machine
can corrupt memory or crash.

**Why this dominates the architecture.** A single interactive test is one roll of that
dice, which a human can simply retry. An unattended run of N bus-taking tests is not:
the chance of a clean run is `(1 - p)^N`.

| p | N = 5 | N = 10 | N = 30 |
| --- | --- | --- | --- |
| 0.20 | 33% | 11% | 0.1% |
| 0.30 | 17% | 3% | ~0% |

A crash mid-run also resets the *target machine*, invalidating the assumptions of every
test after it.

**Consequences, which are requirements, not suggestions:**

- The `TESTMod.md` hardware fix (cut the TEST trace to the buffers, jumper BUSACK in its
  place) is a **hard prerequisite for unattended run-all**, not a footnote. The
  orchestrator must know whether it has been applied and say so in its report.
- Any run-all implementation must **persist each result as it completes**, so a crash
  costs at most one result, and must be **resumable**.
- Treat interruption as the expected case, not an error path.

## 2. DRAM refresh margin is about 20 percent

While the harness holds the bus, the CPU is not refreshing DRAM - the harness is, from
`ISR(TIMER2_COMPA_vect)`.

`M1TestHarness.ino:81` sets `OCR2A = 200` deliberately. Per the sizing comment at
`M1TestHarness.ino:65-80`: 128 rows at 201 ticks of 62.5 ns is a **1.61 ms** full sweep,
against a DRAM retention spec of **2 ms**. That is roughly **400 us (20%) of slack**,
traded down from the library default (`CTC_TRIGGER = 89`) which would cost 79% of the
CPU instead of 35%.

**Anything that blocks interrupts for longer than that slack risks silent DRAM
corruption on the target machine** - not on the Arduino, on the machine under test.
Watch for: `noInterrupts()` blocks, long SPI or SD transactions while `TEST*` is held,
and any new ISR that delays Timer 2.

Budget against the ~400 us of slack, never against the raw 2 ms.

## 3. Pin 10 is OC2A and will silently reprogram refresh

Timer 2 output-compare A is Mega pin 10, which is also the blue channel of the shield's
RGB LED. This is documented in full at `M1TestHarness.ino:98-108`.

`M1Shield::setLEDColor(r, g, b)` calls `analogWrite()` on that pin. **Any value other
than 0 or 255 writes `OCR2A` and silently changes the DRAM refresh period.**

Current call sites are safe only by accident: they all use the `LEDColor` enum overload,
whose cases only ever pass 0 or 255, and `analogWrite` short-circuits those to
`digitalWrite` without touching the timer.

**Rule: never call `setLEDColor` with an intermediate channel value.** A new test using
the LED for progress or intensity feedback would break refresh with no visible symptom
other than corrupted memory readings it would then report as DRAM faults.

## 4. Model1.begin(2) resets the refresh period

`Model1.begin(2)` re-runs the timer setup and overwrites `OCR2A` with the library
default, undoing the value set in `setup()`.

The codebase already works around this in two places, both with explanatory comments:

- `M1TestHarness/screens/DiagnosticConsole.cpp:44-58`
- `M1TestHarness/screens/advanced/AdvancedSignalController.cpp:58-69`

Both deliberately call `Model1.begin()` rather than `begin(2)` when restoring the
library after `Model1.end()`.

**Rule: call `Model1.begin(2)` only in `setup()`.** Everywhere else use `Model1.begin()`,
which leaves `_timer` and the Timer 2 registers alone so refresh re-arms correctly on the
next `activateTestSignal()`.

## 5. Who refreshes DRAM, and when

This is simpler than it looks and worth stating plainly, because two features depend on
it:

- `Model1::begin()` ends with `deactivateMemoryRefresh()` - refresh starts **off**.
- `activateTestSignal()` arms the refresh ISR (`Model1.cpp:783-787`).
- `deactivateTestSignal()` disarms it (`Model1.cpp:800-804`).

So: **the harness refreshes DRAM exactly while it holds the bus, and the CPU refreshes it
the rest of the time.** There is no window where nobody does.

The useful corollary: any feature that runs with `TEST*` released - cassette replay, the
Z80 exerciser - has no refresh ISR running, therefore no ISR jitter to fight and no decay
risk, because the live Z80 is refreshing through its normal instruction fetch.

## 6. There is no spare hardware UART

The Mega's three spare UARTs are all consumed by bus signals. From
`src/port_config.h`:

| Mega pin | UART function | Actually carries |
| --- | --- | --- |
| 14 | TX3 | `OUT*` |
| 15 | RX3 | `WR*` |
| 16 | TX2 | `MUX` |
| 18 | TX1 | `IN*` |
| 19 | RX1 | `RD*` |

Only `Serial` (USB, pins 0/1) is available, and it is used for logging at 115200 baud.

Free pins are **7, 17, 20 (SDA), 21 (SCL), 53**. Of these only pin 53 has a
pin-change interrupt, which effectively rules out `SoftwareSerial` receive elsewhere.
I2C is free and `Wire` is already linked into the build.

**Correction: Mega pins 5 and 6 are NOT free - they are tied to the Model I's ground.**
An earlier revision of this document listed them as free. The shield schematic labels them
`UNUSED1` and `UNUSED2`, which describes only the *Arduino* side; on
`Arduino_Mega_Shield/Shield/TRS80_Model_I_Arduino_Mega_Shield.kicad_pcb` the corresponding
pads are on the `GND` net:

```
J1 pad 30 -> GND      (UNUSED1, Mega pin 5)
J1 pad 38 -> GND      (UNUSED2, Mega pin 6)
```

The shield's J1 maps odd n to Model I edge pin n+1 and even n to n-1, so pads 30 and 38
land on Model I edge pins 29 and 37 - both grounds, and that routing is correct.
**Configuring pin 5 or 6 as an output and driving it high shorts to ground.** Do not use
them, and do not treat a label containing "UNUSED" as evidence that a pin is available.

## 7. SPI is shared between the display and the SD card

Hardware SPI (pins 50 MISO / 51 MOSI / 52 SCK) drives both the TFT and the SD card, with
separate chip selects only (TFT CS on pin 9, SD CS on pin 49).

**A screen redraw serialises against an SD read.** Any feature that streams from SD while
updating the display - progress bars during a file load, most obviously - must account
for this. It is the main reason cassette replay needs a generous buffer rather than
reading a block at a time.

## 8. The library PinMapping.md is stale and wrong

`docs/PinMapping.md` in the TRS-80 Model I Arduino Library describes a Z80-style mapping
with `/MREQ`, `/IORQ`, `/RFSH`, `/BUSAK`, `/BUSRQ`, and `CLK` on pins 2-7 and 47-53.
**None of that matches the code.** A grep for `BUSAK`, `BUSRQ`, or `HALT` outside that
one markdown file returns nothing in the library sources.

The real signal set, from `src/port_config.h`, is the Model I expansion edge connector:

| Signal | Mega pin | Signal | Mega pin |
| --- | --- | --- | --- |
| `RAS*` | 2 | `INT*` | 48 |
| `CAS*` | 3 | `TEST*` | 47 |
| `MUX` | 16 | `WAIT*` | 46 |
| `RD*` | 19 | `SYS_RES*` | 45 |
| `WR*` | 15 | `INT_ACK*` | 44 |
| `IN*` | 18 | Address A0-A7 | 22-29 (PORTA) |
| `OUT*` | 14 | Address A8-A15 | 37-30 (PORTC) |
| | | Data D0-D7 | 54-61 (PORTF) |

**`src/port_config.h` is the only source of truth for pin assignments.** Do not build
against `PinMapping.md`, and do not "discover" BUSAK on pin 6 - it is not wired.

Note also that the address and data buses are driven with whole-register writes
(`DDRA`/`DDRC`/`DDRF`), so nothing else may share ports A, C, or F.

## 9. -flto is load-bearing

From `platformio.ini`: the AVR Arduino builder already applies `-Os
-ffunction-sections -fdata-sections -flto`. Do not add `-O2`; it would override `-Os` and
grow flash on a 256 KB part.

`-flto` is not cosmetic. Without it the DRAM refresh ISR (`Model1::nextUpdate`) exceeds
its own Timer 2 period and **livelocks**.

## 10. "No malloc" is already false

`.github/copilot-instructions.md` says to prefer static allocation and avoid dynamic
allocation. That is good advice for new leaf code, but it is not an accurate description
of the substrate, and a design that assumes a malloc-free heap will be wrong:

- Every screen transition is `new SomeScreen()`, freed by `M1Shield::setScreen`.
- `MenuScreen` allocates a fresh item array, with per-item string copies, every time
  menu items are set.
- `ContentScreen` allocates for button labels, notifications, and text truncation.
- `Model1::readMemory(addr, len)`, `Model1::getState()`, and
  `Model1::printMemoryContents()` all use raw `malloc`/`free`.

**Consequence for the test registry:** a registry-driven menu of several dozen entries
walks straight through `MenuScreen`'s allocation path, repeatedly, across a session, on a
non-compacting allocator with 8 KB of SRAM. Budget for fragmentation and measure free
heap across long sessions with many menu re-entries. Do not claim the feature is
allocation-free.

## 11. New .cpp files must be registered twice

The project builds two ways over one source tree:

- **Arduino IDE** opens `M1TestHarness/M1TestHarness.ino`, which pulls every screen
  `.cpp` into a **single translation unit** via `arduino_ide_includes.h`.
- **PlatformIO** compiles each `.cpp` separately via `build_src_filter`.

CI builds both. **A new `.cpp` that is not added to `arduino_ide_includes.h` gives a
clean PlatformIO build and an undefined-reference link failure for Arduino IDE users
only.**

Because the IDE merges translation units, file-scope names (statics, macros) must also be
globally unique across all screens. Prefer an anonymous namespace for screen-local
helpers.

## 12. The two cassette APIs are electrically disjoint

There are two ways to touch the cassette port and they are **not** interchangeable. This
matters because a class named `Cassette` is the obvious - and wrong - place to look for
program injection.

| | `Cassette::writeRaw()`, `play()`, `playSong()` | `M1Shield::writeCassetteIn()` / `readCassetteOut()` |
| --- | --- | --- |
| Path | `Cassette::_write()` -> `Model1.writeIO(0xFF, ...)` (`Cassette.cpp:57-60`) | `analogWrite(A14)` / `analogRead(A15)` (`M1Shield.cpp:599-601`) |
| Requires `TEST*` held | **Yes** - gated by `_checkMutability()` | **No** - never touches the bus |
| What it is | The harness impersonating the Z80 writing port 0xFF | The harness driving the machine's actual cassette audio jack |
| Use for | Toggling motor remote, char-gen select, 32/64 mode | **Program injection**, cassette-in signalling |

Note that A14 is not a PWM-capable pin on the Mega, so `analogWrite` there degrades to a
threshold `digitalWrite`. For a cassette input, which is a zero-crossing comparator, that
is an acceptable match rather than a limitation - but it does mean no analog shaping is
available despite the `uint8_t value` signature.

`CR1`/`CR2` (pins 43/42) are the cassette remote motor-control lines. They are already
used extensively by `CassetteTestSuiteConsole` and are needed by injection. **They are
not available to be repurposed** as, for example, an inter-unit sync strobe.

## 13. Things that simply are not reachable

Recorded so they are not re-proposed:

- **The character generator ROM cannot be read.** Port 0xFF bit 7 only *selects* between
  chargen A and B (`Cassette.cpp:234-245`). The ROM is addressed by the video circuitry,
  not the CPU bus. Any character-set verification is necessarily visual, or needs a probe
  on the video side.
- **`CLK` is not in the harness pin set at all.** Clock presence and frequency cannot be
  measured from the edge connector - only from the CPU socket, where a hat would sit on
  the Z80's own clock pin.
- **`SYS_RES*` is read-only to the harness.** It can observe the reset button but cannot
  pulse reset.
- **The keyboard is read-only.** `Keyboard` offers `update()`, `changes()`,
  `isKeyPressed()` and no write path, and the matrix is not reachable from the edge
  connector. **The harness cannot type for the operator** - which shapes the UX of
  anything that needs a command entered on the machine.
- **`NMI` is not in the pin set**, and its vector (0x0066) is in ROM regardless.

## Expected aliasing, which is not a fault

For anyone writing address-decode tests: the keyboard region is **intentionally shadowed
three times**. `Model1.cpp:132` documents it - "memory space is shadowed from 0x3900 to
0x3BFF (3x)". The keyboard decodes A0-A7 as one-hot row selects, with
`KEYBOARD_ALL_ADDRESS 0x38FF` reading all rows OR'd together
(`Keyboard.cpp:11-12`).

A naive aliasing detector will report every legitimate mirror as a decoder fault. The
expected shadow map has to be encoded in the test.

The Expansion Interface adds a second case of the same kind: **A4 is not decoded at block
level**, so `0x37F0-0x37FF` mirrors `0x37E0-0x37EF`. And because A0 and A1 are not decoded
at block level either, `0x37E0`, `0x37E1`, `0x37E2` and `0x37E3` are the same register -
so reading *any* of them has the side effect in section 15 below. See
[reference/expansion-interface.md](reference/expansion-interface.md).

## 14. Writing 0x37EC issues a floppy command - it is not a register write

**This one can destroy a disk.** `0x37EC` is the WD1771's command register. A walking-ones
or walking-zeros pattern written across it does not test a latch; it issues a sequence of
real commands - Restore, Seek, Read Sector, Write Sector, and at `0xF0` **Write Track**,
which formats the disk in the drive.

Rules, not suggestions:

- **Never include a write to 0x37EC in a register walk.** Walk `0x37ED` (track),
  `0x37EE` (sector) and `0x37EF` (data) instead - those are plain registers.
- The only command the suite may issue unconditionally is **Force Interrupt (0xD0)**,
  which stops activity rather than starting it.
- Anything that steps the head is gated on an operator-declared "no disk in drive", and
  the default when that is unknown is **blocked**, not permitted.

## 15. Reading 0x37E0 has a side effect

On the Expansion Interface, reading `0x37E0` **clears the real-time-clock interrupt
latch**. The read's rising edge clocks the second flip-flop with D tied low.

Consequences for test design:

- **The 40 Hz tick rate cannot be measured by polling 0x37E0** - every poll clears the
  thing being measured. Observe `INT*` directly instead.
- Because A0/A1/A4 are not decoded (section 13 above), `0x37E1`, `0x37E2`, `0x37E3` and the
  `0x37F0` mirrors clear it too.
- The floppy controller's interrupt is wired-OR onto the same `INT*` line, so a stuck FDC
  interrupt makes any RTC measurement meaningless. Clear the FDC first.

## 16. `readIO()` has no settle delay

`Model1::readIO()` asserts `IN*`, `MUX` and `CAS` and then reads the data bus
**immediately**, while `readMemory()` waits `asmWait(3)` (772 ns) at the same point
(`Model1.cpp:323`). At 16 MHz the read happens within roughly 125 ns of `IN*` going low.

No screen in the application has ever called `readIO`/`writeIO`, so this is unproven code
on the critical path for all RS-232 and port work. **A perfectly good board can look dead.**
Verify the settle timing before concluding a port test failure is a hardware fault.

Related and harmless, but worth recording so nobody debugs it later:
`Model1::writeIO()` calls `_addressBus.writeMemoryAddress()` rather than `writeIOAddress()`.
Both write the full 16-bit value, so behaviour is identical today.

## 17. `asmWait()` truncates above 255

`asmWait(uint16_t wait)` (`utils.cpp:78-91`) loads its argument with `mov r16,%0` - an
**8-bit** register move. Values above 255 silently become `wait & 0xFF`.

The practical consequence: **"wait longer to be safe" stops working above `asmWait(255)`**
(~64 us), and does so without any warning. Any settling delay beyond that must use the
nested-counter variant or `delayMicroseconds()`. This matters directly to any
quiescence-gating or WAIT-stall experiment - see
[spikes/reliable-bus-takeover.md](spikes/reliable-bus-takeover.md).

## 18. The harness destroys the target's software state

Taking the bus does not preserve what the machine was doing, and the harness has no way to
put it back:

- Memory tests overwrite RAM by design.
- Expansion Interface tests clock the drive-select latch, fire printer strobes, and clear
  RTC interrupts.
- `SYS_RES*` is read-only (section 13), so **the harness cannot even reset the machine** to a
  known state afterwards.

State it plainly in any operator-facing text: a test run leaves the Model I in an undefined
state and the operator should power-cycle afterwards. No test may claim to be
non-destructive to running software. The corollary for validity checking is that the useful
canary is a **takeover-validity** check against unchanging ROM, not an attempt to preserve
target RAM.
