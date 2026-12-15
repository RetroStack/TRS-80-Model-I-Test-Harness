#!/usr/bin/env python3
"""Writes M1TestHarness/BoardMaps.h, the board map's layouts, from the KiCad boards.

    TRS80_KICAD=/path/to/TRS80_Model_1 python3 scripts/boardmap/gen_board_map.py

TRS80_KICAD is the folder that holds RetroStack's KiCad projects of the Model I,
each a repository of its own: M1_G (the Rev G main board), Keyboard_ALPS and
Expansion_Interface_D. Their .kicad_pcb files are read where they are.

For each board: its outline (the box around Edge.Cuts) and, for every part
the parts ledger has on it, the box around the part's courtyard and pads -
rotated as the part is placed - in steps of 2 mm from the outline's top left
corner, a byte each (the largest board is 407 mm wide). The parts are in
runs of one prefix and consecutive numbers, Z1-76, so a part's place in the
table follows from its reference and no reference is stored. Which parts the ledger has is read from the fault dictionaries
(M1TestHarness/dictionaries), so the map holds those and no others. The
header names each KiCad repository's commit.

Options:
    --check        do not write; fail if the committed BoardMaps.h or this generator
                   differs from scripts/generated.sha256, or if the manifest cannot be
                   compared - a file or the manifest missing (no KiCad boards needed; a
                   difference in another generator's files is left to
                   scripts/generated_manifest.py)
    --full-check   do not write; fail if the committed file differs from what would be
                   written (scripts/check.sh runs this when TRS80_KICAD is set)

After writing, run scripts/generated_manifest.py --write.
"""
import argparse
import math
import os
import re
import shutil
import subprocess
import sys
from pathlib import Path

# Belt and braces: the commands that run it say python3 -B; this keeps a plain python3
# from leaving __pycache__ in the repository, should it import a module of its own.
sys.dont_write_bytecode = True

REPO = Path(__file__).resolve().parents[2]
GENERATOR = "scripts/boardmap/gen_board_map.py"
OUT = REPO / "M1TestHarness" / "BoardMaps.h"
DICTIONARIES = REPO / "M1TestHarness" / "dictionaries"
CLANG_FORMAT_VERSION = "19.1.7"

# board -> (C++ name, KiCad project folder, .kicad_pcb in it, dictionary board names)
BOARDS = [
    ("MAIN", "M1_G", "KiCAD/TRS80_Model_I_G_E1.kicad_pcb", "MAIN_BOARD"),
    ("KEYBOARD", "Keyboard_ALPS", "KiCAD/TRS80_Model_I_Keyboard_ALPS_E1.kicad_pcb", "KEYBOARD"),
    ("EI", "Expansion_Interface_D", "KiCAD/TRS80_Model_I_EI_RevD.kicad_pcb",
     "EXPANSION_INTERFACE"),
]
COURTYARDS = ("F.CrtYd", "B.CrtYd")
UNIT = 2.0  # millimetres


def fail(message):
    sys.exit("gen_board_map.py: " + message)


# -- the KiCad file -----------------------------------------------------------

TOKEN = re.compile(r'\(|\)|"(?:[^"\\]|\\.)*"|[^\s()]+')


def parse(text):
    """An s-expression as nested lists of strings."""
    stack = [[]]
    for token in TOKEN.findall(text):
        if token == "(":
            stack.append([])
        elif token == ")":
            done = stack.pop()
            stack[-1].append(done)
        else:
            stack[-1].append(token[1:-1] if token.startswith('"') else token)
    return stack[0][0]


def children(node, name):
    return [c for c in node[1:] if isinstance(c, list) and c and c[0] == name]


def child(node, name):
    found = children(node, name)
    return found[0] if found else None


def numbers(node):
    return [float(v) for v in node[1:] if not isinstance(v, list)]


def layer_of(node):
    found = child(node, "layer")
    return found[1] if found else None


def shape_points(node):
    """The points that bound a line, rectangle, polygon, arc or circle."""
    kind = node[0]
    points = []
    for name in ("start", "mid", "end"):
        found = child(node, name)
        if found:
            points.append(tuple(numbers(found)[:2]))
    if kind.endswith("_circle"):
        centre, edge = child(node, "center"), child(node, "end")
        if centre and edge:
            cx, cy = numbers(centre)[:2]
            ex, ey = numbers(edge)[:2]
            r = math.hypot(ex - cx, ey - cy)
            points = [(cx - r, cy - r), (cx + r, cy + r)]
    pts = child(node, "pts")
    if pts:
        points.extend(tuple(numbers(xy)[:2]) for xy in children(pts, "xy"))
    return points


def placed(fx, fy, angle, x, y):
    """A footprint's point on the board: KiCad turns counter-clockwise, y down."""
    a = math.radians(angle)
    return (fx + x * math.cos(a) + y * math.sin(a), fy - x * math.sin(a) + y * math.cos(a))


def footprint_box(footprint):
    at = numbers(child(footprint, "at"))
    fx, fy, angle = at[0], at[1], at[2] if len(at) > 2 else 0.0
    points = []
    for node in footprint[1:]:
        if not isinstance(node, list) or not node:
            continue
        if node[0].startswith("fp_") and layer_of(node) in COURTYARDS:
            points.extend(placed(fx, fy, angle, x, y) for x, y in shape_points(node))
        elif node[0] == "pad":
            pad_at, size = child(node, "at"), child(node, "size")
            if pad_at and size:
                px, py = numbers(pad_at)[:2]
                half = max(numbers(size)[:2]) / 2
                cx, cy = placed(fx, fy, angle, px, py)
                points.extend([(cx - half, cy - half), (cx + half, cy + half)])
    if not points:
        return None
    xs, ys = [p[0] for p in points], [p[1] for p in points]
    return min(xs), min(ys), max(xs), max(ys)


def reference_of(footprint):
    for prop in children(footprint, "property"):
        if len(prop) > 2 and prop[1] == "Reference":
            return prop[2]
    text = [t for t in children(footprint, "fp_text") if len(t) > 2 and t[1] == "reference"]
    return text[0][2] if text else None


def read_board(path):
    tree = parse(path.read_text(encoding="utf-8"))
    edge = []
    for node in tree[1:]:
        if isinstance(node, list) and node and node[0].startswith("gr_") and \
                layer_of(node) == "Edge.Cuts":
            edge.extend(shape_points(node))
    if not edge:
        fail("%s: no Edge.Cuts" % path)
    outline = (min(p[0] for p in edge), min(p[1] for p in edge),
               max(p[0] for p in edge), max(p[1] for p in edge))
    boxes = {}
    for footprint in children(tree, "footprint"):
        ref = reference_of(footprint)
        box = footprint_box(footprint)
        if ref and box:
            boxes[ref] = box
    return outline, boxes


# -- what the ledger has --------------------------------------------------------

PART = re.compile(r'\{"([^"]+)", \d+, FaultDictionary::(\w+),')


def ledger_parts():
    """{dictionary board name: refs in the first order a dictionary lists them}."""
    parts = {}
    for header in sorted(DICTIONARIES.glob("Dictionary*.h")):
        for ref, board in PART.findall(header.read_text(encoding="utf-8")):
            listed = parts.setdefault(board, [])
            if ref not in listed:
                listed.append(ref)
    return parts


def natural(ref):
    match = re.match(r"([A-Za-z]*)(\d*)", ref)
    return match.group(1), int(match.group(2) or 0), ref


def commit_of(folder):
    result = subprocess.run(["git", "-C", str(folder), "rev-parse", "--short=7", "HEAD"],
                            capture_output=True, text=True)
    if result.returncode != 0:
        fail("%s is not a git checkout" % folder)
    return result.stdout.strip()


# -- the header -----------------------------------------------------------------

def units(value, up=False):
    """Millimetres in the map's steps; an end rounds up, so a part keeps its size."""
    steps = math.ceil(value / UNIT - 1e-9) if up else math.floor(value / UNIT + 1e-9)
    if not 0 <= steps <= 255:
        fail("%.1f mm does not fit a byte of %g mm steps" % (value, UNIT))
    return int(steps)


def runs_of(refs):
    """References in natural order as runs: (prefix, first, count)."""
    runs = []
    for ref in refs:
        prefix, number, _ = natural(ref)
        if runs and runs[-1][0] == prefix and runs[-1][1] + runs[-1][2] == number:
            runs[-1][2] += 1
        else:
            runs.append([prefix, number, 1])
    return runs


def write_header(kicad):
    ledger = ledger_parts()
    lines = []
    sources = []
    tables = []
    for name, folder, pcb, board in BOARDS:
        path = Path(kicad) / folder / pcb
        if not path.is_file():
            fail("no board at %s" % path)
        outline, boxes = read_board(path)
        ox, oy = outline[0], outline[1]
        refs = sorted(ledger.get(board, []), key=natural)
        missing = [r for r in refs if r not in boxes]
        if missing:
            fail("%s: no footprint for %s" % (pcb, ", ".join(missing)))
        sources.append("//   %s: %s at %s" % (name, folder, commit_of(Path(kicad) / folder)))
        runs = runs_of(refs)
        for prefix, _first, _count in runs:
            if len(prefix) > 2:
                fail("%s: prefix %s is longer than two letters" % (pcb, prefix))
        rows = []
        for ref in refs:
            x0, y0, x1, y1 = boxes[ref]
            rows.append("    {%d, %d, %d, %d},  // %s" % (units(x0 - ox), units(y0 - oy),
                                                        units(x1 - ox, True), units(y1 - oy, True),
                                                        ref))
        run_rows = ['    {"%s", %d, %d},' % (p, f, c) for p, f, c in runs]
        tables.append((name, units(outline[2] - ox, True), units(outline[3] - oy, True), rows,
                       run_rows))

    lines += [
        "// Generated by scripts/boardmap/gen_board_map.py from RetroStack's KiCad boards:",
        *sources,
        "// Do not edit: change the generator and run it again.",
        "#ifndef BOARD_MAPS_H",
        "#define BOARD_MAPS_H",
        "",
        "#include <stdint.h>",
        "",
        '#include "./FlashData.h"',
        "",
        "namespace BoardMaps {",
        "",
        "const uint8_t MM_PER_UNIT = %d;" % UNIT,
        "",
        "// A box in steps of MM_PER_UNIT from the board outline's top left corner.",
        "struct Box {",
        "  uint8_t x0;",
        "  uint8_t y0;",
        "  uint8_t x1;",
        "  uint8_t y1;",
        "};",
        "",
        "// Parts of one prefix with consecutive numbers: Z1-76 is {\"Z\", 1, 76}. A",
        "// board's boxes follow its runs, part by part.",
        "struct Run {",
        "  char prefix[3];",
        "  uint8_t first;",
        "  uint8_t count;",
        "};",
        "",
    ]
    for name, width, height, rows, run_rows in tables:
        lines += [
            "const uint8_t %s_WIDTH = %d;" % (name, width),
            "const uint8_t %s_HEIGHT = %d;" % (name, height),
            "const uint8_t %s_RUN_COUNT = %d;" % (name, len(run_rows)),
            "const Run %s_RUNS[%s_RUN_COUNT] PROGMEM = {" % (name, name),
            *run_rows,
            "};",
            "const uint8_t %s_COUNT = %d;" % (name, len(rows)),
            "const Box %s[%s_COUNT] FAR_FLASH = {" % (name, name),
            *rows,
            "};",
            "",
        ]
    lines += ["}  // namespace BoardMaps", "", "#endif  // BOARD_MAPS_H", ""]
    return formatted("\n".join(lines))


def formatted(text):
    tool = os.environ.get("CLANG_FORMAT") or shutil.which("clang-format")
    if not tool:
        fail("clang-format %s wanted (set CLANG_FORMAT)" % CLANG_FORMAT_VERSION)
    version = subprocess.run([tool, "--version"], capture_output=True, text=True).stdout
    if CLANG_FORMAT_VERSION not in version.split():
        fail("clang-format %s wanted, found %s" % (CLANG_FORMAT_VERSION, version.strip()))
    result = subprocess.run([tool, "--assume-filename=%s" % OUT], input=text, capture_output=True,
                            text=True, cwd=str(REPO))
    if result.returncode != 0:
        fail("clang-format failed: %s" % result.stderr.strip())
    return result.stdout


def main():
    parser = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    parser.add_argument("--check", action="store_true",
                        help="fail if BoardMaps.h or this generator differs from "
                             "scripts/generated.sha256 (no KiCad boards needed)")
    parser.add_argument("--full-check", action="store_true",
                        help="fail if BoardMaps.h differs from what would be written")
    args = parser.parse_args()
    if args.check:
        # The manifest's entries for the board map and this generator. A manifest that could
        # not compare at all says why on stderr and nothing on stdout; a difference in another
        # generator's files alone also ends in status 1, and is not this check's.
        manifest = str(REPO / "scripts" / "generated_manifest.py")
        result = subprocess.run([sys.executable, "-B", manifest], capture_output=True, text=True)
        if result.returncode != 0 and not result.stdout.strip():
            fail(result.stderr.strip() or "generated_manifest.py failed (exit status %d)" %
                 result.returncode)
        map_lines = [line for line in result.stdout.splitlines()
                     if line.startswith((str(OUT.relative_to(REPO)) + " ", GENERATOR + " "))]
        if map_lines:
            fail("\n".join(map_lines))
        print("gen_board_map.py: %s and %s match scripts/generated.sha256"
              % (OUT.relative_to(REPO), GENERATOR))
        return
    kicad = os.environ.get("TRS80_KICAD")
    if not kicad:
        fail("set TRS80_KICAD to the folder of the Model I's KiCad projects")
    text = write_header(kicad)
    if args.full_check:
        if not OUT.is_file() or OUT.read_text(encoding="utf-8") != text:
            fail("%s is not what scripts/boardmap/gen_board_map.py writes now from the KiCad "
                 "boards: run scripts/boardmap/gen_board_map.py, then "
                 "scripts/generated_manifest.py --write" % OUT.relative_to(REPO))
        print("gen_board_map.py: %s is current" % OUT.relative_to(REPO))
        return
    OUT.write_text(text, encoding="utf-8")
    print("gen_board_map.py: wrote %s" % OUT.relative_to(REPO))


if __name__ == "__main__":
    main()
