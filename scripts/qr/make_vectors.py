#!/usr/bin/env python3
"""The QR symbols test/test_qr_code checks M1TestHarness/QrCode.h against:
test/test_qr_code/vectors.h.

Two encoders by other authors make them. qrcodegen (Project Nayuki, MIT) gives every symbol and
the mask its penalty rules choose; qrcode (lincolnloop, BSD) has to give the same symbol under
every forced mask, or nothing is written. (segno 1.6.6 is not one of them: after a terminator that
ends on a byte boundary it writes a zero byte where the standard puts the pad codeword 0xEC, and
in byte mode that is every symbol.)

Usage (the encoders are not needed for the tests, only to write the vectors again):
    python3 -m venv <dir> && <dir>/bin/pip install qrcodegen==1.8.0 qrcode==8.2
    CLANG_FORMAT=<clang-format 19.1.7> <dir>/bin/python -I scripts/qr/make_vectors.py
then python3 scripts/generated_manifest.py --write.
"""

import os
import sys
from importlib.metadata import version as installed

import qrcode
import qrcodegen

# It runs with -I, which leaves its own folder off the path.
sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
import clang_format_tool  # noqa: E402

WANTED = {"qrcodegen": "1.8.0", "qrcode": "8.2"}
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
OUT = "test/test_qr_code/vectors.h"

HELP = "https://retrostack.github.io/h/"
REV_G = ("https://retrostack.github.io/h/?v=1&b=g&p=J4.Q1-6.R50-51.R58.Y1.Z1-76&s=" +
         "k" * 43 + "n")
KEYBOARD = "https://retrostack.github.io/h/?v=1&b=k&p=SW1-65.Z1-4&s=" + "S" * 34 + "X"
EI = "https://retrostack.github.io/h/?v=1&b=i&p=J2.Q1-3.R19.R26-27.Y1.Z1-51&s=" + "k" * 29 + "n"

# (text, masks): None is the mask the penalty rules choose.
CASES = [
    (HELP, [None] + list(range(8))),
    (REV_G, [None] + list(range(8))),
    (KEYBOARD, [None]),
    (EI, [None]),
    ("https://retrostack.github.io/h/?v=1&b=g&p=Z1-3&s=E_", [None]),
    ("A" * 17, [None]),   # version 1 full
    ("A" * 18, [None]),   # version 2
    ("A" * 32, [None]),   # version 2 full
    ("A" * 33, [None]),   # version 3
    ("A" * 53, [None]),   # version 3 full
    ("A" * 78, [None]),   # version 4 full
    ("A" * 106, [None]),  # version 5 full
    ("B" * 134, [None]),  # version 6 full
]


def by_qrcodegen(text, mask):
    segments = [qrcodegen.QrSegment.make_bytes(text.encode("ascii"))]
    qr = qrcodegen.QrCode.encode_segments(segments, qrcodegen.QrCode.Ecc.LOW, 1, 40,
                                          -1 if mask is None else mask, False)
    size = qr.get_size()
    rows = [[1 if qr.get_module(x, y) else 0 for x in range(size)] for y in range(size)]
    return qr.get_version(), qr.get_mask(), rows


def by_qrcode(text, mask):
    qr = qrcode.QRCode(error_correction=qrcode.constants.ERROR_CORRECT_L, border=0,
                       mask_pattern=mask)
    qr.add_data(qrcode.util.QRData(text.encode("ascii"), mode=qrcode.util.MODE_8BIT_BYTE))
    qr.make(fit=True)
    return [[1 if module else 0 for module in row] for row in qr.get_matrix()]


def literal(text):
    return '"' + text.replace("\\", "\\\\").replace('"', '\\"') + '"'


def main():
    for name, wanted in WANTED.items():
        if installed(name) != wanted:
            sys.exit("make_vectors.py: wants %s %s, not %s" % (name, wanted, installed(name)))
    clang_format_tool.tool("make_vectors.py")  # asked before anything is written
    lines = [
        "// Written by scripts/qr/make_vectors.py from qrcodegen %s, checked against qrcode %s:"
        % (WANTED["qrcodegen"], WANTED["qrcode"]),
        "// do not edit.",
        "#ifndef QR_VECTORS_H",
        "#define QR_VECTORS_H",
        "",
        "#include <stdint.h>",
        "",
        "struct QrVector {",
        "  const char* text;",
        "  uint8_t forcedMask;  // 0xFF: the mask chosen by penalty",
        "  uint8_t version;",
        "  uint8_t size;",
        "  uint8_t mask;",
        "  const uint8_t* bits;",
        "};",
        "",
    ]
    entries = []
    for number, (text, masks) in enumerate(CASES):
        for mask in masks:
            version, chosen, rows = by_qrcodegen(text, mask)
            if mask is not None and by_qrcode(text, mask) != rows:
                sys.exit("make_vectors.py: the encoders differ on %r, mask %d" % (text, mask))
            size = len(rows)
            bits = [rows[y][x] for y in range(size) for x in range(size)]
            bits += [0] * (-len(bits) % 8)
            packed = [int("".join(map(str, bits[i:i + 8])), 2) for i in range(0, len(bits), 8)]
            name = "QR_BITS_%d_%s" % (number, "AUTO" if mask is None else mask)
            lines.append("const uint8_t %s[] = {%s};" % (name, ", ".join(
                "0x%02X" % value for value in packed)))
            entries.append("    {%s, 0x%02X, %d, %d, %d, %s}," % (
                literal(text), 0xFF if mask is None else mask, version, size, chosen, name))
    lines += ["", "const QrVector QR_VECTORS[] = {"] + entries + ["};", "",
                                                                   "#endif  // QR_VECTORS_H", ""]
    text = clang_format_tool.format_text("\n".join(lines), OUT, "make_vectors.py")
    with open(os.path.join(ROOT, OUT), "w", encoding="ascii") as handle:
        handle.write(text)
    print("wrote %s: %d symbols" % (OUT, len(entries)))
    return 0


if __name__ == "__main__":
    sys.exit(main())
