# Spike: Reliable Bus Takeover Without the Hardware Fix

**Maturity: Spike.** Research with an explicit go/no-go gate. Rungs 4-6 below are unproven
hypotheses, not designs. Nothing here may be depended on by a document tagged Ready to build.

> **Go/no-go gate.** Rung 5 ships only if the corruption-rate measurement (rung 0) shows a
> statistically meaningful improvement over the stock sequence across at least 200
> acquisitions on at least one machine. If it does not, the honest answer is the hardware
> fix.

Prerequisite reading: [../constraints.md](../constraints.md) sections 1, 2 and 17, and
[../architecture/bus-acquisition.md](../architecture/bus-acquisition.md).

## The question

Screen printers took the bus with `TEST*` on unmodified machines. Can the harness do the same
without the hardware fix?

## The answer: the screen printers did not solve it

They had a use case that did not require solving.

`TESTMod.md`'s own screen-printer section says these devices used `TEST*` to dump video RAM
and that "under the original flawed design, this occasionally would cause instability".
That is the answer, not a lead.

The structural reason is the arithmetic in
[bus-acquisition.md](../architecture/bus-acquisition.md#why-the-count-matters-more-than-anything-else).
A screen dump is **one** operator-initiated acquisition with a human standing at the
machine. At p = 0.25 that succeeds 75% of the time, and the recovery is pressing reset.
An unattended run-all is `(1-p)^N` over dozens of acquisitions. The screen printer never
had this problem.

The RetroStack Screen Printer project cannot settle the question either: in
`Screen Printer/Screen_Printer/Screen_Printer.kicad_sch`, every hierarchical pin of the
card-edge sheet - `~TEST`, `~WAIT`, `~INT`, `~RAS`, `~CAS`, `MUX`, `~RD`, `~WR`, `~IN`,
`~OUT` - is a one-pin net with nothing attached, and `Screen_Printer.kicad_pcb` is a 50-byte
stub. There is no bus-idle gate in the logic that is drawn. It does wire `TEST*`, `WAIT*`
and `INT*`, and drives the bus through 74LS241/74LS367 buffers sequenced by a 74LS74 chain.

## The flaw, at netlist level

From RetroStack's Rev G recreation (`M1_G/KiCAD`):

- `M1_G/KiCAD/CPU.kicad_sch`: the Z80 is `Z40`. Pin 25 (`~BUSRQ`) sits on net `~TEST`.
  **Pin 23 (`~BUSACK`) is unconnected** - it goes nowhere on the entire board.
- `M1_G/KiCAD/CPUGating.kicad_sch`: `~TEST` drives `Z52` (74LS04) whose output enables the
  isolation buffers `Z22`, `Z38`, `Z39`, plus `Z72` pin 1 and `Z55` pin 15. Separately
  `Z53` (74LS132) derives `~DBIN`/`~DBOUT`.

So the buffers drop roughly one gate delay after `TEST*` asserts, while the Z80 continues to
the end of its current machine cycle. That window is the corruption.

**BUSAK is not on the 40-pin edge connector at all.** No peripheral - in 1978 or now - could
gate on it. And there is no trace-free way to make the buffers wait: `Z52` and the Z80's
BUSRQ input both switch near the same threshold, so slew-rate tricks on `~TEST` cannot make
the CPU see it first without adding a Schmitt stage, which is itself a hardware
modification. **Software is the only trace-free option.**

## The hardware fix is smaller than it sounds

Worth stating plainly, because "I do not want to cut my board" is the real objection and it
largely does not apply.

The fix re-sources **two** gating inputs - `Z52` pin 3 and `Z53` pin 4 - from `Z40` pin 23
(`/BUSACK`) instead of from `~TEST`. `/BUSACK` is active-low with the same polarity, drives
only two LS loads, and idles high before the CPU initialises, so the substitution is
electrically clean.

**On a socketed board that is two lifted IC legs and one two-ended jumper. No trace cut, and
fully reversible.** `TESTMod.md` describes a trace cut because it assumes a soldered board.

## The ladder

| # | Rung | Expected effect | Effort | Proven? |
| --- | --- | --- | --- | --- |
| 0 | Measure first | None by itself; **gates every rung below** | Low | It *is* the proof |
| 1 | One acquisition per contiguous block | Largest single win: N from ~30 to a handful | Low | Arithmetic yes; the trade is not |
| 2 | ROM-checksum validity canary and retry | Effective p becomes p^k | Low | Yes |
| 3 | Persist-as-you-go and resume | Removes the need for p to be low | Low-med | Yes |
| 4 | Quiescence gating | Narrows the window; **cannot close it** | Low | **No** |
| 5 | WAIT-stall then take | Should eliminate the write-corruption class | Medium | **No - this is the spike** |
| 6 | BUSAK observation lead | Instrumentation that makes rung 5 falsifiable | Medium | Partially |
| 7 | The hardware fix | p to approximately zero | Medium, reversible | Yes |

Rungs 1-3 are designed in
[bus-acquisition.md](../architecture/bus-acquisition.md) and are not repeated here. Rung 0
is the corruption-rate test already listed in [../test-catalog.md](../test-catalog.md);
reference it rather than duplicating its description.

## Rung 0: the measurement, in detail

This is the whole gate, and it costs about a day.

```
Choose the canary: 256 bytes of free RAM, from the size HW Detection found or from
MEMSIZ (40B1-40B2) - 6000-60FF on 16K, A000-A0FF on 48K. Never 4000-42FF (the ROM's
own variables), never the stack (from about 4A bytes below MEMSIZ: 7FB5 on 16K, FFB5
on 48K), never video RAM.
Fill it with a pattern once, under the bus.
Repeat N times (N >= 200):
    acquire TEST*
    verify ROM checksum                    // takeover validity
    verify the canary pattern              // data corruption
    release
    delay 5 ms                             // let the CPU run
    listen for the ROM's keyboard scan     // still running (Presence.h)
Report: acquisitions, ROM failures, canary failures, liveness failures, still-alive.
```

**Where the canary goes.** An earlier revision filled `7F00-7FFF`, "above the Level II idle
loop's working set". On a 16K machine that is where the ROM keeps its stack, so every
takeover would have counted the ROM's own pushes as corruption and condemned every machine.
RetroStack's TRS-80 Model I emulator (`trs80` 0.3.0, Level II 1.3), run from a scratch
folder, shows it - at the `READY` prompt, then after 200 ms with the pattern in place (each
reply's status line, the screen it echoes and the CPU's further lines left out):

```sh
P=$(python3 -c 'print("55" * 256)')
trs80 tool --preset base-16k '{"tool":"trs80_state","what":["cpu"]}' \
  '{"tool":"trs80_mem","addr":"0x40B1","len":2,"as":"u16"}' \
  "{\"tool\":\"trs80_mem\",\"addr\":\"0x7F00\",\"data\":\"$P\"}" \
  '{"tool":"trs80_run","ms":200}' '{"tool":"trs80_mem","addr":"0x7F00","len":256,"as":"rle"}' \
  '{"tool":"trs80_state","what":["cpu"]}'
```

```text
PC=03E6 SP=7FB5 AF=0193 BC=0100 DE=4015 HL=4036 IX=4015 IY=FFFF I=00 R=10 IM=0 IFF1=0 halted=0
7FFF
7F00: 55 *181
7FB5: 7D
7FB6: B6
7FB7: 55 *73
PC=BD17 SP=7FB7 AF=0080 BC=3880 DE=3D00 HL=403D IX=4015 IY=FFFF I=00 R=53 IM=0 IFF1=1 halted=0
```

The stack is at `7FB5`, `4A` bytes below `MEMSIZ` `7FFF`; the pattern there is gone, and
the Z80 has run off into `BD17`, where a 16K machine has no memory. Where it goes differs
from run to run (another run of the same call ended at `B9BE`, with ten bytes of
`7FB5-7FC0` changed). The same call at `0x6000` leaves `6000: 55 *256` and the Z80 at the
prompt (`PC=03CF SP=7FB5`); with `--preset ei-48k` and `0xA000` the prompt has `SP=FFB5`,
`MEMSIZ` is `FFFF`, and `A000: 55 *256` is kept.

**Liveness is not `SYS_RES*`.** That line goes LOW for a RESET press, the power-on delay and
a moment when the Z80 halts, and stays HIGH for a Z80 that has gone astray
([constraints.md section 25](../constraints.md#25-sys_res-is-an-output-of-the-main-board)).
What says the machine still runs is its ROM heard once the bus is given back: the keyboard
scan the bus check listens for (`Presence.h`).

**Run it in three configurations and diff them: stock, quiescence-gated, WAIT-stalled.**
That single comparison is the entire justification for or against rungs 4 and 5. Report the
measured rate per machine, since it is the number that qualifies every other result.

## Rung 4: quiescence gating, and its ceiling

Poll the bus for an idle moment and assert `TEST*` only then.

All of `RD*`, `WR*`, `IN*`, `OUT*`, `RAS*`, `CAS*`, `MUX`, `INT_ACK*` and `SYS_RES*` are
inputs after `Model1::begin()` and genuinely readable from the live bus, so this is
mechanically available today with no library change.

**The ceiling is hardware, not effort.** `~M1`, `~MREQ` and `~IORQ` never leave the CPU
sheet, and `~RFSH` is unconnected. So the only observable condition is "no strobe is
asserted right now", which is **weaker than "at an instruction boundary"** - multi-byte
instructions have inter-byte gaps where the strobes are high while the CPU is still
mid-instruction. A poll landing in such a gap looks quiescent and is not. No amount of
firmware closes that gap.

Two implementation notes:

- The check must run **before** `_setTestSignal(true)`. The existing `asmWait(16)` runs
  *after* assertion, when the buffers have already dropped; it settles signal levels and
  cannot wait for a safe CPU state.
- The AVR's sample-to-assert latency is a meaningful fraction of the gap being aimed at, so
  expect a modest improvement at best. This rung is a weaker version of rung 5 and is not
  worth building on its own.

## Rung 5: WAIT-stall then take

The hypothesis worth testing. `WAIT*` is edge-connector pin 33 straight to Z80 pin 24 with a
pull-up and no other load, and the Model I inserts no wait states of its own - so asserting
it is unambiguous. `activateWaitSignal()` / `deactivateWaitSignal()` already exist.

```
1. activateWaitSignal();        // CPU freezes within one machine cycle
2. wait ~4 us
3. read WR and OUT (still inputs)
   if either is LOW -> a write is frozen mid-flight:
       deactivateWaitSignal(); back off ~10 us; retry (bounded)
4. activateTestSignal();        // buffers cut, CPU frozen and not writing
5. deactivateWaitSignal();      // CPU completes its cycle, then honours BUSRQ and floats
6. proceed
```

Three non-obvious points that must survive into any implementation:

- **The release in step 5 is load-bearing.** On a *modified* board, holding `WAIT` means the
  CPU never completes its cycle and never grants BUSAK - a deadlock. Releasing lets it
  finish and grant. The sequence must therefore work on both modified and unmodified
  machines.
- **Keep the stall under about 8 us.** If the CPU freezes inside a memory cycle, `RAS` is
  held low for the whole stall, against the 4116's 10 us maximum. Until 2.1.0 `asmWait()`
  could not express a delay beyond ~64 us; since then it reaches 16.4 ms
  ([constraints.md section 17](../constraints.md#17-asmwait-took-8-bits-until-210)), and
  `delayMicroseconds()` further - so this budget must be respected deliberately.
- **It does not fix the read case.** If the frozen cycle is an opcode fetch, cutting the
  buffers leaves the CPU latching a floating bus. A plausible explanation for why the stock
  sequence works most of the time is that bus capacitance holds the correct value long
  enough. Which also implies that **driving a benign value during that window would make
  reads worse, not better** - do not do it.

**Step 4 is refused as written.** Since library 2.2.0 `activateTestSignal()` refuses while
this board holds `WAIT*` ("WAIT* is active and the CPU cannot give up the bus"), which is
right for a board with the hardware fix and is exactly the state step 4 is in. Step 4
therefore needs `TEST*` asserted raw, through `Model1LowLevel` - a hold that
[constraints.md section 5](../constraints.md#5-who-refreshes-dram-and-when) has to list and
`scripts/check.sh` rule 14 allow, with the refresh armed by hand - or a library change: an
explicit opt-in to take the bus while `WAIT*` is held (`TODO.md`, "For the library").
Record which before rung 0's WAIT-stalled configuration is built.

`TODO.md` lists `activateWaitSignal()` under "For the library", so this rung doubles as that
function's acceptance test.

## Rung 6: BUSAK observation

A clip lead from `Z40` pin 23 to a free Arduino pin, so the harness can see when the CPU
actually released the bus.

- **Use Mega pin 20 or 21** (external interrupts INT1/INT0) when no I2C display is fitted;
  that gives the edge interrupt a timed "wait for BUSAK" needs. Otherwise poll pin 7.
  **Do not use pin 53**, although an earlier revision recommended it: it is the AVR's SPI
  `SS` pin, BUSAK is active-low, and an `SS` input pulled low takes the display and SD card
  off the bus.
  **Do not use pins 5 or 6** - they are tied to ground; see
  [constraints.md section 6](../constraints.md#6-there-is-no-spare-hardware-uart).
- **This is instrumentation, not mitigation.** The corruption happens at assertion;
  observing the release afterwards prevents nothing. Its value is that it replaces the
  library's blind `asmWait(16)` with a verified wait, and it gives rung 5 an oracle - a
  direct answer to "did the CPU actually release cleanly this time" rather than inferring it
  from a canary.
- **It is not a light modification.** BUSAK is not on the edge connector and there is no
  spare contact to route it through, so this means soldering at the Z80 socket and running a
  wire out of the case. That is not obviously less invasive than the two-lifted-legs fix in
  rung 7, which is confined to the CPU area and needs no wire to leave the machine.

## Open questions

- Does rung 5 actually help? Only rung 0 can answer.
- How much does rung 4 add on top of rung 5, if anything?
- What is the real per-machine spread of `p`? No per-machine figure is measured; up to
  library 1.4.0 `TESTMod.md` gave 70-80%, without a source.
- Does the Model I's own bus capacitance behave as hypothesised during a truncated read?
