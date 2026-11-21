# Changelog

Newest entry first. Versions follow `major.minor.revision`: revision for additions and
non-breaking changes, minor for breaking changes, major for rewrites.

## 1.1.0 - 21 November 2026 - Codebase sweep: safety, correctness, cleanup and supportability

Outcome of a full audit of the firmware, its documentation and its build. The work lands in
phases and this entry grows with each one.

### Build and repository

- Added this changelog. The firmware version is now 1.1.0; it had read 1.0.0 since the first
  screen-based build, below the 1.0.10 of the serial tool it replaced.
- `.gitignore` now describes this project (build output, editor files) instead of a KiCad
  board; removed the stock PlatformIO placeholder READMEs and the unused funding placeholders.
