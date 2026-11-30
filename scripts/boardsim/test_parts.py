#!/usr/bin/env python3
"""parts.py against the board model's headers: python3 scripts/boardsim/test_parts.py

parts.py writes the generated boards; BoardDef.h and BoardSim.h read them.
The element flags and the number of outputs of each kind are written in
both. A value changed on one side only would build boards the model reads
wrongly, and nothing else would say so.
"""

import os
import re
import sys
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))
sys.path.insert(0, HERE)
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


if __name__ == "__main__":
    unittest.main(verbosity=1)
