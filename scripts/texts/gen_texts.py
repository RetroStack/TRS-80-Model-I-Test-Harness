#!/usr/bin/env python3
"""The firmware's packed texts (M1TestHarness/PackedText.h).

Collects every TX("...") of M1TestHarness and writes them packed, as byte pairs, into
M1TestHarness/PackedTexts.h and PackedTexts.cpp, with the texts as they are for the host
test in test/test_packed_text/texts.h.

  python3 -B scripts/texts/gen_texts.py            write them
  python3 -B scripts/texts/gen_texts.py --check    compare them (scripts/check.sh, rule 23)
  python3 -B scripts/texts/gen_texts.py --retrain  choose the pairs again, from every string
                                                   literal of the firmware, into
                                                   scripts/texts/pairs.txt, then write

The pairs are kept in pairs.txt and not chosen again on every run: a text that changes
then changes only its own bytes. Choose them again when many texts have changed.

A TX() text is ASCII from space to tilde, and '\\n'; it is written as string literals,
adjacent ones joined, with no escape but \\n, \\\\, \\" and \\'. The output is formatted
with clang-format 19.1.7 (CLANG_FORMAT, or the one on PATH), as the other generators'
is.
"""

import argparse
import collections
import os
import re
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
SOURCES = os.path.join(ROOT, "M1TestHarness")
PAIRS_FILE = "scripts/texts/pairs.txt"
HEADER = "M1TestHarness/PackedTexts.h"
TABLES = "M1TestHarness/PackedTexts.cpp"
TEST_TEXTS = "test/test_packed_text/texts.h"
CLANG_FORMAT_VERSION = "19.1.7"

# The bytes that are pairs (PackedTexts::isPair), in the order they are given out: 128 to
# 255, then the control characters but 0 and '\n'.
PAIR_CODES = list(range(0x80, 0x100)) + [c for c in range(1, 0x20) if c != 0x0A]
SLOTS = 160  # PackedTexts::SLOTS
DEPTH = 6  # PackedTexts::DEPTH
LONGEST = 500  # a text's characters at most
HASH_BASE = 0x01000193  # PackedTexts::HASH_BASE
HASH_LENGTH = 0x9E3779B9  # PackedTexts::HASH_LENGTH
# The calls whose format is a packed text (globals.h): their texts set LONGEST_LOG.
LOG_CALL = re.compile(r"\b(?:log(?:Info|Warn|Err)|logByOutcome)\(")
ESCAPES = {"n": "\n", "\\": "\\", '"': '"', "'": "'"}


def fail(message):
    sys.exit("gen_texts.py: " + message)


def read(path):
    with open(os.path.join(ROOT, path), encoding="ascii") as handle:
        return handle.read()


def slot_of(code):
    """PackedTexts::slotOf()."""
    return code - 0x60 if code >= 0x80 else code


def allowed(text):
    return all(c == "\n" or " " <= c <= "~" for c in text)


def text_hash(text):
    """PackedTexts::textHash(): the bytes as the digits of a number to the base
    HASH_BASE, modulo 2^32, plus the length times HASH_LENGTH."""
    value = 0
    for byte in text.encode("ascii"):
        value = (value * HASH_BASE + byte) & 0xFFFFFFFF
    return (value + len(text) * HASH_LENGTH) & 0xFFFFFFFF


# ---------------------------------------------------------------------------
# The sources
# ---------------------------------------------------------------------------

def source_files():
    out = []
    for folder, _, names in os.walk(SOURCES):
        for name in names:
            if name.endswith((".h", ".cpp", ".ino")):
                path = os.path.relpath(os.path.join(folder, name), ROOT)
                if path not in (HEADER, TABLES):
                    out.append(path)
    return sorted(out)


def hashed_sources():
    """The fault dictionaries' hashed sources (gen_dictionary.py): no TX() in them, or
    every text edited there would mean computing the tables again."""
    text = read("scripts/diagnosis/gen_dictionary.py")
    block = text[text.index("SOURCES = ["):]
    block = block[:block.index("]")]
    return set(re.findall(r'"([^"]+)"', block))


def unescape(body, where):
    out, i = [], 0
    while i < len(body):
        c = body[i]
        if c == "\\":
            e = body[i + 1]
            if e not in ESCAPES:
                raise ValueError('%s: the escape \\%s; only \\n, \\\\, \\" and \\\' are taken'
                                 % (where, e))
            out.append(ESCAPES[e])
            i += 2
        else:
            out.append(c)
            i += 1
    return "".join(out)


def skip_gap(text, i):
    """Past spaces and comments."""
    n = len(text)
    while i < n:
        if text[i].isspace():
            i += 1
        elif text.startswith("//", i):
            i = text.find("\n", i)
            i = n if i < 0 else i
        elif text.startswith("/*", i):
            i = text.index("*/", i) + 2
        else:
            break
    return i


def skip_quoted(text, i):
    """Past the literal that starts at text[i], a quote."""
    quote = text[i]
    i += 1
    while text[i] != quote:
        i += 2 if text[i] == "\\" else 1
    return i + 1


def log_spans(text):
    """Where the arguments of each log call of a source begin and end."""
    spans = []
    for match in LOG_CALL.finditer(text):
        depth, j = 0, match.end() - 1
        while j < len(text):
            if text[j] in "\"'":
                j = skip_quoted(text, j)
                continue
            if text[j] == "(":
                depth += 1
            elif text[j] == ")":
                depth -= 1
                if depth == 0:
                    break
            j += 1
        spans.append((match.start(), j))
    return spans


def tx_texts(path):
    """[(text, where, inside a log call)] of every TX("...") in a source."""
    text = read(path)
    spans = log_spans(text)
    found = []
    i, n = 0, len(text)
    while i < n:
        if text.startswith("//", i):
            i = text.find("\n", i)
            i = n if i < 0 else i
        elif text.startswith("/*", i):
            i = text.index("*/", i) + 2
        elif text[i] in "\"'":
            i = skip_quoted(text, i)
        elif text.startswith("TX(", i) and (i == 0 or not (text[i - 1].isalnum() or
                                                          text[i - 1] == "_")):
            start = i
            where = "%s:%d" % (path, text.count("\n", 0, i) + 1)
            i = skip_gap(text, i + 3)
            parts = []
            while i < n and text[i] == '"':
                end = skip_quoted(text, i)
                try:
                    parts.append(unescape(text[i + 1:end - 1], where))
                except ValueError as error:
                    fail(str(error))
                i = skip_gap(text, end)
            if not parts or text[i] != ")":
                if path == "M1TestHarness/PackedText.h":
                    continue  # the macro itself
                fail("%s: TX() takes string literals only" % where)
            i += 1
            found.append(("".join(parts), where, any(a < start < b for a, b in spans)))
        else:
            i += 1
    return found


def collect():
    """{text: [where, ...]}, and the length of the longest log format."""
    texts = collections.OrderedDict()
    longest_log = 0
    hashed = hashed_sources()
    for path in source_files():
        found = tx_texts(path)
        if found and path in hashed:
            fail("%s is hashed into the fault dictionaries: no TX() there" % path)
        for text, where, in_log in found:
            if len(text) > LONGEST:
                fail("%s: a text of %d characters; at most %d" % (where, len(text), LONGEST))
            if not allowed(text):
                fail("%s: a character that is not ASCII from space to tilde, or '\\n'" % where)
            texts.setdefault(text, []).append(where)
            if in_log:
                longest_log = max(longest_log, len(text))
    by_hash = {}
    for text in texts:
        h = text_hash(text)
        if h in by_hash:
            fail("two texts with one hash, %08X: %r (%s) and %r (%s); reword one" %
                 (h, text, texts[text][0], by_hash[h], texts[by_hash[h]][0]))
        by_hash[h] = text
    return texts, longest_log


# ---------------------------------------------------------------------------
# The pairs
# ---------------------------------------------------------------------------

def merge(sequence, first, second, code):
    out, i = [], 0
    while i < len(sequence):
        if i + 1 < len(sequence) and sequence[i] == first and sequence[i + 1] == second:
            out.append(code)
            i += 2
        else:
            out.append(sequence[i])
            i += 1
    return out


def train(corpus):
    """The pairs that save the most over `corpus`, as many as there are codes for, each
    nesting no deeper than DEPTH: [(code, first, second)]."""
    sequences = [list(text.encode("ascii")) for text in sorted(set(corpus))]
    peak = collections.defaultdict(int)  # bytes a reader keeps while it reads a code
    pairs = []
    for code in PAIR_CODES:
        counts = collections.Counter()
        for sequence in sequences:
            for i in range(len(sequence) - 1):
                counts[(sequence[i], sequence[i + 1])] += 1
        best = None
        for (first, second), count in sorted(counts.items(), key=lambda item: (-item[1],
                                                                              item[0])):
            if count < 2:
                break
            need = max(peak[first] + 1, peak[second])
            if need <= DEPTH:
                best = (first, second, need)
                break
        if best is None:
            break
        first, second, need = best
        peak[code] = need
        pairs.append((code, first, second))
        sequences = [merge(sequence, first, second, code) for sequence in sequences]
    return pairs


def corpus_texts():
    """Every string literal of the firmware's sources: what the pairs are chosen for."""
    sys.path.insert(0, os.path.join(ROOT, "scripts"))
    import check_log  # its literal parser: comments skipped, adjacent literals joined
    out = []
    for path in source_files():
        for literal in check_log.literals(read(path)):
            try:
                text = unescape(literal, path)
            except (ValueError, IndexError):
                continue
            if 3 < len(text) <= LONGEST and allowed(text):
                out.append(text)
    return out


def read_pairs():
    pairs = []
    for line in read(PAIRS_FILE).splitlines():
        line = line.split("#")[0].strip()
        if line:
            pairs.append(tuple(int(x) for x in line.split()))
    codes = [code for code, _, _ in pairs]
    if codes != PAIR_CODES[:len(codes)]:
        fail("%s: the codes are not given out in order" % PAIRS_FILE)
    return pairs


def pairs_text(pairs):
    lines = [
        "# The byte pairs of the packed texts (M1TestHarness/PackedText.h), written by",
        "# scripts/texts/gen_texts.py --retrain: a code, and the two bytes it stands for,",
        "# each a character or an earlier code. Applied in this order.",
    ]
    lines += ["%d %d %d" % pair for pair in pairs]
    return "\n".join(lines) + "\n"


def expand(code, table):
    if code not in table:
        return [code]
    first, second = table[code]
    return expand(first, table) + expand(second, table)


def pack(text, pairs):
    sequence = list(text.encode("ascii"))
    for code, first, second in pairs:
        sequence = merge(sequence, first, second, code)
    table = {code: (first, second) for code, first, second in pairs}
    if bytes(sum((expand(code, table) for code in sequence), [])) != text.encode("ascii"):
        fail("a text does not unpack to itself: %r" % text)
    return sequence + [0]


# ---------------------------------------------------------------------------
# The files
# ---------------------------------------------------------------------------

def c_escape(text):
    return text.replace("\\", "\\\\").replace('"', '\\"').replace("\n", "\\n")


def comment_of(text, width):
    shown = c_escape(text).replace("*/", "* /")
    return shown if len(shown) <= width else shown[:width - 3] + "..."


def files_text(texts, longest_log, pairs):
    entries = sorted((text_hash(text), text) for text in texts)
    packed = {text: pack(text, pairs) for _, text in entries}
    plain = sum(len(text) + 1 for _, text in entries)
    stored = sum(len(packed[text]) for _, text in entries) + 2 * SLOTS
    slots = [(0, 0)] * SLOTS
    for code, first, second in pairs:
        slots[slot_of(code)] = (first, second)
    header = [
        "#ifndef PACKED_TEXTS_H",
        "#define PACKED_TEXTS_H",
        "",
        "// GENERATED by scripts/texts/gen_texts.py - do not edit.",
        "//",
        "// Every TX() text of the firmware (PackedText.h): %d texts of %d bytes, %d"
        % (len(entries), plain, stored),
        "// packed with the pairs. The packed bytes are in PackedTexts.cpp.",
        "",
        '#include "./PackedText.h"',
        "",
        "namespace PackedTexts {",
        "",
        "// The longest format of a log line (globals.h).",
        "const uint8_t LONGEST_LOG = %d;" % longest_log,
        "",
        "// A text's bytes, and TX()'s way to them.",
        "#define PACKED_TEXT(hash)                                   \\",
        "  extern const uint8_t T_##hash[] PROGMEM;                  \\",
        "  template <>                                               \\",
        "  struct Of<0x##hash##u> {                                  \\",
        "    static PackedText text() {                              \\",
        "      return reinterpret_cast<PackedText>(T_##hash);        \\",
        "    }                                                       \\",
        "  }",
        "",
    ]
    for h, text in entries:
        header.append('PACKED_TEXT(%08X);  // "%s"' % (h, comment_of(text, 54)))
    header += [
        "",
        "#undef PACKED_TEXT",
        "",
        "}  // namespace PackedTexts",
        "",
        "#endif  // PACKED_TEXTS_H",
    ]
    tables = [
        "// GENERATED by scripts/texts/gen_texts.py - do not edit.",
        "//",
        "// The packed texts (PackedText.h, PackedTexts.h): the pairs, by slot, then each",
        "// text, in the order of their hashes.",
        "",
        '#include "./PackedTexts.h"',
        "",
        "namespace PackedTexts {",
        "",
        "const uint8_t PAIRS[SLOTS * 2] PROGMEM = {%s};" % ", ".join(
            "%d" % byte for pair in slots for byte in pair),
        "",
    ]
    for h, text in entries:
        tables.append('// "%s"' % comment_of(text, 90))
        tables.append("const uint8_t T_%08X[] PROGMEM = {%s};" % (
            h, ", ".join("0x%02X" % byte for byte in packed[text])))
    tables += ["", "}  // namespace PackedTexts"]
    test = [
        "// GENERATED by scripts/texts/gen_texts.py - do not edit.",
        "//",
        "// Every packed text with its hash and the text it was written as: what",
        "// test_packed_text unpacks and compares.",
        "",
        "struct PlainText {",
        "  uint32_t hash;",
        "  const uint8_t* packed;",
        "  const char* text;",
        "};",
        "",
        "const PlainText PLAIN_TEXTS[] = {",
    ]
    for h, text in entries:
        test.append('    {0x%08Xu, PackedTexts::T_%08X, "%s"},' % (h, h, c_escape(text)))
    test += ["};"]
    return {
        HEADER: clang_format("\n".join(header) + "\n", HEADER),
        TABLES: clang_format("\n".join(tables) + "\n", TABLES),
        TEST_TEXTS: clang_format("\n".join(test) + "\n", TEST_TEXTS),
    }


def clang_format(text, path):
    tool = os.environ.get("CLANG_FORMAT") or "clang-format"
    try:
        version = subprocess.run([tool, "--version"], capture_output=True, text=True).stdout
    except OSError:
        version = ""
    if CLANG_FORMAT_VERSION not in version.split():
        fail("clang-format %s wanted (pip install clang-format==%s, or set CLANG_FORMAT)"
             % (CLANG_FORMAT_VERSION, CLANG_FORMAT_VERSION))
    result = subprocess.run([tool, "--assume-filename=" + os.path.join(ROOT, path)],
                            input=text, capture_output=True, text=True, cwd=ROOT)
    if result.returncode != 0:
        fail("clang-format failed: " + result.stderr)
    return result.stdout


def main():
    parser = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    parser.add_argument("--check", action="store_true")
    parser.add_argument("--retrain", action="store_true")
    arguments = parser.parse_args()
    if arguments.retrain:
        with open(os.path.join(ROOT, PAIRS_FILE), "w", encoding="ascii") as handle:
            handle.write(pairs_text(train(corpus_texts())))
        print("wrote " + PAIRS_FILE)
    pairs = read_pairs()
    texts, longest_log = collect()
    files = files_text(texts, longest_log, pairs)
    if arguments.check:
        stale = [path for path, text in files.items()
                 if not os.path.exists(os.path.join(ROOT, path)) or read(path) != text]
        if stale:
            fail("not what the sources give: %s (run scripts/texts/gen_texts.py)" %
                 ", ".join(stale))
        return
    for path, text in files.items():
        os.makedirs(os.path.dirname(os.path.join(ROOT, path)), exist_ok=True)
        with open(os.path.join(ROOT, path), "w", encoding="ascii") as handle:
            handle.write(text)
        print("wrote " + path)


if __name__ == "__main__":
    main()
