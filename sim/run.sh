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
#   sh sim/run.sh --hex                 only say which image a run takes, and
#                                       print its path (sim/selftest.sh)
#
# -v, -l, -L, --build and --hex may stand anywhere. The firmware image is the
# file named by FIRMWARE_HEX. Without it, it is PlatformIO's: that of
# mega2560_ci (the library at its pinned commit) when it is the only one or
# the newer, else that of mega2560 (your library checkout) - build it first,
# pio run -e mega2560_ci. The first line names the image, the environment it
# was built in and when. The bench's exit status is 0 when every scenario
# passed or was skipped, 1 when one failed and 2 when it could not start -
# simavr or the bench not built, or no image, included.
set -eu

cd "$(dirname "$0")/.."

# -v, -l and -L go on to the bench (see sim/bench.cpp); short and long name the sets.
options=""
scenarios=""
build_only=false
hex_only=false
for argument in "$@"; do
  case "$argument" in
    -v | -l | -L) options="$options $argument" ;;
    --build) build_only=true ;;
    --hex) hex_only=true ;;
    short) scenarios="$scenarios $(echo sim/scenarios/short/*.scn)" ;;
    long) scenarios="$scenarios $(echo sim/scenarios/long/*.scn)" ;;
    -*)
      echo "run.sh: unknown option $argument (-v, -l, -L, --build, --hex)" >&2
      exit 2
      ;;
    *) scenarios="$scenarios $argument" ;;
  esac
done

# The firmware image (see above): sets hex, and env to the PlatformIO
# environment that built it, or nothing when the path does not say. Exits 2
# when there is no image.
firmware_image() {
  chosen=""
  if [ -n "${FIRMWARE_HEX:-}" ]; then
    hex="$FIRMWARE_HEX"
  else
    hex=.pio/build/mega2560_ci/firmware.hex
    own=.pio/build/mega2560/firmware.hex
    if [ -f "$own" ] && { [ ! -f "$hex" ] || [ "$own" -nt "$hex" ]; }; then
      hex="$own"
    elif [ -f "$hex" ] && [ -f "$own" ]; then
      chosen=", newer than mega2560's"
    elif [ -f "$hex" ]; then
      chosen=", the only image PlatformIO has built"
    fi
  fi
  case "$hex" in
    .pio/build/*/firmware.hex | */.pio/build/*/firmware.hex)
      env="$(basename "$(dirname "$hex")")"
      ;;
    *) env="" ;;
  esac
  if [ ! -f "$hex" ]; then
    echo "No firmware image at $hex (pio run -e mega2560_ci, or set FIRMWARE_HEX)." >&2
    exit 2
  fi
}

# What a run says first about its image, and a warning when a source is newer.
report_image() {
  if [ -n "$env" ]; then
    echo "Firmware image $hex ($env$chosen), built $(date -r "$hex" '+%Y-%m-%d %H:%M:%S')"
  else
    echo "Firmware image $hex, built $(date -r "$hex" '+%Y-%m-%d %H:%M:%S')"
  fi
  newer="$(find M1TestHarness src -type f -newer "$hex" -print 2>/dev/null | head -n 1)"
  if [ -n "$newer" ]; then
    rebuild="rebuild it"
    if [ -n "$env" ]; then
      rebuild="rebuild it (pio run -e $env)"
    fi
    echo "warning: $newer is newer than the image; $rebuild" >&2
  fi
}

# --hex: the image a run would take, said on stderr and its path on stdout.
if [ "$hex_only" = true ]; then
  firmware_image
  report_image >&2
  echo "$hex"
  exit 0
fi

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

firmware_image
report_image

if [ -z "$scenarios" ]; then
  scenarios="$(echo sim/scenarios/short/*.scn sim/scenarios/long/*.scn)"
fi
# shellcheck disable=SC2086
exec "$bench" "$hex" $scenarios $options
