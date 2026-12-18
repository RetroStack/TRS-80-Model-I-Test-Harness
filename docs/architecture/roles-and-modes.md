# Harness Roles, Modes, and Multi-Unit Coordination

**Maturity: Design ready.** The role model and gating are implementable now. Several
roles need hardware that does not exist yet, and the multi-unit section is a
specification only - by decision, the shape is settled now and the transport is built
later.

Prerequisite reading: [../constraints.md](../constraints.md).

## As built

Part of this exists, under other names:

- **The role** is `Target::Kind` (`Target.h`): not set, nothing on the cable, a Model I, a
  Model I with an Expansion Interface, an interface alone, or the interface's outward
  connector ("EI outward").
- **The role screen** is `TargetConsole`, between Welcome and the bus check: where this
  document puts a `RoleConsole`. It proposes a target from what it hears and reads - a
  running machine's keyboard scan, the ROM's place, the interface's clock at `37E0` and,
  where those found nothing, where memory answers (`TargetMemory.h`) - and the operator
  takes it or changes it. It is not stored: every power-up starts with "not set".
- **The gate** is `busMustNotBeTaken()` (`BusScope.h`): with the target "EI outward" no
  screen takes the bus, through `BusScope` or on the pins directly.
- **The Rev D hazard** is as [constraints section 23](../constraints.md#23-the-expansion-interface-is-not-a-transparent-extension-of-the-bus)
  states it: from the interface's outward connector the harness can address nothing in the
  interface.

- **The EEPROM** (1.8.0, `SettingsStore.h`): the settings block of the layout below, with
  the board revision, the DRAM size chosen and the TESTMod flag - the main menu's TESTMod
  row, operator-declared as below - and, after it, a run of all tests from Diagnosis
  (`RunAll.h`) and what the tests found (`StoredResults.h`), which Diagnosis offers after a
  reset. See "As built (1.8.0)" under the layout.

What stays design: persisting a role in EEPROM, the CPU-socket and loop-through roles with
their own drivers, and multi-unit coordination.

## The organising axis

The natural framing is "six connectors the harness can plug into". That framing is
misleading, because it hides the distinction that actually determines the low-level
driver: **which side of the CPU relationship the harness is playing.**

| | Peripheral mode | Master mode |
| --- | --- | --- |
| Is a live Z80 present? | Yes, running | No - removed or absent |
| How the bus is obtained | Request it with `TEST*` | Owned continuously; nothing to negotiate with |
| Subject to the TESTMod flaw | **Yes** | **No** |
| Who refreshes DRAM | Harness while it holds the bus through the library call, CPU otherwise; three paths hold the bus with no refresh ([constraints section 5](../constraints.md#5-who-refreshes-dram-and-when)) | Harness, always |
| Status | Built, in use today | Not built |

This distinction carries real weight. The TEST\* takeover flaw
([constraints.md](../constraints.md#1-the-test-bus-takeover-flaw)) is the single largest
threat to unattended operation, and **master mode is immune to it** - there is no CPU to
race. A CPU-socket harness does not merely add Z80 tests; it removes the reliability
ceiling from every test that already exists.

## The positions

| Position | Mode | What becomes testable | What becomes impossible | Hardware status |
| --- | --- | --- | --- | --- |
| **Edge connector** (today's default) | Peripheral | Everything the app does now: ROM, DRAM, VRAM, keyboard, cassette, bus integrity | Testing the Z80 itself; anything needing the CPU out of the way | Built and in use |
| **CPU socket** (Z80 removed) | Master | All of the above, but **immune to the TEST\* flaw**; plus Z80 exerciser tests that cannot exist otherwise; plus `CLK`, which is unreachable elsewhere | Testing the customer's own Z80 - it has been removed | `Arduino_Z80_Hat` exists as KiCad only. Needs assembly **and** a master-mode driver core, which is the real cost |
| **Expansion Interface, EI detached from the Model I** | Master | EI address decode, FDC registers, RS-232 registers, EI RAM, the real-time clock - all in isolation, with no Model I decode logic to confound results | Anything needing the Model I itself: video, keyboard | **No new driver.** The EI uses only `RAS*`, the address, the strobes and the data, which the library's existing cycles drive, and it ignores `TEST*` ([constraints section 23](../constraints.md#23-the-expansion-interface-is-not-a-transparent-extension-of-the-bus)). Needed: the EI's own power supply, a pull-up on `INT*`, and a cable checked pin by pin. An earlier revision of this table demanded a master-mode core here; that was wrong. **A first slice is built (1.2.0):** Target "EI alone", the bus check without the Model I's steps and with the Mega's own pull-ups on `INT*`, `WAIT*` and `TEST*`, EI Check, EI RAM, and a parts ledger of the interface; since 1.6.0 EI Writes, which writes the floppy controller's registers, the drive select and the printer latch once the operator agrees. On the simulated bench only |
| **Loop-through**, EI Rev C (`J3`) | Peripheral | Whatever the edge connector tests, but through the EI - useful for isolating an EI fault from a main board fault | Nothing extra | Rev C's `J3` carries the full bus unbuffered. Needs a cable, not new firmware |
| **Loop-through**, EI Rev D (`J3`) | **Observe only** | Passive observation of D0-D7 and the unbuffered control lines | **Taking the bus at all.** See the hazard note below | Needs a cable **and** a capability block |
| **Serial, bus side** (ports 0xE8-0xEB) | Peripheral | TR-1602 UART status, sense switches, baud selection, RX data | Anything at RS-232 line level | Read since 1.6.0, not judged: EI Check reads ports `E8-EF` with IN cycles and shows what it reads (`Rs232Check.h`), since 1.8.0 with `E8` and `EA` decoded bit by bit; Port Scan reads every port. Nothing writes there. The read waits 1.75 us before it samples, a time no board has confirmed ([constraints section 16](../constraints.md#16-readio-waits-125-us-before-it-samples)) |
| **Serial, wire side** (DB25) | Not on the bus at all | End-to-end loopback through the real UART and its line drivers | Nothing, but 5 V logic cannot touch RS-232 +/-12 V directly | Needs a level shifter - **or** sidestep it entirely with an off-the-shelf DB25 loopback plug and stay on the register side |
| **Disk connector** (FDC ribbon) | Drive emulation | Nothing with current hardware | Everything, for now | **Out of scope.** Real-time INDEX, STEP, TRACK00, and WRITE-GATE emulation at ~300 RPM is a Gotek/FlashFloppy-class problem - a separate future unit, not an extension of the M1Shield |

### Hazard: loop-through on EI Rev D

**Status: confirmed from the Rev D netlist**
([constraints section 23](../constraints.md#23-the-expansion-interface-is-not-a-transparent-extension-of-the-bus)):
`J3` pins 1, 3 and 16 are not connected, and its address pins are buffer outputs. Not yet
seen on a board. The firmware's gate is the target "EI outward", with which no screen takes
the bus (`busMustNotBeTaken()`).

The two revisions differ in a way that changes what is electrically safe, not merely what is
useful:

- **Rev C** passes the Model I bus straight through to `J3`, unbuffered, including
  `RAS*`/`CAS*`/`MUX`. Loop-through behaves like the edge connector.
- **Rev D** buffers the address bus and `RD*`/`WR*` outward through `Z44`/`Z45` (74LS244) and
  `Z30` (74LS243) **with their enables tied to ground - permanently driving Model I to EI**.
  It also generates `RAS`/`CAS`/`MUX` locally from the Model I's `RAS` via delay line `Z37`,
  leaving `J3` pins 1, 3 and 16 unconnected.

So from `J3` on a Rev D board:

- `readMemory()`, `writeMemory()` and DRAM refresh **cannot work at all**, because they
  depend entirely on driving `RAS`/`CAS`/`MUX`.
- `activateTestSignal()` sets the address bus to OUTPUT and drives `RD`/`WR` - **directly
  into buffer outputs that are permanently enabled.** That is output-versus-output
  contention on roughly 18 lines.

**Therefore: `EI_LOOPTHROUGH` combined with Rev D must be a hard-blocked combination**, and
the block belongs in the capability gate below rather than in a menu label. Two consequences:

1. **EI revision becomes a persisted axis**, because the capability matrix depends on it.
2. It is cheaply auto-detectable: read an EI RAM cell twice, once normally and once with
   `CAS` deliberately never asserted. Rev D regenerates its own `CAS` and the read succeeds;
   Rev C depends on the harness's and it fails. One probe, unambiguous.

Verify this against the board before enabling loop-through anywhere.

## How a test declares where it can run

Via the `roleMask` field on `TestDescriptor`
([test-framework.md](test-framework.md#descriptor-table)). The orchestrator skips any
test whose mask excludes the current role and records it as `SKIPPED` **with a reason**,
so the report distinguishes "did not apply here" from "did not run".

This is also what makes the CPU-socket substitution workflow work: the existing DRAM,
VRAM, and ROM tests simply declare that they support both `EDGE_CONNECTOR` and
`CPU_SOCKET`, and become reusable in master mode with no changes.

## Auto-detection: mostly not possible

It is tempting to detect the role automatically. Be honest about the limits:

- **Edge connector and the EI's own connector are electrically identical** from the
  harness's point of view - the same 40 pins, with different things wired on the far
  side. Nothing on the connector names them; what answers behind it tells them apart, and
  Target does that (As built, above).
- **Loop-through is identical by construction.** It exists to present the same signals as
  what is downstream of it.
- **CPU socket is genuinely different** (a different physical connector and a different
  driver), so it can be known at build or configuration time rather than probed.

The one genuinely useful bit that *is* detectable: whether a live, responding ROM is
present, via `ROM::identifyROM()` and the existing checksum path. That distinguishes
"attached to a machine that answers" from "attached to a bare EI or to nothing" - which is
worth surfacing, because it catches the common setup error of a dead or unpowered target.

**Recommendation: operator-selected role, persisted in EEPROM, with ROM presence used only
as a sanity check** that warns on an obvious mismatch. Do not imply six-way auto-detection
in the UI.

**Correction.** An earlier revision of this document said the role would be "persisted like
board revision already is in `GlobalsClass`". That is false: `boardRevision` is a plain RAM
member reset to `UNKNOWN` on every power-up (the `GlobalsClass` constructor), and there was
**no EEPROM use anywhere in the application or the library**. Since 1.8.0 the board
revision is kept in EEPROM with two other settings (`SettingsStore.h`, "As built" under the
layout below): a role would be one more field of that block. See the next section.

The board revision is not set by the harness: the operator sets it, and the stub that
pretended to detect it was removed in 1.1.0. What the connector shows narrows it down: pin
39 is +5 V on Rev A, D and E and ground on Rev G and the Japanese boards
([constraints section 21](../constraints.md#21-edge-connector-pin-39-is-not-the-same-on-every-board)),
and HW Detection says which revisions fit what it sees - pin 39, what the board holds
under `TEST*`, bit 6 of video RAM (`RevisionHints.h`) - and the Board Rev menu marks them
(1.8.0); it sets nothing. Rev D and E look the same from the connector. Board revision and
harness role are independent axes and should not be conflated.

## Selecting, persisting, and validating a role

### Runtime selection, with compile-time trimming - and they are different jobs

Conflating these two is the mistake to avoid:

- **Compile time decides which roles exist in the binary.** `CPU_SOCKET` needs a master-mode
  HAL that does not exist yet, and a role that cannot execute should not appear in a menu. A
  stripped build for a multi-unit secondary is another legitimate case.
- **Runtime decides which of the compiled-in roles is active.** The menu is built by
  filtering on the compiled set - one mechanism, two purposes, no duplication.

```cpp
#define ROLE_EDGE_CONNECTOR_ENABLED   1
#define ROLE_EI_STANDALONE_ENABLED    1
#define ROLE_EI_LOOPTHROUGH_ENABLED   1
#define ROLE_CPU_SOCKET_ENABLED       0   // needs the master-mode HAL
```

**Space has become a reason.** Against the budget CI holds every build to, little flash is
left for any new feature and, on the OLED builds, hardly any static RAM
([../README.md](../README.md#build-footprint) has the figures): a role, or more of the Expansion
Interface, has to be weighed against that, and a compile flag that leaves a role out of a
build is a fair answer. `scripts/size_report.sh` lists what each symbol costs, to see where
room can be made.

Keep IC name tables in PROGMEM rather than `.data`. `PROGMEM` on a local array of string
pointers does nothing - the DRAM and video RAM tables used to cost SRAM that way. The
working pattern is a file-scope `const` table of fixed-width `char` arrays marked
`PROGMEM` (`RamIcNames::RamBankInfo`), printed through a `__FlashStringHelper` cast.

### Where it goes in the boot flow

Today: logo -> `WelcomeConsole` -> `TargetConsole` -> `BusCheckConsole` ->
`HardwareDetectionConsole` -> `MainMenu`. Each moves on by itself after five seconds, with
`autoForwardIfDue()` and a `OneShotTimer` (`AutoForward.h`), or on a button. The library's
own `setAutoForward()` is not used: it always goes where MENU goes, and Welcome and Target
keep MENU for another way. (Up to library 1.4.0 it also ran on in the screen it had
deleted; 2.1.0 fixed that.)

**The role must be known before `BusCheckConsole`**, because that screen asserts `TEST*`
and drives the bus - precisely what must not happen in a blocked role. It is: `TargetConsole`
stands where a `RoleConsole` was to go. What a stored role would add to it:

```
  Harness Role:  EDGE CONNECTOR
  EI Revision:   Rev D
  TESTMod fix:   not applied

  Starting in 5 ... press any button to change
```

- Stored config valid -> 5-second countdown, no friction in the common case.
- Config absent or invalid -> **no auto-forward**, straight to the menu.
- Stored role has an unmet safety precondition (loop-through with an unknown EI revision) ->
  **no auto-forward**, require explicit confirmation.

**As built (1.8.0)** for the settings the harness keeps (below): `WelcomeConsole` stands for
the page. Applied, they are one line under the version on the colour panels (`Kept: board
Rev G, DRAM 16KB, TESTMod Yes`), and the countdown runs; the 128x64 page has no sixth line,
and the main menu's rows show them. Absent - a first start - nothing changes: the
countdown runs, as before 1.8.0 (not the design's "no auto-forward": a start with nothing
stored is today's start). Invalid: "Settings invalid." on every panel and no auto-forward;
any button goes on to Target, MENU to the main menu, as always - the operator sets them
again. A stored revision the board contradicts is HW Detection's "does not fit" at the
start, the signal there was (`RevisionHints::contradicts()`, C133).

### EEPROM layout

4 KB, entirely unused today.

```
0x0000  magic[2]     'M','1'
0x0002  version      uint8
0x0003  role         uint8   EDGE_CONNECTOR | EI_STANDALONE | EI_LOOPTHROUGH | CPU_SOCKET
0x0004  boardRev     uint8   BOARD_REVISION
0x0005  eiRev        uint8   NONE | REV_C | REV_D | UNKNOWN
0x0006  dramSizeKB   uint16
0x0008  unitId       uint8   multi-unit address offset
0x0009  attachments  uint8   EI_PRESENT | RS232 | PRINTER_LOOPBACK | DRIVE | DISK_IN_DRIVE
0x000A  flags        uint8   TESTMOD_APPLIED | BUSAK_LEAD_PRESENT
0x000B  crc8         uint8   over 0x0000..0x000A
0x0010-0x003F        reserved
0x0040+              run-all resume state
```

- Use **`eeprom_update_byte`**, never a blind write, and never on a boot or loop path.
  Wear is a non-issue for a value a human changes when relocating the unit; an
  every-boot write would not be.
- **Put the run-all resume cursor here, not only on SD.** `test-framework.md` requires
  persist-as-you-go, but SD needs a card present and shares SPI with the display
  ([constraints.md section 7](../constraints.md#7-spi-is-shared-between-the-display-and-the-sd-card)).
  Unattended run-all is exactly the mode where a missing card must not lose the run. EEPROM
  holds the cursor plus a nibble per test for its verdict (32 B for 64 tests: the verdict
  has six states, see [test-framework.md](test-framework.md#result-record)); SD holds the
  human-readable report.
- `TESTMOD_APPLIED` is **operator-declared**, because the harness cannot detect it - BUSAK is
  not observable without the lead described in
  [../spikes/reliable-bus-takeover.md](../spikes/reliable-bus-takeover.md). The
  corruption-rate test is how the declaration gets checked.

**As built (1.8.0).** `SettingsStore.h` makes and checks the bytes, host-tested
(`test/test_settings_store`); `SettingsStore.cpp` reads and writes them with avr-libc's
`eeprom_read_byte()` and `eeprom_update_byte()`. Each block begins with `'M'` and a letter
that says which it is, then its version, and ends with a CRC-8 (polynomial `0x07`) of what is
before it:

```
0x0000  'M','1'      the settings, version 1
0x0003  boardRev     uint8   BoardRevision, 0-9
0x0004  dramSizeKB   uint8   the size chosen in the DRAM menu: 0 none, 4, 8, 16, 32, 48
0x0005  testMod      uint8   0 Unknown, 1 No, 2 Yes - the row's three answers
0x0006  lowerCase    uint8   kept, FF: waits for a field of the design
0x0007  crc8         uint8   over 0x0000..0x0006
0x0040  'M','R'      the run of all tests, version 1
0x0043  phase        uint8   RunAll::Phase: 2 a run going on, 0 none, 5-10 done or stopped
0x0044  done         uint8   the tests it has had a verdict from, bit n for TestArea n (0-6)
0x0045  crc8         uint8   over 0x0040..0x0044
0x0100  'M','E'      what the tests found, version 1, then the tables' hash (4 bytes)
```

The design's role, EI revision, unit and attachments wait for their features: there is no
role setting, and Target - what is on the cable - is asked at every start and never stored.
TESTMod has three answers where the design has a flag, so that "not said" is not "no". A
first byte of `FF` is a block never written, or erased: absent, and the start is as it
always was. Any other block that does not check out is invalid - another magic or version,
a wrong crc8, a value out of range (a board revision past the list, a DRAM size the menu
does not step through) - and nothing of it is used; it says so in one line, and what is set
is written in its place. The settings are read once, in `setup()`, and applied through the
setters, each logging what it changes. They are written from `loop()` only, after a setter
has marked them and while the harness holds no bus, and only the bytes that differ: a few
cells for each change by hand, none at a start whose settings were stored.

The results block is what `Globals` holds of the tests' findings, as one piece
(`StoredResults::Results`): the evidence, the results, a swap, what HW Detection and Bus
Check found of the board, the answer on Test Screens - not what is on the cable, nor the
lines Bus Check found held. Behind it a byte says the boards it was found on (revision,
interface beside or alone, lower-case), and the tables' hash in its header ties it to the
generated tables: another hash is invalid (`tables`). It is written as each verdict lands,
the cells that differ. After a reset Diagnosis offers it where it adds something on the same
boards; until the operator answers, the session's own findings are not written over it. A
cell that changes with every verdict lasts thousands of sessions.

The run block is the design's resume cursor in its smallest form (`RunAll.h`): where a run
of all tests is, and a bit for each test it has had a verdict from - not a nibble per test:
the verdicts are in the results block already, which is written before it, so a reset
between the two leaves a verdict the run runs again, never one it counts and lacks. A run
going on is kept as one, whatever the screen it is on; at the next start Diagnosis offers
to continue it, from the test the ledger names then (the one cut short, without a verdict).
One that was done or stopped is kept as it ended and offers nothing. Absent or invalid is
no run; invalid is said in the log (`Config: stored run invalid (crc), not used`) and
written again as none.

### Handling a stale or wrong role - three layers

**Layer 1, structural.** Magic, version and CRC8. Any failure means unconfigured, which
forces the menu. Covers corruption, first boot, and a firmware upgrade that changed the
layout.

**Layer 2, plausibility, before the first takeover.** Two cheap non-destructive probes:
`ROM::identifyROM()` for "a Model I that answers", and a primed differential read of `0x37E0`
for "an EI that answers".

| Stored role | ROM answers | EI answers | Verdict |
| --- | --- | --- | --- |
| EDGE_CONNECTOR | yes | either | consistent |
| EDGE_CONNECTOR | no | yes | warn - looks like EI standalone |
| EDGE_CONNECTOR | no | no | warn - nothing is answering |
| EI_STANDALONE | yes | yes | warn - looks like edge connector with an EI inline |
| EI_STANDALONE | no | yes | consistent |
| EI_LOOPTHROUGH | - | - | **indistinguishable** - see layer 3 |

**Never auto-correct.** Present the mismatch and let the operator decide. A silent
auto-change that *enables* bus driving is strictly worse than a wrong manual setting. And be
explicit that this layer catches "attached to nothing", not "attached to the wrong position":
edge connector and loop-through both show a live responding ROM and cannot be told apart by
any probe proposed so far.

**Layer 3, capability gating - the only layer that protects hardware.** A menu entry prevents
nothing. Wrap acquisition (see
[bus-acquisition.md](bus-acquisition.md#scoped-acquisition)) in a guard that consults the
role's capability mask and **refuses, loudly, when the role says the bus is not drivable**.
`EI_LOOPTHROUGH` with `eiRev == REV_D` is the hard-blocked case, with an on-screen
explanation rather than a silent no-op.

## Multi-unit coordination

**Specification only.** Per the current decision, the role model and message set are fixed
now; the I2C transport is not implemented yet.

### Topology

**Star, not mesh.** One PRIMARY owns the SD card, the UI, and all decisions. N SECONDARY
units are addressed by it. Every use case below needs only one-to-one or one-to-many
command and response - never secondary-to-secondary - and a mesh of independent state
machines is a substantially harder problem for no gain.

### Transport

Two planes, because one transport cannot serve both needs.

**Control plane: I2C on pins 20/21.** Free with an SPI display; an I2C OLED build already
uses the bus at address `0x3C`, so unit addresses must avoid it. `Wire` is compiled in
through Adafruit BusIO
(see [constraints.md](../constraints.md#6-there-is-no-spare-hardware-uart)). Multi-drop,
addressable, short wiring. Addresses assigned from a small reserved block via a menu and
persisted in EEPROM, so no jumpers are needed.

```cpp
enum class MsgType : uint8_t { HELLO, SET_ROLE, ARM, READY, GO, RESULT, ABORT, PING };

struct HarnessMessage {   // 8 bytes; well inside Wire's 32-byte buffer
  uint8_t version;
  MsgType type;
  uint8_t payload[6];     // role mask, TestResultRecord, or test id + params
};
```

**Timing plane: shared observation, not messaging.** A `Wire` transaction costs on the
order of 100 us to 1 ms. A Z80 bus cycle at 1.77 MHz is about 565 ns. No message-passing
scheme closes a gap of two to three orders of magnitude, so **do not attempt
cycle-accurate coordination by sending messages.**

Instead, both units trigger independently off the *same physical bus signal* they can each
already observe - a `RAS*` edge, or a specific address decode. Synchronisation is achieved
by observing a shared reality rather than by one unit telling the other what to do.

`CR1`/`CR2` are **not** available as a sync strobe. They are the two contacts of the
cassette motor relay, which the harness can only sense, already used by
`CassetteTestSuiteConsole` and needed by program injection (see [constraints.md](../constraints.md#12-the-two-cassette-apis-are-electrically-disjoint)).
If a dedicated hardware strobe is later required, use pin 7, or pin 53 as an output only -
pin 53 is the SPI `SS` pin and pin 17 is not free at all (see
[constraints.md](../constraints.md#6-there-is-no-spare-hardware-uart)).

Rejected transports, for the record: hardware UART (none spare); `SoftwareSerial`
(blocking, imprecise, and the one free pin with a pin-change interrupt, 53, is the SPI `SS`
pin and cannot be an input); SPI (already shared
between TFT and SD, and AVR slave mode is awkward here); wireless (right answer for
physically separated units later, but needs new hardware and blocks nothing now).

### TEST\* ownership is mandatory

It is a hard rule:

> **Only one unit may assert `TEST*` at any time, and only after an explicit grant from
> the PRIMARY.**

Two units on the same bus both asserting `TEST*` is physical contention on real silicon,
not a software race. `ARM` / `GO` / `RELEASE` are message *names*; they are not by
themselves a mutual-exclusion protocol. The protocol must include an explicit,
single-owner token, and a unit must verify it holds the token before every acquisition.

Additionally: I2C inside a chassis with switching supplies, CRT flyback, and relay clicks
is workable but needs deliberate pull-up, grounding, and shielding discipline. Budget for
it rather than assuming a clean bus.

### What genuinely needs more than one unit

Three cases justify the whole feature, because a single unit cannot do them even in
principle:

1. **Correlating two ends of the same intermittent failure.** One unit at the CPU socket
   logging what it drove and received, and a second at the EI loop-through logging what
   the EI produced, capture both sides of a *single* fault event for later diff. A single
   unit occupies one position at a time and cannot reproduce a genuinely intermittent
   fault on demand to fake this with two sequential passes.
2. **Live-traffic cable and crosstalk verification.** The sibling `Arduino_Cable_Tester`
   already solves *static* continuity with the cable unplugged and nothing running. It
   cannot see crosstalk that only appears under real 1.77 MHz switching with a live CPU.
   That needs one unit driving real traffic at one end while a second, independent unit
   samples the far end at the same instants - structurally impossible for one unit to be
   bus master at one end and independent observer at the other end of the same cable.
3. **Validating multi-unit safety itself.** Deliberately having two units contend and
   confirming the arbitration is graceful rather than destructive. By definition this
   needs two independent originators, and it is the prerequisite trust-building exercise
   before recommending anyone run two units on one machine.

### Note on the CPU-socket plus EI observation case

Case 1 above requires the CPU-socket unit to genuinely act as a bus master: driving
refresh, honouring `WAIT*`, and generating correct read and write timing. That is a
richer signal set than the current edge-connector `TEST*` model implements, and the
`Arduino_Z80_Hat` pinout has not been reviewed against the existing `Model1LowLevel`
abstraction.

Treat `CPU_SOCKET` as **a separate hardware abstraction layer**, not merely another value
in the `roleMask`, until that review happens. Two specific unknowns to close first:
whether the hat sources `CLK` from the main board or generates its own, and how much of
the existing `Model1` code can be reused at all in master mode.
