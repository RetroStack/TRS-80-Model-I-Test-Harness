"""What each part type does, for gen_board.py.

A part is described as a list of elements. An element is the smallest piece
with a behaviour of its own - one gate, one buffer channel, one flip-flop, one
memory chip - and is what the engine in test/support/boardsim/BoardSim.h
simulates. Faults are injected at its pins, and the parts ledger of the
firmware talks about "sections" of a chip: those are these elements.

Pin numbers are the package's, from the manufacturers' data sheets. KiCad
gives no pin names for most 74-series symbols, so they cannot be taken from
the netlist; for the memories they can, and are (see MEMORIES).

An element is a tuple (kind, flags, param, pins):
  kind   a name from BoardSim::Kind
  flags  OPEN_COLLECTOR, ...
  param  kind-specific, see BoardSim.h
  pins   package pin numbers in the order the kind expects; 0 for "no pin"
"""

OPEN_COLLECTOR = 1  # the output pulls low or lets go; it never drives high
ENABLE1_HIGH = 2    # DEC4: the first enable is active high

# How many of an element's pins are outputs; they are the last ones. One,
# unless the kind is listed here. (BoardSim.h has the same numbers.)
OUTPUT_PINS = {"DEC4": 4, "DFF": 2, "ROM": 8}


def gates(kind, groups, flags=0):
    """Gates of one kind: each group is (input pins, output pin)."""
    return [(kind, flags, 0, list(inputs) + [output]) for inputs, output in groups]


QUAD_2_INPUT = [((1, 2), 3), ((4, 5), 6), ((9, 10), 8), ((12, 13), 11)]
HEX_1_INPUT = [((1,), 2), ((3,), 4), ((5,), 6), ((9,), 8), ((11,), 10), ((13,), 12)]


def tri_state(kind):
    """74LS367/368: enable 1 gates four channels, enable 15 gates two."""
    channels = [(2, 1, 3), (4, 1, 5), (6, 1, 7), (10, 1, 9), (12, 15, 11), (14, 15, 13)]
    return [(kind, 0, 0, [i, enable, o]) for i, enable, o in channels]


def d_flip_flops(shared_clock, shared_clear, cells):
    """D flip-flops with a common clock and clear: each cell is (d, q, qn)."""
    return [("DFF", 0, 0, [d, shared_clock, 0, shared_clear, q, qn]) for d, q, qn in cells]


# By the schematic's value. A value that is not here is not simulated: its
# pins neither drive nor load anything in the model.
PART_TYPES = {
    "74LS00": gates("NAND", QUAD_2_INPUT),
    "74C00": gates("NAND", QUAD_2_INPUT),
    "74LS132": gates("NAND", QUAD_2_INPUT),
    "74LS32": gates("OR", QUAD_2_INPUT),
    "74LS02": gates("NOR", [((2, 3), 1), ((5, 6), 4), ((8, 9), 10), ((11, 12), 13)]),
    "74LS04": gates("INV", HEX_1_INPUT),
    "74C04": gates("INV", HEX_1_INPUT),
    "74LS05": gates("INV", HEX_1_INPUT, OPEN_COLLECTOR),
    "74LS11": gates("AND", [((1, 2, 13), 12), ((3, 4, 5), 6), ((9, 10, 11), 8)]),
    "74LS20": gates("NAND", [((1, 2, 4, 5), 6), ((9, 10, 12, 13), 8)]),
    "74LS30": gates("NAND", [((1, 2, 3, 4, 5, 6, 11, 12), 8)]),
    "74LS367": tri_state("TRI"),
    "74LS368": tri_state("TRI_INV"),
    # Quad 2-to-1 multiplexer: select 1, strobe 15; pins are select, strobe, a, b, y.
    "74LS157": [("MUX2", 0, 0, [1, 15, a, b, y])
                for a, b, y in [(2, 3, 4), (5, 6, 7), (11, 10, 9), (14, 13, 12)]],
    # Dual 2-to-4 decoder, open collector. Pins: select A, select B, the two
    # enables, outputs 0..3. Section 1 is enabled by 1C high and 1G low,
    # section 2 by 2C low and 2G low.
    "74LS156": [
        ("DEC4", OPEN_COLLECTOR | ENABLE1_HIGH, 0, [13, 3, 1, 2, 7, 6, 5, 4]),
        ("DEC4", OPEN_COLLECTOR, 0, [13, 3, 15, 14, 9, 10, 11, 12]),
    ],
    # Dual D flip-flop. Pins: d, clock, preset, clear, q, qn.
    "74LS74": [("DFF", 0, 0, [2, 3, 4, 1, 5, 6]), ("DFF", 0, 0, [12, 11, 10, 13, 9, 8])],
    "74LS175": d_flip_flops(9, 1, [(4, 2, 3), (5, 7, 6), (12, 10, 11), (13, 15, 14)]),
    "74LS174": d_flip_flops(9, 1, [(3, 2, 0), (4, 5, 0), (6, 7, 0), (11, 10, 0), (13, 12, 0),
                                   (14, 15, 0)]),
}

# Memories, by the schematic's value. Their pins are found by the names the
# KiCad symbol gives them, which the netlist carries.
#
#   kind, address pin names, then the kind's other pins by name.
MEMORIES = {
    "2102": ("RAM1", ["A%d" % i for i in range(10)], ["IN", "~{CE}", "R/~{W}", "OUT"]),
    "4116": ("DRAM", ["A%d" % i for i in range(7)], ["IN", "~{WR}", "~{RAS}", "~{CAS}", "OUT"]),
}

# ROMs are recognised by their library part ("ROM_2364_20L"): address pins
# A0.., data pins D0..D7, and every other signal pin is a chip select, active
# low when its name is written ~{...} and active high otherwise.
ROM_LIBRARY_PREFIX = "ROM_"

# Strapping blocks: a position whose pin n can be joined to the pin across
# from it - pin 17-n of 16, or pin 15-n of the 14 on Rev A. For each board,
# the pairs (by their lower pin) that are joined in the configuration the
# model starts in. Others can be set by a test.
STRAP_LIBRARY_PARTS = ("TRS80_Model_I_X3", "TRS80_Model_I_X71",
                       "TRS80_Model_I_X3_A", "TRS80_Model_I_X71_A")

# Every board as a machine with 16K of DRAM and ROM in both sockets.
#
# Rev G (one 8K ROM and one 4K ROM, each with its own select):
#   Z3  2..5: the four 4K blocks 4000-7FFF select the RAM
#       6:    block 2000 selects ROM B;  7, 8: blocks 0000 and 1000 select ROM A
#   Z71 1:    the multiplexer's seventh column bit is A13 (16K parts)
#       3:    the DRAMs' pin 13 is the seventh address bit (16K parts)
#       5:    CAS reaches the DRAMs only while the RAM is selected
#
# Rev D and E (two 4K ROMs on one select, told apart by A12): block 4000 is
# wired to the RAM select without a strap.
#   Z3  3..5: blocks 5000-7FFF select the RAM
#       6, 7, 8: blocks 2000, 0000 and 1000 select the ROMs
#   Z71 as on Rev G
#
# Rev A (14 pins): blocks 4000 and 0000 are wired without a strap.
#   Z3  3..5: blocks 5000-7FFF select the RAM;  6, 7: blocks 2000 and 1000 the ROMs
#   Z71 1, 3, 5: as on Rev G
STRAPS = {
    "reva": {"Z3": [3, 4, 5, 6, 7], "Z71": [1, 3, 5]},
    "revd": {"Z3": [3, 4, 5, 6, 7, 8], "Z71": [1, 3, 5]},
    "reve": {"Z3": [3, 4, 5, 6, 7, 8], "Z71": [1, 3, 5]},
    "revg": {"Z3": [2, 3, 4, 5, 6, 7, 8], "Z71": [1, 3, 5]},
}

# Resistor networks with one common pin (pin 1): "R_Network08_Split".
RESISTOR_NETWORK_PREFIX = "R_Network"

# Keys and buttons: two pins that are joined while the switch is closed.
SWITCH_LIBRARY_PARTS = ("SW_Push",)

# A resistor between two signal nets is a wire to the model when it is small
# enough to pass a logic level; a larger one is ignored.
SERIES_RESISTOR_MAX_OHMS = 1000
