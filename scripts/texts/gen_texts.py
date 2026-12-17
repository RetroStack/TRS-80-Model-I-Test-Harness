#!/usr/bin/env python3
"""The firmware's packed texts (M1TestHarness/PackedText.h).

Collects every TX("...") of M1TestHarness and writes them packed, as byte pairs and
phrases, into M1TestHarness/PackedTexts.h and PackedTexts.cpp, with the texts as they are
for the host test in test/test_packed_text/texts.h.

  python3 -B scripts/texts/gen_texts.py            write them
  python3 -B scripts/texts/gen_texts.py --check    compare them (scripts/check.sh, rule 23)
  python3 -B scripts/texts/gen_texts.py --retrain  choose the pairs and the phrases again,
                                                   from the TX() texts themselves, into
                                                   scripts/texts/pairs.txt and phrases.txt,
                                                   then write

The pairs and the phrases are kept in pairs.txt and phrases.txt and not chosen again on
every run: a text that changes then changes only its own bytes. Choose them again when
many texts have changed.

A TX() text is ASCII from space to tilde, and '\\n'; it is written as string literals,
adjacent ones joined, with no escape but \\n, \\\\, \\" and \\'. The output is formatted
with the clang-format CI installs (CLANG_FORMAT, or the one on PATH), as the other
generators' is: scripts/clang_format_tool.py.
"""

import argparse
import collections
import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
sys.path.insert(0, os.path.join(ROOT, "scripts"))
import c_source  # noqa: E402  the scanner check_log.py reads the sources with
import clang_format_tool  # noqa: E402

SOURCES = os.path.join(ROOT, "M1TestHarness")
PAIRS_FILE = "scripts/texts/pairs.txt"
PHRASES_FILE = "scripts/texts/phrases.txt"
HEADER = "M1TestHarness/PackedTexts.h"
TABLES = "M1TestHarness/PackedTexts.cpp"
TEST_TEXTS = "test/test_packed_text/texts.h"

# The bytes that are pairs (PackedTexts::isPair), in the order they are given out: 128 to
# 255, then the control characters but 0 and '\n'.
PAIR_CODES = list(range(0x80, 0x100)) + [c for c in range(1, 0x20) if c != 0x0A]
SLOTS = 160  # PackedTexts::SLOTS
DEPTH = 3  # PackedTexts::DEPTH
PHRASE = 0x7F  # PackedTexts::PHRASE: the byte before a phrase's number
PHRASE_LIMIT = 253  # PackedTexts::PHRASE_LIMIT: one past the last below PHRASE_PAGES' end
PHRASE_PAGES_END = 0xFF  # PackedTexts::PHRASE_PAGES_END
PHRASE_LONGEST = 24  # the bytes of a phrase at most, as the trainer looks for them
LONGEST = 500  # a text's characters at most
HASH_BASE = 0x01000193  # PackedTexts::HASH_BASE
HASH_LENGTH = 0x9E3779B9  # PackedTexts::HASH_LENGTH
ESCAPES = {"n": "\n", "\\": "\\", '"': '"', "'": "'"}
TX_CALL = re.compile(r"(?<![A-Za-z0-9_])TX\(")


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


def tx_texts(path):
    """[(text, where)] of every TX("...") in a source."""
    text = read(path)
    found = []
    i, n = 0, len(text)
    while i < n:
        kind, _, end = next(c_source.parts(text, i))
        call = TX_CALL.search(text, i, end) if kind == c_source.CODE else None
        if call is None:
            i = end
            continue
        where = "%s:%d" % (path, text.count("\n", 0, call.start()) + 1)
        i = c_source.code_after(text, call.end())
        parts = []
        while i < n and text[i] == '"':
            end = next(c_source.parts(text, i))[2]
            try:
                parts.append(unescape(text[i + 1:end - 1], where))
            except ValueError as error:
                fail(str(error))
            i = c_source.code_after(text, end)
        if not parts or i == n or text[i] != ")":
            if path == "M1TestHarness/PackedText.h":
                continue  # the macro itself
            fail("%s: TX() takes string literals only" % where)
        i += 1
        found.append(("".join(parts), where))
    return found


def collect():
    """{text: [where, ...]}."""
    texts = collections.OrderedDict()
    hashed = hashed_sources()
    for path in source_files():
        found = tx_texts(path)
        if found and path in hashed:
            fail("%s is hashed into the fault dictionaries: no TX() there" % path)
        for text, where in found:
            if len(text) > LONGEST:
                fail("%s: a text of %d characters; at most %d" % (where, len(text), LONGEST))
            if not allowed(text):
                fail("%s: a character that is not ASCII from space to tilde, or '\\n'" % where)
            texts.setdefault(text, []).append(where)
    by_hash = {}
    for text in texts:
        h = text_hash(text)
        if h in by_hash:
            fail("two texts with one hash, %08X: %r (%s) and %r (%s); reword one" %
                 (h, text, texts[text][0], by_hash[h], texts[by_hash[h]][0]))
        by_hash[h] = text
    return texts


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


def merge_phrase(sequence, phrase, number):
    """`sequence` with each occurrence of `phrase`, from the left and not overlapping,
    replaced by -number, which stands for the two bytes PHRASE and number."""
    out, i, n = [], 0, len(phrase)
    while i < len(sequence):
        if sequence[i:i + n] == phrase:
            out.append(-number)
            i += n
        else:
            out.append(sequence[i])
            i += 1
    return out


def pair_codes(text, pairs):
    sequence = list(text.encode("ascii"))
    for code, first, second in pairs:
        sequence = merge(sequence, first, second, code)
    return sequence


def train_phrases(corpus, pairs):
    """The phrases that save the most over `corpus` packed with `pairs`, at most
    PHRASE_LIMIT: [codes]. A phrase costs its bytes and its byte in PHRASE_LOW, and
    saves each time it stands for three bytes or more; one never holds another."""
    sequences = [pair_codes(text, pairs) for text in sorted(set(corpus))]
    phrases = []
    while len(phrases) < PHRASE_LIMIT:
        counts = collections.Counter()
        for sequence in sequences:
            ends = {}  # where the last counted occurrence of a piece ends: none overlap
            for length in range(3, PHRASE_LONGEST + 1):
                for i in range(len(sequence) - length + 1):
                    piece = tuple(sequence[i:i + length])
                    if min(piece) < 0 or ends.get(piece, 0) > i:
                        continue
                    ends[piece] = i + length
                    counts[piece] += 1
        best, saving = None, 0
        for piece, count in counts.items():
            gain = count * (len(piece) - 2) - (len(piece) + 1)
            if gain > saving or (gain == saving and best is not None and piece < best):
                best, saving = piece, gain
        if best is None:
            break
        phrases.append(list(best))
        sequences = [merge_phrase(sequence, list(best), len(phrases)) for sequence in sequences]
    return phrases


def read_phrases():
    phrases = []
    for line in read(PHRASES_FILE).splitlines():
        line = line.split("#")[0].strip()
        if line:
            phrases.append([int(x) for x in line.split()])
    if len(phrases) > PHRASE_LIMIT:
        fail("%s: more than %d phrases" % (PHRASES_FILE, PHRASE_LIMIT))
    return phrases


def phrases_text(phrases):
    lines = [
        "# The phrases of the packed texts (M1TestHarness/PackedText.h), written by",
        "# scripts/texts/gen_texts.py --retrain: the bytes of phrase 1, 2, ... a line each,",
        "# characters and codes of pairs.txt. Applied in this order, after the pairs.",
    ]
    lines += [" ".join("%d" % code for code in phrase) for phrase in phrases]
    return "\n".join(lines) + "\n"


def read_pairs():
    pairs = []
    for line in read(PAIRS_FILE).splitlines():
        line = line.split("#")[0].strip()
        if line:
            pairs.append(tuple(int(x) for x in line.split()))
    codes = [code for code, _, _ in pairs]
    if codes != PAIR_CODES[:len(codes)]:
        fail("%s: the codes are not given out in order" % PAIRS_FILE)
    peak = collections.defaultdict(int)  # as train() counts it
    for code, first, second in pairs:
        peak[code] = max(peak[first] + 1, peak[second])
        if peak[code] > DEPTH:
            fail("%s: the pair %d nests deeper than DEPTH, %d: run --retrain"
                 % (PAIRS_FILE, code, DEPTH))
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


def pack(text, pairs, phrases):
    sequence = pair_codes(text, pairs)
    for number, phrase in enumerate(phrases, 1):
        sequence = merge_phrase(sequence, phrase, number)
    table = {code: (first, second) for code, first, second in pairs}
    codes = sum((phrases[-code - 1] if code < 0 else [code] for code in sequence), [])
    if bytes(sum((expand(code, table) for code in codes), [])) != text.encode("ascii"):
        fail("a text does not unpack to itself: %r" % text)
    return sum(([PHRASE, -code] if code < 0 else [code] for code in sequence), []) + [0]


# ---------------------------------------------------------------------------
# The files
# ---------------------------------------------------------------------------

def c_escape(text):
    return text.replace("\\", "\\\\").replace('"', '\\"').replace("\n", "\\n")


def comment_of(text, width):
    shown = c_escape(text).replace("*/", "* /")
    return shown if len(shown) <= width else shown[:width - 3] + "..."


def files_text(texts, pairs, phrases):
    entries = sorted((text_hash(text), text) for text in texts)
    packed = {text: pack(text, pairs, phrases) for _, text in entries}
    plain = sum(len(text) + 1 for _, text in entries)
    phrase_bytes = [byte for phrase in phrases for byte in phrase]
    phrase_at = [0]  # where each begins, and where the last ends
    for phrase in phrases:
        phrase_at.append(phrase_at[-1] + len(phrase))
    phrase_low = [at & 0xFF for at in phrase_at]  # number 1 first
    # The first number of each 256 bytes from the second on (PackedTexts::phraseAt()).
    phrase_pages = [next(number for number, at in enumerate(phrase_at, 1) if at >> 8 >= page)
                    for page in range(1, (phrase_at[-1] >> 8) + 1)]
    stored = (sum(len(packed[text]) for _, text in entries) + 2 * SLOTS + len(phrase_bytes) +
              len(phrase_low) + len(phrase_pages) + 1)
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
        "// packed with the pairs and the phrases. The packed bytes are in PackedTexts.cpp.",
        "",
        '#include "./PackedText.h"',
        "",
        "namespace PackedTexts {",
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
        "// The packed texts (PackedText.h, PackedTexts.h): the pairs, by slot, the phrases,",
        "// then each text, in the order of their hashes.",
        "",
        '#include "./PackedTexts.h"',
        "",
        "namespace PackedTexts {",
        "",
        "const uint8_t PAIRS[SLOTS * 2] PROGMEM = {%s};" % ", ".join(
            "%d" % byte for pair in slots for byte in pair),
        "",
        "const uint8_t PHRASES[] PROGMEM = {%s};" % ", ".join("%d" % byte for byte in phrase_bytes
                                                              or [0]),
        "const uint8_t PHRASE_LOW[] PROGMEM = {%s};" % ", ".join("%d" % low for low in phrase_low),
        "const uint8_t PHRASE_PAGES[] PROGMEM = {%s};" % ", ".join(
            "%d" % number for number in phrase_pages + [PHRASE_PAGES_END]),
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
    return clang_format_tool.format_text(text, path, "gen_texts.py")


def main():
    parser = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    parser.add_argument("--check", action="store_true")
    parser.add_argument("--retrain", action="store_true")
    arguments = parser.parse_args()
    if arguments.retrain:
        with open(os.path.join(ROOT, PAIRS_FILE), "w", encoding="ascii") as handle:
            handle.write(pairs_text(train(collect())))
        print("wrote " + PAIRS_FILE)
        with open(os.path.join(ROOT, PHRASES_FILE), "w", encoding="ascii") as handle:
            handle.write(phrases_text(train_phrases(collect(), read_pairs())))
        print("wrote " + PHRASES_FILE)
    pairs = read_pairs()
    phrases = read_phrases()
    texts = collect()
    files = files_text(texts, pairs, phrases)
    if arguments.check:
        stale = [path for path, text in files.items()
                 if not os.path.exists(os.path.join(ROOT, path)) or read(path) != text]
        if stale:
            fail("\n".join("%s is not what scripts/texts/gen_texts.py writes now from the "
                           "sources: run scripts/texts/gen_texts.py" % path for path in stale))
        return
    for path, text in files.items():
        os.makedirs(os.path.dirname(os.path.join(ROOT, path)), exist_ok=True)
        with open(os.path.join(ROOT, path), "w", encoding="ascii") as handle:
            handle.write(text)
        print("wrote " + path)


if __name__ == "__main__":
    main()
