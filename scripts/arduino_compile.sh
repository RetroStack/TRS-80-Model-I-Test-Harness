#!/bin/sh
# The one arduino-cli command that builds the firmware for a display. The
# build workflow's Arduino IDE legs and the images a release publishes are
# both built with it (.github/workflows/build.yml, release.yml), so what is
# published is compiled as what was checked for warnings.
#
#   M1_LIBRARY_REF=<commit> sh scripts/arduino_compile.sh <display> <build id> <build path>
#
#   <display>     a display of M1TestHarness/config.h, without its prefix
#                 HARNESS_DISPLAY_: ST7796, SH1106, ...
#   <build id>    HARNESS_BUILD_ID, which the boot log and the About screen
#                 show: the commit (git describe), or a release's tag
#   <build path>  where arduino-cli writes M1TestHarness.ino.hex and .elf;
#                 a relative path is taken from the repository's root
#
# M1_LIBRARY_REF is the TRS-80 Model I library's commit, as platformio.ini
# pins it; its first 12 digits are HARNESS_LIBRARY_ID, which the boot line and
# the report show. .github/actions/arduino-setup reads it there, sets it, and
# checks that commit out into .ci-libraries; the other libraries are those
# arduino-cli installed.
#
# The warnings are the PlatformIO build's (-Wall -Wextra -Wshadow, minus unused
# parameters; --warnings all gives the first two). arduino-cli cannot limit
# -Werror to the sketch, and the libraries and the core are not warning-free:
# build.yml keeps what this prints and fails a leg on a warning in the
# sketch's own files. The warning flags do not change the code generated.
set -eu

if [ "$#" -ne 3 ]; then
  echo "usage: M1_LIBRARY_REF=<commit> $0 <display> <build id> <build path>" >&2
  exit 2
fi
library_id="$(printf '%.12s' "${M1_LIBRARY_REF:?the TRS-80 Model I library commit}")"
flags="-Wshadow -Wno-unused-parameter -DHARNESS_DISPLAY=HARNESS_DISPLAY_$1"
flags="$flags -DHARNESS_BUILD_ID=\"$2\" -DHARNESS_LIBRARY_ID=\"$library_id\""

cd "$(dirname "$0")/.."
exec arduino-cli compile --fqbn arduino:avr:mega --warnings all \
  --build-property "compiler.cpp.extra_flags=$flags" \
  --libraries .ci-libraries --build-path "$3" M1TestHarness
