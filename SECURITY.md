# Security and safety

This firmware has no network access and holds no secrets. From the serial port it takes two
one-letter commands, `r` (the system report) and `?` (the list of the two), which only write
to the log: no command takes the bus, drives a pin or changes a setting. What can go wrong
with it is physical: it is wired pin to pin to a forty-year-old computer and can drive that
computer's bus.

## What to report privately

Use GitHub's private reporting for this repository (**Security** tab, **Report a
vulnerability**, or https://github.com/RetroStack/TRS-80-Model-I-Test-Harness/security/advisories/new)
for:

- a way the firmware can damage a Model I, an Expansion Interface, the shield or the
  Arduino - two outputs driving against each other; a write to `0x37E0`-`0x37FF` (the
  interface's latches and the floppy controller's registers) other than those EI Writes
  makes from `EiWriteList.h`, or one made without the operator's consent on its page
  ([docs/constraints.md](docs/constraints.md), section 14); a bus that stays driven after a
  screen is left; the bus driven on an Expansion Interface's outward connector; edge
  connector pin 39 (Mega pin 17) driven;
- a problem in the build or release process that could put other code into a released
  firmware image;
- a problem in the tools of `sim/` and `scripts/`, which fetch and build code from outside
  this repository (simavr, the TRS-80 Model I library) or run it from a checkout beside it:
  `scripts/boardsim/gen_board.py` reads the reference netlists of the hardware reference
  with that reference's own parser, `verify/netlist.py`;
- a problem with the help and board-map pages at `retrostack.github.io/h`, which Help's QR
  code and the board maps' links open, with the states of the parts in the link. They are
  RetroStack's site, not part of this repository; report them here all the same.

Please include the firmware version and build (About screen, or the first lines of the
serial log), the board revision, whether an Expansion Interface is attached, and how to
reproduce it.

Where GitHub does not offer you the private report form, send the same to
info@retrostack.org.

## What to report as an ordinary issue

Everything else, including wrong test results. A test that blames the wrong chip is a
bug, and the bug report form asks for what is needed to find it.

## Supported versions

Until the first release, `main` is the maintained version; after it, the latest release
is. The rules the firmware has to follow to be safe on the bench are in
[docs/constraints.md](docs/constraints.md). How to check that a release file is the one
this repository's release workflow built, before it is written to the Mega:
[README.md, "A release file"](README.md#a-release-file).
