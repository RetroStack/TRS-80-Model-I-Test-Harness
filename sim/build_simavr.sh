#!/bin/sh
# Builds the AVR simulator the simulated bench runs the firmware in.
#
#   sh sim/build_simavr.sh
#
# simavr (https://github.com/buserror/simavr, GPL v3) is fetched at a pinned
# commit into sim/build/, which git ignores, and its simulator library is
# compiled for the ATmega2560 alone with the host's C compiler. Nothing of it
# is copied into this repository, and nothing of it is linked into the
# firmware: it only runs the firmware image on the PC.
#
# Needs: git, a C compiler (cc), ar, and the AVR register headers that come
# with PlatformIO's toolchain (override with AVR_INCLUDE).
set -eu

SIMAVR_URL="https://github.com/buserror/simavr.git"
# Its tag is named beside it and in docs/simulated-bench.md (scripts/check.sh,
# rule 21); the version the simulator states is asked of the checkout.
SIMAVR_COMMIT="f44723e8c42431136d5b4de81f789ded56d7e8fa" # v1.8

cd "$(dirname "$0")"
build="$(pwd)/build"
source="$build/simavr-src"
out="$build/simavr"
avr_include="${AVR_INCLUDE:-$HOME/.platformio/packages/toolchain-atmelavr/avr/include}"

if [ ! -f "$avr_include/avr/iom2560.h" ]; then
  echo "No AVR headers at $avr_include (run a PlatformIO build once, or set AVR_INCLUDE)." >&2
  exit 1
fi

if [ ! -d "$source/.git" ]; then
  mkdir -p "$build"
  git clone --quiet "$SIMAVR_URL" "$source"
fi
# The checkout has to come from the pinned repository and be the pinned
# commit with nothing changed: the bench is only as true as its simulator.
if [ "$(git -C "$source" remote get-url origin)" != "$SIMAVR_URL" ]; then
  echo "$source is not a clone of $SIMAVR_URL: remove it to fetch it again." >&2
  exit 1
fi
if [ "$(git -C "$source" rev-parse HEAD)" != "$SIMAVR_COMMIT" ]; then
  git -C "$source" fetch --quiet origin
  git -C "$source" checkout --quiet "$SIMAVR_COMMIT"
fi
if [ -n "$(git -C "$source" status --porcelain --untracked-files=no)" ]; then
  echo "$source has local changes: remove it to fetch it again." >&2
  exit 1
fi
# The tag of the pinned commit, or the tag before it and how far past it
# (simavr's own Makefile names that tag alone); without tags, the commit.
version="$(git -C "$source" describe --tags --always)"

rm -rf "$out"
mkdir -p "$out/include/avr-headers" "$out/obj"

# Only avr/ of the AVR headers may be seen: next to it lie a stdint.h and a
# stdlib.h that are not the host's.
ln -s "$avr_include/avr" "$out/include/avr-headers/avr"

# What simavr's own Makefile generates: which cores exist (one does), and the
# version, which a VCD trace's header names.
cat >"$out/include/sim_core_config.h" <<CONFIG
#ifndef __SIM_CORE_CONFIG_H__
#define __SIM_CORE_CONFIG_H__
#define CONFIG_MEGA2560 1
#define CONFIG_SIMAVR_VERSION "$version"
#endif
CONFIG
cat >"$out/include/sim_core_decl.h" <<'DECL'
#ifndef __SIM_CORE_DECL_H__
#define __SIM_CORE_DECL_H__
#include "sim_core_config.h"
extern avr_kind_t mega2560;
extern avr_kind_t * avr_kind[];
#ifdef AVR_KIND_DECL
avr_kind_t * avr_kind[] = { &mega2560, NULL };
#endif
#endif
DECL

# The simulator without its command line and without its ELF loader, which
# needs libelf: the bench loads the firmware as Intel hex. Two functions of
# the loader are still referenced and get an empty stand-in.
cat >"$out/obj/no_elf.c" <<'STUB'
struct elf_firmware_t;
int elf_read_firmware(const char *file, struct elf_firmware_t *firmware) {
  (void)file;
  (void)firmware;
  return -1;
}
void sim_default_mcu(struct elf_firmware_t *firmware, const char *file) {
  (void)firmware;
  (void)file;
}
STUB
for file in "$source"/simavr/sim/*.c "$source/simavr/cores/sim_mega2560.c" "$out/obj/no_elf.c"; do
  case "$(basename "$file")" in
    run_avr.c | sim_elf.c | sim_dwarf.c) continue ;;
  esac
  cc -c -O2 -std=gnu99 -w -DNO_COLOR \
    -I"$out/include" -I"$source/simavr/sim" -I"$source/simavr/cores" \
    -I"$out/include/avr-headers" \
    "$file" -o "$out/obj/$(basename "$file" .c).o"
done
ar rcs "$out/libsimavr.a" "$out"/obj/*.o

# The headers the bench includes.
cp "$source"/simavr/sim/*.h "$out/include/"
# Which commit this is, for run.sh to notice a new pin.
echo "$SIMAVR_COMMIT" >"$out/COMMIT"
echo "simavr $version built: $out/libsimavr.a"
