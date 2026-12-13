# Security and safety

This firmware has no network access, reads nothing from the serial port and holds no
secrets. What can go wrong with it is physical: it is wired pin to pin to a forty-year-old
computer and can drive that computer's bus.

## What to report privately

Use GitHub's private reporting for this repository (**Security** tab, **Report a
vulnerability**, or https://github.com/RetroStack/TRS-80-Model-I-Test-Harness/security/advisories/new)
for:

- a way the firmware can damage a Model I, an Expansion Interface, the shield or the
  Arduino - two outputs driving against each other, a write to the floppy controller's
  registers at `0x37E0`-`0x37FF`, a bus that stays driven after a screen is left, the bus
  driven on an Expansion Interface's outward connector, edge connector pin 39 (Mega pin 17)
  driven;
- a problem in the build or release process that could put other code into a released
  firmware image;
- a problem in the tools of `sim/` and `scripts/`, which fetch and build code from outside
  this repository (simavr, the TRS-80 Model I library, the reference netlists).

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
is. The rules the firmware has to follow to be safe
on the bench are in [docs/constraints.md](docs/constraints.md).
