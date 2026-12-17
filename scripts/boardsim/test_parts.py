#!/usr/bin/env python3
"""parts.py against the board model's headers: python3 scripts/boardsim/test_parts.py

parts.py writes the generated boards; BoardDef.h and BoardSim.h read them.
The element flags and the number of outputs of each kind are written in
both. A value changed on one side only would build boards the model reads
wrongly, and nothing else would say so.

BoardSim.h reads each element's pins at fixed places, without a bound: an
element with a pin too few would read and drive the next one's. So every
element of the generated boards is checked for the pins its kind has. And
the one-shots' periods, which gen_board.py works out from the netlist's
resistor and capacitor, are checked through the functions that do it.
"""

import os
import re
import sys
import types
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))
sys.path.insert(0, HERE)
import gen_board  # noqa: E402
import parts  # noqa: E402


def header(name):
    with open(os.path.join(ROOT, "test", "support", "boardsim", name), encoding="utf-8") as file:
        return file.read()


class TheFlags(unittest.TestCase):
    def test_each_flag_has_the_value_of_board_def(self):
        text = header("BoardDef.h")
        for name in ("OPEN_COLLECTOR", "ENABLE1_HIGH"):
            value = re.search(r"const uint8_t %s = (\d+);" % name, text)
            self.assertIsNotNone(value, name)
            self.assertEqual(int(value.group(1)), getattr(parts, name), name)


class TheOutputs(unittest.TestCase):
    def counts(self):
        """{kind: outputs} from BoardSim.h's outputCount_(), and the kinds counted by param."""
        text = header("BoardSim.h")
        body = text[text.index("outputCount_(const Element& element)"):]
        body = body[:body.index("default:")]
        counts, by_param, waiting = {}, [], []
        for case, result in re.findall(r"case Kind::(\w+):|return ([^;]+);", body):
            if case:
                waiting.append(case)
                continue
            for kind in waiting:
                if result.strip() == "element.param":
                    by_param.append(kind)
                else:
                    counts[kind] = int(result)
            waiting = []
        return counts, by_param

    def test_the_kinds_with_more_than_one_output_agree(self):
        counts, _ = self.counts()
        self.assertEqual(counts, parts.OUTPUT_PINS)

    def test_a_kind_counted_by_its_param_is_so_in_both(self):
        _, by_param = self.counts()
        self.assertEqual(by_param, ["DELAY_LINE"])
        self.assertEqual(parts.output_pins("DELAY_LINE", 7), 7)
        self.assertEqual(parts.output_pins("NAND", 7), 1)


# The pins of each kind of element as BoardSim.h's evaluators read them, in
# BoardDef.h's order: one more than the last place each reads or drives. A
# gate reads all but its last pin; ROM and DELAY_LINE are counted by param;
# a TRI or TRI_INV has a second enable or none.
PINS_OF_KIND = {
    "INV": (2,),
    "TRI": (3, 4),
    "TRI_INV": (3, 4),
    "MUX2": (5,),
    "DEC4": (8,),
    "DFF": (6,),
    "RAM1": (14,),
    "RAM4": (20,),
    "DRAM": (12,),
    "CLOCK": (1,),
    "DIV_2_5": (10,),
    "BCD_COUNTER": (7,),
    "FD1771": (16,),
    "MONOSTABLE": (5,),
}
GATES = ("AND", "NAND", "OR", "NOR")
BOARDS_DIR = os.path.join(ROOT, "test", "support", "boardsim", "boards")


def board_tables(name):
    """A generated board's PINS, as their count, and its ELEMENTS: (kind, param, first pin, pin
    count, part). The filler of an empty table is not one."""
    text = "\n".join(line for line in header(os.path.join("boards", name)).splitlines()
                     if "none: an array cannot be empty" not in line)
    pins = text[text.index("PinDef PINS[] = {"):]
    elements = text[text.index("ElementDef ELEMENTS[] = {"):]
    pin_count = len(re.findall(r"\{\d+, \d+\}", pins[:pins.index("};")]))
    found = re.findall(r"\{BoardSim::Kind::(\w+), \d+, (\d+), (\d+), (\d+), (\d+)\}",
                       elements[:elements.index("};")])
    return pin_count, [(kind, int(param), int(first), int(count), int(part))
                       for kind, param, part, first, count in found]


class ThePinCounts(unittest.TestCase):
    def test_every_element_has_the_pins_of_its_kind_and_no_other_elements(self):
        boards = sorted(name for name in os.listdir(BOARDS_DIR) if name.endswith(".h"))
        self.assertEqual(len(boards), 8, boards)
        for name in boards:
            pin_count, elements = board_tables(name)
            # The keyboard adapter is wires from one connector to the other.
            self.assertEqual(not elements, name == "BoardKbAdapter.h", name)
            following = 0
            for kind, param, first, count, part in elements:
                where = "%s: the %s of part %d" % (name, kind, part)
                if kind in GATES:
                    self.assertGreaterEqual(count, 2, where)  # an input and the output
                elif kind == "ROM":
                    self.assertEqual(count, (param & 15) + (param >> 4) + 8, where)
                elif kind == "DELAY_LINE":
                    self.assertEqual(count, param + 1, where)  # the input and its taps
                else:
                    self.assertIn(kind, PINS_OF_KIND, where)
                    self.assertIn(count, PINS_OF_KIND[kind], where)
                self.assertEqual(first, following, where + ": its pins follow the last one's")
                following = first + count
            self.assertEqual(following, pin_count, name + ": every pin of PINS is an element's")


class TheJapaneseParts(unittest.TestCase):
    def test_a_74ls245_passes_each_way_by_pin_1_and_only_while_pin_19_is_low(self):
        elements = parts.PART_TYPES["74LS245"]
        self.assertEqual(len(elements), 16)
        for i in range(8):
            a, b = 2 + i, 18 - i  # A0-A7 on pins 2-9, B0-B7 on pins 18-11
            self.assertEqual(elements[i], ("TRI", parts.ENABLE1_HIGH, 0, [a, 1, 19, b]))
            self.assertEqual(elements[8 + i], ("TRI", 0, 0, [b, 1, 19, a]))

    def test_a_2114_reads_its_data_pins_then_drives_them(self):
        kind, address, others = parts.MEMORIES["SRAM_2114"]
        self.assertEqual(kind, "RAM4")
        self.assertEqual(len(address) + len(others), PINS_OF_KIND["RAM4"][0])
        self.assertEqual(others[2:6], others[6:10])
        self.assertEqual(parts.output_pins("RAM4", 0), 4)

    def test_every_alias_names_a_part_the_model_has(self):
        for alias, value in parts.ALIASES.items():
            self.assertTrue(value in parts.PART_TYPES or value in parts.MEMORIES, alias)

    def symbol(self, value, swapped=()):
        """A model of one part whose symbol has the pins of `value`'s elements, inputs and
        outputs, with the pins in `swapped` the other way round."""
        pins = {"7": ("GND", "power_in"), "14": ("VCC", "power_in")}
        for kind, _flags, param, numbers in parts.PART_TYPES[value]:
            outputs = parts.output_pins(kind, param)
            for place, number in enumerate(numbers):
                output = place >= len(numbers) - outputs
                if number in swapped:
                    output = not output
                pins[str(number)] = ("", "output" if output else "input")
        return types.SimpleNamespace(lib_pins=lambda _ref: pins,
                                     nl=types.SimpleNamespace(value=lambda _ref: "7404"))

    def test_an_alias_is_taken_only_where_its_symbol_has_the_pinout(self):
        gen_board.Model.check_alias(self.symbol("74LS04"), "Z50", "74LS04")
        with self.assertRaises(SystemExit) as refused:
            gen_board.Model.check_alias(self.symbol("74LS04", swapped=(1, 2)), "Z50", "74LS04")
        self.assertIn("pin 1 of its symbol is no input", str(refused.exception))


class ThePeriods(unittest.TestCase):
    def test_a_period_is_a_byte_times_a_power_of_ten(self):
        self.assertEqual(gen_board.period_code(1800), (1, 180))
        # The Expansion Interface's motor timer, 2.97 s: the byte rounds it to 3.0 s.
        self.assertEqual(gen_board.period_code(2.97e9), (8, 30))

    def test_the_motor_timer_comes_from_its_resistor_and_capacitor(self):
        self.assertEqual(gen_board.ohms("200k"), 200e3)
        self.assertAlmostEqual(gen_board.farads("33uF"), 33e-6)
        self.assertAlmostEqual(gen_board.farads("200pF"), 200e-12)
        nanoseconds = parts.MONOSTABLE_K * gen_board.ohms("200k") * gen_board.farads("33uF") * 1e9
        self.assertAlmostEqual(nanoseconds, 2.97e9, delta=1e6)


if __name__ == "__main__":
    unittest.main(verbosity=1)
