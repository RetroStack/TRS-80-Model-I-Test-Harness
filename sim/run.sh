#!/bin/sh
# Builds the simulated bench and runs scenarios on the firmware image.
#
#   sh sim/run.sh                       every scenario in sim/scenarios
#   sh sim/run.sh short                 the short set (sim/scenarios/short)
#   sh sim/run.sh long                  the long set (sim/scenarios/long)
#   sh sim/run.sh path/to/a.scn ...     these scenarios
#   sh sim/run.sh -v ...                with the monitors' report
#   sh sim/run.sh -l ...                with the whole serial log
#   sh sim/run.sh -L ...                each scenario's whole log in sim/build/logs
#   sh sim/run.sh --build               only build the bench
#
# -v, -l, -L and --build may stand anywhere. The firmware image is
# .pio/build/mega2560/firmware.hex, or the file named by FIRMWARE_HEX. Build it
# first: pio run -e mega2560. The bench's exit status is 0 when every scenario
# passed or was skipped, 1 when one failed and 2 when it could not start -
# simavr or the bench not built included.
set -eu

cd "$(dirname "$0")/.."

# -v, -l and -L go on to the bench (see sim/bench.cpp); short and long name the sets.
options=""
scenarios=""
build_only=false
for argument in "$@"; do
  case "$argument" in
    -v | -l | -L) options="$options $argument" ;;
    --build) build_only=true ;;
    short) scenarios="$scenarios $(echo sim/scenarios/short/*.scn)" ;;
    long) scenarios="$scenarios $(echo sim/scenarios/long/*.scn)" ;;
    -*)
      echo "run.sh: unknown option $argument (-v, -l, -L, --build)" >&2
      exit 2
      ;;
    *) scenarios="$scenarios $argument" ;;
  esac
done

# simavr is built again when it is missing or pinned to another commit.
wanted="$(sed -n 's/^SIMAVR_COMMIT="\([0-9a-f]*\)".*/\1/p' sim/build_simavr.sh)"
built="$(cat sim/build/simavr/COMMIT 2>/dev/null || true)"
if [ ! -f sim/build/simavr/libsimavr.a ] || [ "$built" != "$wanted" ]; then
  sh sim/build_simavr.sh || exit 2
fi

# The bench is rebuilt when one of its sources or a board model is newer.
bench=sim/build/bench
if [ ! -x "$bench" ] || [ -n "$(find sim/bench.cpp sim/*.h test/support/boardsim \
  M1TestHarness/EiWriteList.h sim/build/simavr/libsimavr.a -newer "$bench" -print 2>/dev/null |
  head -n 1)" ]; then
  # CXXFLAGS adds to the flags, e.g. for a check with the sanitizers, which
  # stop at their first report as [env:native_asan]'s do:
  #   CXXFLAGS="-fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer" \
  #     sh sim/run.sh --build
  # (without -fno-sanitize-recover=all the undefined-behaviour sanitizer
  # prints its report and the bench runs on, and can still exit 0; a bench
  # built so stays until a source changes: remove sim/build/bench to go back).
  c++ -std=gnu++11 -O2 -Wall -Wextra -Werror ${CXXFLAGS:-} \
    -I sim -isystem sim/build/simavr/include -I test/support \
    sim/bench.cpp sim/build/simavr/libsimavr.a -o "$bench" || exit 2
fi

if [ "$build_only" = true ]; then
  exit 0
fi

hex="${FIRMWARE_HEX:-.pio/build/mega2560/firmware.hex}"
if [ ! -f "$hex" ]; then
  echo "No firmware image at $hex (pio run -e mega2560, or set FIRMWARE_HEX)." >&2
  exit 2
fi
echo "Firmware image $hex, built $(date -r "$hex" '+%Y-%m-%d %H:%M:%S')"
newer="$(find M1TestHarness src -type f -newer "$hex" -print 2>/dev/null | head -n 1)"
if [ -n "$newer" ]; then
  echo "warning: $newer is newer than the image; rebuild it (pio run -e mega2560)" >&2
fi

if [ -z "$scenarios" ]; then
  scenarios="$(echo sim/scenarios/short/*.scn sim/scenarios/long/*.scn)"
fi
# shellcheck disable=SC2086
exec "$bench" "$hex" $scenarios $options
