#!/usr/bin/env python3
"""Writes a board model for test/support/boardsim/BoardSim.h from a KiCad netlist.

    TRS80_M1_INFO=/path/to/TRS80_M1_Info \\
      python3 scripts/boardsim/gen_board.py revg

The netlists are those of RetroStack's hardware reference (TRS80_M1_Info,
netlists/exports/<board>.net); they are read where they are and not copied
into this repository. Its parser, verify/netlist.py, is used as it is. The
reference is https://github.com/RetroStack/TRS-80-Model-I-Info, cloned at the
commit docs/README.md names (CONTRIBUTING.md, "Checkouts outside this
repository").

What comes out is data, not code: every net, every part, and every part
broken into the elements parts.py describes, with the net each of their pins
is on. The engine interprets it. Nothing about how the board behaves is
written here by hand except what a part type does (parts.py).

Options:
    --check        do not write; fail if a committed board or this generator
                   differs from scripts/generated.sha256, or if the manifest
                   cannot be compared - a file or the manifest missing (no
                   reference needed; a difference in another generator's files
                   is left to scripts/generated_manifest.py)
    --full-check   do not write; fail if the committed file differs from what
                   would be written (scripts/check.sh uses this with the reference)

After writing, run scripts/diagnosis/gen_dictionary.py (the boards are among its
sources) and then scripts/generated_manifest.py --write.
"""
import argparse
import hashlib
import os
import re
import importlib.util
import subprocess
import sys
from pathlib import Path

# Belt and braces: the commands that run it say python3 -B; this keeps a plain python3
# from leaving __pycache__ beside parts.py, which it imports.
sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parent))
sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import clang_format_tool  # noqa: E402
import parts  # noqa: E402

REPO = Path(__file__).resolve().parents[2]
GENERATOR = "scripts/boardsim/gen_board.py"
OUT_DIR = REPO / "test" / "support" / "boardsim" / "boards"

# board key -> (netlist file, C++ namespace, title)
#
# The Japanese board is jap20 alone: the reference finds jap20.net and jap50.net
# electrically identical, and BoardRevision.h takes TEC 20 and 50 for one board.
# kbadapter is the Tandy-to-TEC keyboard adapter, which puts the ALPS keyboard
# on a Japanese board: the reference has no netlist of that board's own keyboard.
BOARDS = {
    "reva": ("reva.net", "BoardRevA", "Model I main board, Rev A"),
    "revd": ("revd.net", "BoardRevD", "Model I main board, Rev D"),
    "reve": ("reve.net", "BoardRevE", "Model I main board, Rev E"),
    "revg": ("revg.net", "BoardRevG", "Model I main board, Rev G"),
    "jap20": ("jap20.net", "BoardJap20", "Japanese main board, TEC 20"),
    "alps": ("alps.net", "BoardAlps", "ALPS keyboard"),
    "kbadapter": ("kbadapter.net", "BoardKbAdapter", "Keyboard adapter, Tandy to TEC"),
    "ei": ("ei.net", "BoardEi", "Expansion Interface"),
}

RAIL_LEVEL = {"+5V": "NET_HIGH", "GND": "NET_LOW"}


def fail(message):
    sys.exit("gen_board.py: " + message)


def load_netlist(file_name):
    info = os.environ.get("TRS80_M1_INFO")
    if not info:
        fail("set TRS80_M1_INFO to the checkout of the TRS80_M1_Info reference")
    parser_path = Path(info) / "verify" / "netlist.py"
    if not parser_path.is_file():
        fail("no netlist parser at %s: is TRS80_M1_INFO the TRS80_M1_Info checkout?" % parser_path)
    # The reference's own parser, loaded from that file: put first on
    # sys.path, any module of its folder would shadow one of ours.
    spec = importlib.util.spec_from_file_location("trs80_m1_info_netlist", str(parser_path))
    module = importlib.util.module_from_spec(spec)
    try:
        spec.loader.exec_module(module)
    except Exception as error:  # noqa: BLE001 - whatever it raises, say where
        fail("the netlist parser at %s does not load: %s" % (parser_path, error))
    Netlist = module.Netlist

    path = Path(info) / "netlists" / "exports" / file_name
    if not path.is_file():
        fail("no netlist at %s" % path)
    data = path.read_bytes()
    return Netlist(data.decode("utf-8")), hashlib.sha256(data).hexdigest()


def natural(ref):
    match = re.match(r"([A-Za-z_]*)(\d*)(.*)", ref)
    return (match.group(1), int(match.group(2) or 0), match.group(3))


def c_string(text):
    """A C string literal. A value may run over several lines in the schematic."""
    text = " ".join(text.split())
    return '"%s"' % text.replace("\\", "\\\\").replace('"', '\\"')


def farads(value):
    """A capacitor's value in farads, or None when it is not a plain number."""
    match = re.fullmatch(r"\s*([0-9.]+)\s*([pnu\u00b5m]?)F?\s*", value)
    if not match:
        return None
    scale = {"": 1, "p": 1e-12, "n": 1e-9, "u": 1e-6, "\u00b5": 1e-6, "m": 1e-3}[match.group(2)]
    return float(match.group(1)) * scale


def period_code(nanoseconds):
    """A one-shot's period as (flags, param): param * 10^flags nanoseconds."""
    exponent, mantissa = 0, float(nanoseconds)
    while round(mantissa) > 255:
        mantissa /= 10
        exponent += 1
    return exponent, int(round(mantissa))


def ohms(value):
    """A resistor's value in ohms, or None when it is not a plain number."""
    match = re.fullmatch(r"\s*([0-9.]+)\s*([kKmMrR]?)\s*", value)
    if not match:
        return None
    scale = {"": 1, "r": 1, "k": 1e3, "m": 1e6}[match.group(2).lower()]
    return float(match.group(1)) * scale


class Model:
    def __init__(self, netlist, board_key):
        self.nl = netlist
        self.board_key = board_key
        self.net_names = [""] + [net["name"] for net in netlist.nets]
        self.net_index = {name: i for i, name in enumerate(self.net_names)}
        self.net_flags = ["NET_PLAIN"] * len(self.net_names)
        self.pulls = {}  # net index -> set of "UP"/"DOWN"
        self.pull_owners = []  # (net index, part index, pin on the net, "UP"/"DOWN")
        for name, level in RAIL_LEVEL.items():
            if name in self.net_index:
                self.net_flags[self.net_index[name]] = level
        self.refs = sorted(netlist.comps, key=natural)
        self.part_index = {ref: i for i, ref in enumerate(self.refs)}
        self.simulated = set()
        self.pins = []      # (net index, package pin number)
        self.elements = []  # (kind, flags, param, part index, first pin, pin count)
        self.links = []     # (net a, net b, part index, pair id, closed)
        self.connectors = {}
        self.series_candidates = []  # (ref, net a, net b, pair): between two signal nets
        self.crystal_nets = set()
        for ref in self.refs:
            lib = netlist.comps[ref]["lib"]
            if lib and lib[1] == parts.CRYSTAL_LIBRARY_PART:
                self.crystal_nets.update(self.net(ref, pin) for pin in (1, 2))
        self.crystal_nets.discard(0)
        for ref in self.refs:
            self.add_part(ref)
        self.add_series_resistors()

    # -- lookups -----------------------------------------------------------

    def net(self, ref, pin):
        name = self.nl.net_of(ref, pin)
        return self.net_index[name] if name is not None else 0

    def lib_pins(self, ref):
        lib = self.nl.comps[ref]["lib"]
        return self.nl.libparts.get(lib, {}) if lib else {}

    def pin_named(self, ref, name):
        for number, (pin_name, _type) in self.lib_pins(ref).items():
            if pin_name == name:
                return int(number)
        fail("%s (%s) has no pin named %s" % (ref, self.nl.value(ref), name))

    def rail_of(self, net):
        return {"NET_HIGH": "UP", "NET_LOW": "DOWN"}.get(self.net_flags[net])

    # -- building ----------------------------------------------------------

    def add_element(self, ref, kind, flags, param, pin_numbers):
        first = len(self.pins)
        for number in pin_numbers:
            self.pins.append((self.net(ref, number) if number else 0, number))
        self.elements.append((kind, flags, param, self.part_index[ref], first, len(pin_numbers)))
        self.simulated.add(ref)

    def check_alias(self, ref, value):
        """A part of PART_TYPES by another name: each pin its elements read must be
        an input of the symbol, and each pin they drive an output."""
        symbol = self.lib_pins(ref)
        for kind, _flags, param, pin_numbers in parts.PART_TYPES[value]:
            outputs = parts.output_pins(kind, param)
            for place, number in enumerate(pin_numbers):
                wanted = "output" if place >= len(pin_numbers) - outputs else "input"
                if number and symbol.get(str(number), ("", ""))[1] != wanted:
                    fail("%s (%s) is not a %s: pin %d of its symbol is no %s" % (
                        ref, self.nl.value(ref), value, number, wanted))

    def add_part(self, ref):
        comp = self.nl.comps[ref]
        value = parts.ALIASES.get(comp["value"], comp["value"])
        if value != comp["value"] and value in parts.PART_TYPES:
            self.check_alias(ref, value)
        lib_part = comp["lib"][1] if comp["lib"] else ""
        if value in parts.PART_TYPES:
            for kind, flags, param, pin_numbers in parts.PART_TYPES[value]:
                if kind == "INV" and self.net(ref, pin_numbers[0]) in self.crystal_nets:
                    self.add_element(ref, "CLOCK", 0, 0, pin_numbers[1:])  # the oscillator
                else:
                    self.add_element(ref, kind, flags, param, pin_numbers)
        elif value in parts.MONOSTABLES:
            self.add_monostables(ref, value)
        elif lib_part in parts.DELAY_LINES:
            self.add_delay_line(ref, *parts.DELAY_LINES[lib_part])
        elif value in parts.MEMORIES:
            kind, address_names, other_names = parts.MEMORIES[value]
            numbers = [self.pin_named(ref, name) for name in address_names + other_names]
            self.add_element(ref, kind, 0, 0, numbers)
        elif lib_part.startswith(parts.ROM_LIBRARY_PREFIX):
            self.add_rom(ref)
        elif lib_part in parts.STRAP_LIBRARY_PARTS:
            self.add_straps(ref)
        elif lib_part == "R":
            self.add_resistor(ref, value, 1, 2)
        elif lib_part.startswith(parts.RESISTOR_NETWORK_PREFIX):
            self.add_resistor_network(ref)
        elif lib_part.startswith(parts.RESISTOR_PACK_PREFIX):
            for low in range(1, len(self.lib_pins(ref)), 2):
                self.add_resistor(ref, value, low, low + 1)
        elif lib_part in parts.SWITCH_LIBRARY_PARTS:
            self.add_switch(ref)
        elif re.match(r"(J|CN)\d", ref):
            self.add_connector(ref)

    def add_monostables(self, ref, value):
        """Each half of a one-shot, with the period its R and C give it."""
        for pins, cext, rcext in parts.MONOSTABLES[value]:
            rc_net, c_net = self.net(ref, rcext), self.net(ref, cext)
            resistance = capacitance = None
            for other in self.refs:
                lib = self.nl.comps[other]["lib"]
                kind = lib[1] if lib else ""
                if kind not in ("R", "C"):
                    continue
                nets = {self.net(other, 1), self.net(other, 2)}
                if kind == "R" and nets == {rc_net, self.net_index.get("+5V")}:
                    resistance = ohms(self.nl.value(other))
                elif kind == "C" and nets == {rc_net, c_net}:
                    capacitance = farads(self.nl.value(other))
            if resistance is None or capacitance is None:
                fail("%s: no timing resistor and capacitor on pins %d and %d" % (ref, rcext, cext))
            flags, param = period_code(parts.MONOSTABLE_K * resistance * capacitance * 1e9)
            self.add_element(ref, "MONOSTABLE", flags, param, list(pins))

    def add_rom(self, ref):
        pins = self.lib_pins(ref)
        address, data, selects, active_high = [], [], [], 0
        for number, (name, pin_type) in sorted(pins.items(), key=lambda item: int(item[0])):
            if pin_type.startswith("power"):
                continue
            if re.fullmatch(r"A\d+", name):
                address.append((int(name[1:]), int(number)))
            elif re.fullmatch(r"D\d", name):
                data.append((int(name[1:]), int(number)))
            else:
                if not name.startswith("~{"):
                    active_high |= 1 << len(selects)
                selects.append(int(number))
        address = [number for _bit, number in sorted(address)]
        data = [number for _bit, number in sorted(data)]
        if len(data) != 8 or not selects or len(selects) > 3:
            fail("%s: cannot read the ROM symbol %s" % (ref, sorted(pins.items())))
        # flags: which selects are active high; param: address pins, then selects
        self.add_element(ref, "ROM", active_high, len(address) | (len(selects) << 4),
                         address + selects + data)

    def add_straps(self, ref):
        closed = parts.STRAPS.get(self.board_key, {}).get(ref)
        if closed is None:
            fail("no strap configuration for %s on board %s (parts.STRAPS)" % (ref, self.board_key))
        positions = len(self.lib_pins(ref))  # 16, or 14 on Rev A
        for low in range(1, positions // 2 + 1):
            self.links.append((self.net(ref, low), self.net(ref, positions + 1 - low),
                               self.part_index[ref], low, low in closed))
        self.simulated.add(ref)

    def add_delay_line(self, ref, input_name, tap_prefix):
        taps = []
        for number, (name, _type) in self.lib_pins(ref).items():
            if re.fullmatch(re.escape(tap_prefix) + r"\d+", name):
                taps.append((int(name[len(tap_prefix):]), int(number)))
        if not taps:
            fail("%s: no taps named %s.." % (ref, tap_prefix))
        self.add_element(ref, "DELAY_LINE", 0, len(taps),
                         [self.pin_named(ref, input_name)] + [n for _tap, n in sorted(taps)])

    def add_resistor(self, ref, value, pin_a, pin_b):
        """One resistor: pins 1 and 2 of a single one, or one pair of a pack."""
        a, b = self.net(ref, pin_a), self.net(ref, pin_b)
        if not a or not b or a == b:
            return
        rail_a, rail_b = self.rail_of(a), self.rail_of(b)
        if rail_a and rail_b:
            return
        if rail_a or rail_b:
            net, pin = (b, pin_b) if rail_a else (a, pin_a)
            self.pulls.setdefault(net, set()).add(rail_a or rail_b)
            self.pull_owners.append((net, self.part_index[ref], pin, rail_a or rail_b))
            self.simulated.add(ref)
            return
        resistance = ohms(value)
        if resistance is not None and resistance <= parts.SERIES_RESISTOR_MAX_OHMS:
            self.series_candidates.append((ref, a, b, 0 if pin_a == 1 and pin_b == 2 else pin_a))

    def add_resistor_network(self, ref):
        """Resistors with one common pin (pin 1). On a rail, each is a pull."""
        rail = self.rail_of(self.net(ref, 1))
        if not rail:
            return
        for number in sorted(int(n) for n in self.lib_pins(ref) if n != "1"):
            net = self.net(ref, number)
            if net and not self.rail_of(net):
                self.pulls.setdefault(net, set()).add(rail)
                self.pull_owners.append((net, self.part_index[ref], number, rail))
                self.simulated.add(ref)

    def add_switch(self, ref):
        """A key or a button: its two pins are one net while it is closed."""
        a, b = self.net(ref, 1), self.net(ref, 2)
        if a and b and a != b:
            self.links.append((a, b, self.part_index[ref], 0, False))
            self.simulated.add(ref)

    def add_series_resistors(self):
        """A small resistor between two logic nets is a wire to the model.

        "Logic" means that a simulated element or a connector is on both of
        its nets: a resistor in the power supply or the video mixer joins
        nothing the model knows. A resistor from an element's output back to
        its own input is left out as well - it biases an oscillator, and as a
        wire it would make a loop that never rests.
        """
        logic = set(net for net, _number in self.pins)
        for table in self.connectors.values():
            logic.update(table)
        logic.discard(0)
        feedback = set()
        for kind, _flags, param, _part, first, count in self.elements:
            outputs = parts.output_pins(kind, param)
            nets = [net for net, _number in self.pins[first:first + count]]
            for source in nets[:count - outputs]:
                for sink in nets[count - outputs:]:
                    feedback.add(frozenset((source, sink)))
        for ref, a, b, pair in self.series_candidates:
            if a in logic and b in logic and frozenset((a, b)) not in feedback:
                self.links.append((a, b, self.part_index[ref], pair, True))
                self.simulated.add(ref)

    def add_connector(self, ref):
        numbers = [int(pin) for (r, pin) in self.nl._pin2net if r == ref and pin.isdigit()]
        if not numbers:
            return
        table = [0] * (max(numbers) + 1)
        for number in numbers:
            table[number] = self.net(ref, number)
        self.connectors[ref] = table

    # -- output ------------------------------------------------------------

    def net_flag_text(self, index):
        flag = self.net_flags[index]
        if flag != "NET_PLAIN":
            return "BoardSim::" + flag
        pulls = self.pulls.get(index, set())
        text = " | ".join("BoardSim::NET_PULL_" + p for p in sorted(pulls))
        return text or "BoardSim::NET_PLAIN"

    def emit(self, namespace, title, source, digest):
        guard = "BOARDSIM_%s_H" % re.sub(r"(?<!^)(?=[A-Z])", "_", namespace).upper()
        out = []
        w = out.append
        w("// Generated by scripts/boardsim/gen_board.py from %s of the TRS80_M1_Info" % source)
        w("// reference (sha256 %s)." % digest)
        w("// Do not edit: change the generator or scripts/boardsim/parts.py and run it again.")
        w("//")
        w("// %s: %d nets, %d parts (%d simulated), %d elements, %d links." % (
            title, len(self.net_names) - 1, len(self.refs), len(self.simulated),
            len(self.elements), len(self.links)))
        w("#ifndef %s" % guard)
        w("#define %s" % guard)
        w("")
        w('#include "../BoardDef.h"')
        w("")
        w("namespace %s {" % namespace)
        w("")
        w("const BoardSim::NetDef NETS[] = {")
        for index, name in enumerate(self.net_names):
            w('    {%s, %s},' % (c_string(name), self.net_flag_text(index)))
        w("};")
        w("")
        w("const BoardSim::PartDef PARTS[] = {")
        for ref in self.refs:
            comp = self.nl.comps[ref]
            w('    {%s, %s, %s, %s},' % (c_string(ref), c_string(comp["value"]),
                                             c_string(comp["sheet"]),
                                             "true" if ref in self.simulated else "false"))
        w("};")
        w("")
        w("const BoardSim::PinDef PINS[] = {")
        for net, number in self.pins:
            w("    {%d, %d}," % (net, number))
        if not self.pins:
            w("    {0, 0},  // none: an array cannot be empty")
        w("};")
        w("")
        w("const BoardSim::ElementDef ELEMENTS[] = {")
        for kind, flags, param, part, first, count in self.elements:
            w("    {BoardSim::Kind::%s, %d, %d, %d, %d, %d},  // %s" % (
                kind, flags, param, part, first, count, self.refs[part]))
        if not self.elements:
            w("    {BoardSim::Kind::AND, 0, 0, 0, 0, 0},  // none: an array cannot be empty")
        w("};")
        w("")
        w("const BoardSim::LinkDef LINKS[] = {")
        for a, b, part, pair, closed in self.links:
            w("    {%d, %d, %d, %d, %s},  // %s" % (a, b, part, pair, "true" if closed else "false",
                                                    self.refs[part]))
        if not self.links:
            w("    {0, 0, 0, 0, false},  // none: an array cannot be empty")
        w("};")
        w("")
        w("const BoardSim::PullDef PULLS[] = {")
        for net, part, pin, rail in self.pull_owners:
            w("    {%d, %d, %d, %s},  // %s" % (net, part, pin, "true" if rail == "UP" else "false",
                                                self.refs[part]))
        if not self.pull_owners:
            w("    {0, 0, 0, false},  // none: an array cannot be empty")
        w("};")
        w("")
        for ref in sorted(self.connectors, key=natural):
            table = self.connectors[ref]
            w("const uint16_t CONNECTOR_%s[] = {%s};" % (ref, ", ".join(str(n) for n in table)))
        w("")
        w("const BoardSim::ConnectorDef CONNECTORS[] = {")
        for ref in sorted(self.connectors, key=natural):
            w('    {"%s", CONNECTOR_%s, %d},' % (ref, ref, len(self.connectors[ref]) - 1))
        w("};")
        w("")
        w("const BoardSim::BoardDef DEF = {")
        tables = (("NETS", len(self.net_names)), ("PARTS", len(self.refs)), ("PINS", None),
                  ("ELEMENTS", len(self.elements)), ("LINKS", len(self.links)),
                  ("CONNECTORS", len(self.connectors)), ("PULLS", len(self.pull_owners)))
        for table, count in tables:
            w("    %s," % table if count is None else "    %s, %d," % (table, count))
        w("};")
        w("")
        w("}  // namespace %s" % namespace)
        w("")
        w("#endif  // %s" % guard)
        return "\n".join(out) + "\n"


def formatted(text):
    """The text as clang-format lays it out, so the repository's format check
    accepts the generated file (scripts/clang_format_tool.py)."""
    return clang_format_tool.format_text(text, "test/support/boardsim/boards/Board.h",
                                         "gen_board.py")


def main():
    parser = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    parser.add_argument("boards", nargs="*", default=sorted(BOARDS), metavar="board",
                        help="which boards (default: all): %s" % ", ".join(sorted(BOARDS)))
    parser.add_argument("--check", action="store_true",
                        help="fail if a committed file differs from scripts/generated.sha256 "
                             "(no reference needed)")
    parser.add_argument("--full-check", action="store_true",
                        help="fail if a committed file differs from what would be written")
    args = parser.parse_args()

    if args.check:
        # The manifest's entries for the boards and this generator. A manifest that could
        # not compare at all says why on stderr and nothing on stdout; a difference in a
        # dictionary or the QR vectors alone also ends in status 1, and is not this check's.
        result = subprocess.run([sys.executable, "-B", str(REPO / "scripts" / "generated_manifest.py")],
                                capture_output=True, text=True)
        if result.returncode != 0 and not result.stdout.strip():
            fail(result.stderr.strip() or "generated_manifest.py failed (exit status %d)" %
                 result.returncode)
        board_lines = [line for line in result.stdout.splitlines()
                       if line.startswith(("test/support/boardsim/boards/", "scripts/boardsim/"))]
        if board_lines:
            fail("\n".join(board_lines))
        return
    clang_format_tool.tool("gen_board.py")  # asked before a netlist is read
    stale = []
    for key in args.boards:
        if key not in BOARDS:
            fail("unknown board %s" % key)
        file_name, namespace, title = BOARDS[key]
        netlist, digest = load_netlist(file_name)
        model = Model(netlist, key)
        text = formatted(model.emit(namespace, title, file_name, digest))
        path = OUT_DIR / (namespace + ".h")
        if args.full_check:
            if not path.is_file() or path.read_text() != text:
                stale.append(str(path.relative_to(REPO)))
            continue
        OUT_DIR.mkdir(parents=True, exist_ok=True)
        path.write_text(text)
        print("%s: %d nets, %d parts (%d simulated), %d elements, %d links" % (
            path.relative_to(REPO), len(model.net_names) - 1, len(model.refs),
            len(model.simulated), len(model.elements), len(model.links)))
    if stale:
        fail("\n".join("%s is not what %s writes now: run %s, then "
                       "scripts/diagnosis/gen_dictionary.py, then "
                       "scripts/generated_manifest.py --write" % (path, GENERATOR, GENERATOR)
                       for path in stale))


if __name__ == "__main__":
    main()
