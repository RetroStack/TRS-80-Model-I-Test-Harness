# Expansion Interface Hardware Reference

**Maturity: Schematic-derived, unconfirmed.**

Every fact here is read off the KiCad sources for the RetroStack Expansion Interface
recreations. **Neither board has ever been powered on.** Rev C's `CHANGELOG 2.md` (E1A,
5 Jan 2024) says "Completed, but untested"; Rev D's `README.md` says it "has not been
confirmed yet to be 100% working... waiting on the board to be tested in the real-world".

Treat this as a map, not a measurement. Its purpose is to stop every future EI test from
re-deriving the hardware, and to make the derivations auditable.

Sources: `Expansion_Interface_D/KiCAD/*.kicad_sch` and `TRS80_Model_I_EI_RevD.kicad_pcb`,
`Expansion_Interface_C/KiCAD/*`. Items marked **[verified]** were extracted directly from the
Rev D PCB netlist; the rest are read from the schematics.

> **Do not cite `Expansion_Interface_C/README 2.md` for anything about the EI.** It is
> misfiled content describing the M1_G main board replica.

## Which revision

| | Rev C | Rev D |
| --- | --- | --- |
| Project | `TRS80_Model_I_EI_E1` | `TRS80_Model_I_EI_RevD` |
| Address / control bus from the Model I | **Unbuffered** - J2 and J3 carry the same nets | **Buffered** - Z44, Z45 (74LS244) on A0-A15; Z30 (74LS243) on `RD`/`WR` |
| `RAS`/`CAS`/`MUX` | Straight from the Model I on J2 pins 1, 3, 16 | **Generated locally** from M1 `RAS` by delay line Z37 (DDU-4-7835) plus Z38. J2 pins 3 and 16 unconnected |
| Expansion-RAM data path | Z19/Z21/Z22 (74LS367) | Z29/Z31 (74LS244), gated by `RD` |
| FDC | Z34 (FD1771), buffers Z33/Z37/Z38 (74LS368) | Z42 (FD1771), buffers Z50/Z51 (74LS240) |
| RTC divider | Root sheet, Z25/Z26 (4518) | Own `Timer.kicad_sch`, Z23/Z24 (4518) |
| Printer latch | Z44 + Z45 (2 x 74LS175) | Z48 (74LS273) |

Both are 32 KB boards using 16 x MK4116.

**One confirmed Rev C defect:** `Z27` (the RTC's 74LS90) carries footprint
`RetroStackLibrary:TRS80_Model_I_DIP12` - a 12-pad footprint for a 14-pin part, so pin 14
(`CP0`, the clock input) has no pad. **Rev C's RTC is unbuildable as captured.** Prefer
Rev D for real-time-clock work on that basis. For RAM and the FDC, both revisions are
equally unverified.

## Address decoding

**[verified]** `Z40` (74LS139, Rev D) first half: `E` = `RAS`, `A0` = A14, `A1` = A15.

| Output | Range | Net |
| --- | --- | --- |
| O0 (pin 4) | 0x0000-0x3FFF | enables the second half |
| O1 (pin 5) | 0x4000-0x7FFF | **unconnected** - the Model I's own 16 KB |
| O2 (pin 6) | 0x8000-0xBFFF | `~32K` |
| O3 (pin 7) | 0xC000-0xFFFF | `~48K` |

The 0x37E0 block is decoded in two further stages: `Z43` (74LS30, 8-input NAND on A5, A6,
A7, A8, A9, A10, A12, A13) feeds the second half of `Z40` (with `A1` = A11), whose O0 is the
0x37E0-0x37FF enable. `Z39` (74LS155) then splits it on **A3 and A2**, strobed by `RD` and
`WR`:

| A3 A2 | Read | Write |
| --- | --- | --- |
| 0 0 | `37E0_READ` | `37E0_WRITE` |
| 0 1 | unconnected | `CSW` (cassette select) |
| 1 0 | `37E8_READ` | `37E8_WRITE` |
| 1 1 | `37EC_READ` | `37EC_WRITE` |

### Aliasing that is correct, not a fault

**A0, A1 and A4 are not decoded at block level.** Therefore:

| Alias | Consequence |
| --- | --- |
| 0x37E0 = 0x37E1 = 0x37E2 = 0x37E3 | Reading *any* of them clears the RTC latch |
| 0x37F0-0x37FF mirrors 0x37E0-0x37EF | A4 ignored; the whole block mirrors |
| 0x37EC-0x37EF | A0/A1 *are* used here - by the FD1771 itself, to select its four registers |

A0-A2 also reach `J10`, so the RS-232 card can decode its own registers.

An aliasing test must encode this map, exactly as it must for the keyboard's 3x shadow -
see [../constraints.md](../constraints.md#13a-expected-aliasing-which-is-not-a-fault).

## Expansion RAM

16 x MK4116 (16K x 1 DRAM), references `Z1`-`Z16`, in two 16 KB banks.

**[verified]** from the Rev D PCB netlist:

```
Z8  pin2=IN0  pin14=OUT0  pin15=~UPPER      Z16 pin2=IN0  pin14=OUT0  pin15=~LOWER
Z1  pin2=IN7  pin14=OUT7  pin15=~UPPER      Z9  pin2=IN7  pin14=OUT7  pin15=~LOWER
```

**[verified]** `Z27` (74LS32) ORs `CAS` with `~32K` to make `~LOWER`, and `CAS` with `~48K`
to make `~UPPER`. Combined with the decode table above:

| Bank | Range | bit 0 | bit 1 | bit 2 | bit 3 | bit 4 | bit 5 | bit 6 | bit 7 |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| `~LOWER` / `~32K` | 0x8000-0xBFFF | Z16 | Z15 | Z14 | Z13 | Z12 | Z11 | Z10 | Z9 |
| `~UPPER` / `~48K` | 0xC000-0xFFFF | Z8 | Z7 | Z6 | Z5 | Z4 | Z3 | Z2 | Z1 |

The mapping is the same on Rev C.

**These are two separate sets of IC names, not one.** Bit N maps to a different chip in each
bank, so errors have to be counted per bank to name the failing IC. The DRAM suite does so
(`RamIcNames.h`, handed out by `RAMTestSuiteConsole::dramBanks()`). See
[../architecture/ei-test-design.md](../architecture/ei-test-design.md).

Address multiplexers are `Z35`/`Z36` (74LS157) on Rev D, `Z17`/`Z18` on Rev C, selected by
`MUX`, feeding RAM A0-A6 through 33 ohm series networks.

## Floppy controller

| Item | Rev C | Rev D |
| --- | --- | --- |
| FDC | `Z34` (FD1771) | `Z42` (FD1771) |
| Data buffers | `Z33`/`Z37`/`Z38` (74LS368, inverting) | `Z50`/`Z51` (74LS240, inverting) |
| Drive-select latch | `Z36` (74LS175) | `Z47` (74LS175) |
| Select drivers | `Z47`/`Z48` (74LS38, open collector) | `Z34`/`Z41` (7416, open collector) |
| Motor one-shot | `Z29B` (74LS123), R15 200k | `Z33B` (74LS123), R25 200k, C62 33uF |
| "Any drive selected" gate | `Z35` (74LS20) | `Z46` (74LS20) |

- Registers at **0x37EC-0x37EF**: command/status, track, sector, data. `CS` is tied to
  ground, so the chip is permanently selected; A0/A1 pick the register.
- Clock is **1 MHz** (`CLK/2`). `DRQ` is unconnected, so the interface is polled only.
- There is **no external data separator** - `READ_DATA` is only inverted into the FD1771,
  whose internal separator is used. Do not mistake `Z37` (DDU-4-7835) for one; that is the
  DRAM delay line.
- The "any drive selected" NAND drives the FDC's **READY** and **HLT** inputs, which is what
  makes the drive-select loopback test possible with no drive attached.
- Rev D's motor one-shot also resets the drive-select latch, so selection self-clears after
  roughly 3 seconds (0.45 x 200k x 33uF).

### Data bus polarity is an open question - resolve it by calibration

The buffers are inverting on both revisions. **The likely explanation is that they cancel the
FD1771's own inverted DAL bus** - the 1771 is the odd one out in the WD family, and the
179x series is true-polarity. Two supporting observations:

1. The FDC path is the **only** inverting path on either board; RAM, printer and status all
   use non-inverting parts. That is hard to explain except as cancellation.
2. The drive-select latch is fed directly from D0-D3 with no inversion, and D0 = 1 selecting
   drive 0 matches documented TRS-80 behaviour - so the system bus is true-polarity at
   0x37E0.

**Do not settle this by argument.** The test design calibrates polarity at runtime against a
plain register, which costs nothing and removes the risk whichever way it falls.

### Safety

Writing 0x37EC issues a **command**, not a register value - including Write Track, which
formats the disk. See [../constraints.md](../constraints.md#14-writing-0x37ec-issues-a-floppy-command---it-is-not-a-register-write).

## Real-time clock

Rev D, from `Clock.kicad_sch` and `Timer.kicad_sch`:

```
Y1 4 MHz -> Z19 (CD4049 oscillator) -> Z22 (74LS90): /2 -> 2 MHz -> /5 -> 400 kHz
                                       2 MHz -> Z25 (74LS74) /2 -> 1 MHz -> FDC clock
400 kHz -> Z23 (CD4518, two BCD stages) /100 -> 4 kHz
        -> Z24 (CD4518, two BCD stages) /100 -> 40 Hz
40 Hz  -> Z26 (74LS74 pair) -> Z34 (7416, open collector) -> INT*
       -> Z49 (74LS367) -> D7 of the 0x37E0 read
```

400 kHz divided by 10^4 is exactly 40 Hz.

**Latch semantics, which matter more than "reading clears it":**

- `37E0_READ` asynchronously sets the first flip-flop, releasing the second.
- The **rising** edge of `37E0_READ` - the end of the read - clocks the second with D tied
  low. **The interrupt is cleared.**
- On the next 40 Hz edge the first flip-flop clocks in D = 0, which asynchronously sets the
  second. **The interrupt is pending, and latches until the next read.**
- `Z49` is non-inverting, so **D7 = 1 means pending**.

At the 0x37E0 read: **D7 = RTC interrupt, D6 = FDC interrupt.** Both are wired-OR onto
`INT*` through the 7416, so a stuck FDC interrupt makes any RTC measurement meaningless.

Rev C's RTC is broken as captured - besides the `Z27` footprint defect above, `Z30` pin 9
shares a net with `37E0_READ` (a flip-flop output shorted to a decoder strobe), and there is
no 74LS367 driving D7/D6 for the 0x37E0 read.

## Printer port

Connector `J4`, 34-pin card edge, both revisions. Data at **0x37E8**.

- **Write**: Rev D latches D0-D7 into `Z48` (74LS273) on `37E8_WRITE`, non-inverting, to J4
  pins 3, 5, 7, 9, 11, 13, 15, 17. `Z33A` (74LS123, R23 20k, C61 200 pF, roughly 1-2 us)
  fires `DATA_STROBE` on J4 pin 1. The latch has **no reset** - it powers up random, so
  always write before reading back through a loopback.
- **Read**: `Z49` (74LS367) drives four bits only.

| Bit | Signal | J4 pin |
| --- | --- | --- |
| D7 | `~BUSY` | 21 |
| D6 | `~OUT_OF_PAPER` | 23 |
| D5 | `~UNIT_SELECT` | 25 |
| D4 | `~FAULT` | 28 |

D3-D0 are **not driven**. There are no pull-ups on the EI, so with no printer attached the
TTL inputs float high and the read returns 0xF0. **That is the correct no-printer reading,
not a fault.**

The 1-2 us strobe is not reliably measurable by polling from the AVR.

## RS-232

**The RS-232 hardware is not on the Expansion Interface.** It is a separate plug-in card.

- The EI generates one coarse chip select, `~E8`, from A3/A5/A6/A7 with A4 low - Rev D uses
  `Z46` (74LS20) plus `Z41` and `Z28`; Rev C uses `Z49` (74LS30) plus `Z23`.
- `~E8` is delivered to **`J10` pin 3**, along with D0-D7, A0-A2, `IN`, `OUT`, `INT`,
  `SYSRES`, power, and the S0-S15 pass-through.
- The **card itself** decodes the individual registers, at **0xE8-0xEB**.

There is **no sense-switch DIP block and no DB25 on the EI board** - the only switch is the
power switch.

### RS-232 registers

EI Check reads these ports with IN cycles only (`Rs232Check.h`) and writes none. Since 1.8.0
it names the bits of `0xE8` and `0xEA` where a card answers, by the positions (b) below and
the emulator's `serial.rs` agree on - each bit as it reads, its polarity not judged - and Exp
Interface > Port Scan reads every port the same way. Two descriptions exist, they describe two
different cards, and neither has been checked against hardware from here. **Verify against
the manual of the card actually fitted before building a test on either.**

**(a) Established by the RetroStack `TRS80_M1_Info` reference**
(`docs/schematics-model-1-rs232.md`), for the modern rebuild of the card with an HD6402 UART
and a COM8116 baud-rate generator. That reference says outright that it does not settle
what the original Radio Shack 26-1145 card had.

| Port | Read | Write |
| --- | --- | --- |
| `0xE8` | D7, D6, D5, D4 and D0 carry CTS, DSR, CD, RI and RXD. Which bit is which, and the polarity, are not stated there. D3-D1 are not driven | D0 DTR, D1 RTS, D2 transmit gate (break). Latched; **a reset does not clear the latch**. There is no master reset |
| `0xE9` | Nothing: the card has no read strobe here, the bus is undriven | D0-D3 receive rate, D4-D7 transmit rate - two independent 4-bit selects, 16 rates from 50 to 19200 baud. The code-to-rate table is not given |
| `0xEA` | UART status: parity error, framing error, overrun, data received, transmit buffer empty, transmit register empty. Bit positions are not given. An idle UART reports the transmitter empty, so a status of zero is a fault or an absent card, not "idle" | D3 parity inhibit, D4 stop bits, D5/D6 word length, D7 even parity |
| `0xEB` | Received data | Transmit data, with the load pulse |

**(b) Recorded from this project's former serial tool** (`printModemStatus()` in
`include/ports_th.cpp`, last present at commit `6fbd97b`), a reading of a card with sense
switches. **Unverified.** It is kept because it was the only RS-232 decode the project ever
had.

| Port (read) | What the tool printed |
| --- | --- |
| `0xE8` | bit 0 RXD, bit 4 RI, bit 5 CD (printed inverted, as active-low), bit 6 DSR, bit 7 CTS |
| `0xE9` | "Sense switches": bits 5-6 word length (0 = 5 bits ... 3 = 8 bits); bit 4 stop bits (set = 2); parity disabled when bit 4 is set, otherwise bit 7 selects even or odd; bits 0-2 an index into {110, 150, 300, 600, 1200, 2400, 4800, 9600} baud |
| `0xEA` | bit 3 parity error, bit 4 framing error, bit 5 overrun, bit 6 transmit buffer empty, bit 7 data ready |
| `0xEB` | received data |

Known problems in (b):

- Bit 4 of `0xE9` is used for both the stop-bit count and "parity disabled". It cannot be
  both. The UART's own control layout in (a) puts parity inhibit on D3 and stop bits on D4.
- The carrier-detect polarity is asserted, not established.
- A 3-bit baud index contradicts the 4-bit selects of the baud-rate generator in (a). It may
  be a correct reading of an eight-position switch on the original card; nothing here shows
  that.

Where the two agree: the `0xE8` bit positions (D0 for RXD, D4-D7 for the modem inputs) and
the set of flags in `0xEA`.

## Connectors

| Ref | Pins | What it is |
| --- | --- | --- |
| `J2` | 40 | Bus connector: the cable from the Model I |
| `J3` | 40 | Outward connector - the schematic's "Card-Edge Interface Extension". Buffered on Rev D, unbuffered on Rev C |
| `J4` | 34 | Line printer |
| `J5` | 34 | Shugart floppy bus |
| `J10` | 34 | **Internal expansion** - the RS-232 card plugs in here |
| `J1` | 40 | Expansion-board card edge, brings S0-S15 out of the case |
| `J6`-`J8` | 5 | Cassette DIN connectors |
| `J9` | 5 | Power input |

**`J3` on Rev D is the hazard** described in
[../architecture/roles-and-modes.md](../architecture/roles-and-modes.md#hazard-loop-through-on-ei-rev-d):
its address and `RD`/`WR` lines are the EI's permanently-enabled buffer outputs, and pins 1,
3 and 16 (`RAS`/`CAS`/`MUX`) are unconnected. Verify before driving anything there.

## Bus buffers

The classic EI failure point, and the reason a loop-through comparison is diagnostic.

**Rev D:** `Z44`/`Z45` (74LS244) address; `Z30` (74LS243) `RD`/`WR`; `Z38` + `Z37`
(74LS243 + DDU-4-7835 delay line) for locally generated `RAS`/`MUX`/`CAS`; `Z29`/`Z31`
(74LS244) expansion-RAM data; `Z50`/`Z51` (74LS240, inverting) FDC data; `Z49` (74LS367)
printer and interrupt status; `Z34`/`Z41` (7416) open-collector drivers.

**Rev C:** no address or control buffering at all. Only `Z19`/`Z21`/`Z22` (74LS367) on RAM
data, `Z33`/`Z37`/`Z38` (74LS368) on FDC data, `Z46` (74LS367) on printer status, and
`Z47`/`Z48` (74LS38) as floppy drivers.

**On both revisions D0-D7 pass straight through J2 to J3 to J10 unbuffered** - only the RAM
and FDC sides are buffered.

## Power

Not a software-only concern. The MK4116s need **+12 V and -5 V** as well as +5 V, and the
FD1771 needs +12 V (VDD) and -5 V (VBB). A detached EI therefore needs its own supply and a
common ground with the harness before any test can run.

## Known schematic-capture issues

- **Rev C**: the `Z27` DIP12 footprint defect above; `Z30` pin 9 shorted to `37E0_READ`;
  `CSW` drives nothing; `DS1` has no driver; `INT` split into two unjoined nets.
- **Rev D**: on `Memory_Management.kicad_sch` the ground symbols for `Z29` pin 1 and `Z31`
  pin 1 - the write-buffer output enables - are drawn unwired. The PCB routes both pads to
  ground correctly, so the board is fine, but **regenerating the netlist from the schematic
  would disable all EI RAM writes.**
- Rev D's `RAM.kicad_sch` comment says "static RAM"; the parts are dynamic 4116s.
