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
ENABLE1_HIGH = 2    # DEC4, TRI: the (first) enable is active high

# How many of an element's pins are outputs; they are the last ones. One,
# unless the kind is listed here. (BoardSim.h has the same numbers.)
OUTPUT_PINS = {"DEC4": 4, "DFF": 2, "ROM": 8, "DIV_2_5": 4, "BCD_COUNTER": 4, "FD1771": 9,
               "MONOSTABLE": 2, "RAM4": 4}


def output_pins(kind, param):
    """A delay line has as many outputs as it has taps, which is its param."""
    return param if kind == "DELAY_LINE" else OUTPUT_PINS.get(kind, 1)


def gates(kind, groups, flags=0):
    """Gates of one kind: each group is (input pins, output pin)."""
    return [(kind, flags, 0, list(inputs) + [output]) for inputs, output in groups]


QUAD_2_INPUT = [((1, 2), 3), ((4, 5), 6), ((9, 10), 8), ((12, 13), 11)]
HEX_1_INPUT = [((1,), 2), ((3,), 4), ((5,), 6), ((9,), 8), ((11,), 10), ((13,), 12)]


def tri_state(kind):
    """74LS367/368: enable 1 gates four channels, enable 15 gates two."""
    channels = [(2, 1, 3), (4, 1, 5), (6, 1, 7), (10, 1, 9), (12, 15, 11), (14, 15, 13)]
    return [(kind, 0, 0, [i, enable, o]) for i, enable, o in channels]


def octal_buffer(kind):
    """74LS240/244: enable 1 gates four channels one way, enable 19 four the other."""
    channels = [(2, 1, 18), (4, 1, 16), (6, 1, 14), (8, 1, 12),
                (11, 19, 9), (13, 19, 7), (15, 19, 5), (17, 19, 3)]
    return [(kind, 0, 0, [i, enable, o]) for i, enable, o in channels]


def octal_transceiver():
    """74LS245: A0-A7 on pins 2-9, B0-B7 on pins 18-11. A to B while pin 1 is
    high, B to A while it is low; either only while pin 19 is low."""
    pairs = [(2 + i, 18 - i) for i in range(8)]
    return ([("TRI", ENABLE1_HIGH, 0, [a, 1, 19, b]) for a, b in pairs] +
            [("TRI", 0, 0, [b, 1, 19, a]) for a, b in pairs])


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
    "74LS08": gates("AND", QUAD_2_INPUT),
    "74LS02": gates("NOR", [((2, 3), 1), ((5, 6), 4), ((8, 9), 10), ((11, 12), 13)]),
    "74LS04": gates("INV", HEX_1_INPUT),
    "74C04": gates("INV", HEX_1_INPUT),
    "74LS14": gates("INV", HEX_1_INPUT),  # Schmitt-trigger inputs: the same to the model
    "74LS05": gates("INV", HEX_1_INPUT, OPEN_COLLECTOR),
    "7416": gates("INV", HEX_1_INPUT, OPEN_COLLECTOR),
    "4049B": gates("INV", [((3,), 2), ((5,), 4), ((7,), 6), ((9,), 10), ((11,), 12), ((14,), 15)]),
    # Dual peripheral driver: two NANDs with open-collector outputs.
    "75452": gates("NAND", [((1, 2), 3), ((6, 7), 5)], OPEN_COLLECTOR),
    "74LS11": gates("AND", [((1, 2, 13), 12), ((3, 4, 5), 6), ((9, 10, 11), 8)]),
    "74LS10": gates("NAND", [((1, 2, 13), 12), ((3, 4, 5), 6), ((9, 10, 11), 8)]),
    "74LS20": gates("NAND", [((1, 2, 4, 5), 6), ((9, 10, 12, 13), 8)]),
    "74LS30": gates("NAND", [((1, 2, 3, 4, 5, 6, 11, 12), 8)]),
    "74LS367": tri_state("TRI"),
    "74LS368": tri_state("TRI_INV"),
    "74LS244": octal_buffer("TRI"),
    "74LS244_Split": octal_buffer("TRI"),
    "74LS240": octal_buffer("TRI_INV"),
    "74LS240_Split": octal_buffer("TRI_INV"),
    # Quad bus transceiver: A to B while pin 1 is low, B to A while pin 13 is high.
    "74LS243": ([("TRI", 0, 0, [a, 1, b]) for a, b in [(3, 11), (4, 10), (5, 9), (6, 8)]] +
                [("TRI", ENABLE1_HIGH, 0, [b, 13, a]) for a, b in [(3, 11), (4, 10), (5, 9), (6, 8)]]),
    "74LS245": octal_transceiver(),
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
    # The 156 with totem-pole outputs.
    "74LS155": [
        ("DEC4", ENABLE1_HIGH, 0, [13, 3, 1, 2, 7, 6, 5, 4]),
        ("DEC4", 0, 0, [13, 3, 15, 14, 9, 10, 11, 12]),
    ],
    # Dual 2-to-4 decoder with one enable each; it stands in both places.
    "74LS139": [
        ("DEC4", 0, 0, [2, 3, 1, 1, 4, 5, 6, 7]),
        ("DEC4", 0, 0, [14, 13, 15, 15, 12, 11, 10, 9]),
    ],
    # Dual D flip-flop. Pins: d, clock, preset, clear, q, qn.
    "74LS74": [("DFF", 0, 0, [2, 3, 4, 1, 5, 6]), ("DFF", 0, 0, [12, 11, 10, 13, 9, 8])],
    "74LS175": d_flip_flops(9, 1, [(4, 2, 3), (5, 7, 6), (12, 10, 11), (13, 15, 14)]),
    "74LS174": d_flip_flops(9, 1, [(3, 2, 0), (4, 5, 0), (6, 7, 0), (11, 10, 0), (13, 12, 0),
                                   (14, 15, 0)]),
    "74LS273": d_flip_flops(11, 1, [(3, 2, 0), (4, 5, 0), (7, 6, 0), (8, 9, 0), (13, 12, 0),
                                    (14, 15, 0), (17, 16, 0), (18, 19, 0)]),
    # Decade counter: cp0, cp1, the two resets to 0, the two sets to 9, q0..q3.
    "74LS90": [("DIV_2_5", 0, 0, [14, 1, 2, 3, 6, 7, 12, 9, 8, 11])],
    # Dual decade counter: clock, enable, reset, q1..q4.
    "4518": [("BCD_COUNTER", 0, 0, [1, 2, 7, 3, 4, 5, 6]),
             ("BCD_COUNTER", 0, 0, [9, 10, 15, 11, 12, 13, 14])],
}

# Another name a schematic gives one of the parts here or in MEMORIES. An
# alias is taken only where its symbol agrees, pin by pin (gen_board.py):
# for a part of PART_TYPES, each pin an element reads is an input of the
# symbol and each pin it drives an output; a memory's pins are found by
# their names anyway, and a symbol without one of them is refused.
ALIASES = {
    "7404": "74LS04",     # the Japanese boards' RetroStack symbol of the 7404
    "DRAM_4116": "4116",  # the value the Japanese boards give their 4116s
}

# Memories and the floppy controller, by the schematic's value. Their pins
# are found by the names the KiCad symbol gives them, which the netlist
# carries.
#
#   kind, address pin names, then the kind's other pins by name.
DRAM_PINS = ("DRAM", ["A%d" % i for i in range(7)], ["IN", "~{WR}", "~{RAS}", "~{CAS}", "OUT"])
SRAM_2114_DATA = ["D%d" % i for i in range(4)]
MEMORIES = {
    "2102": ("RAM1", ["A%d" % i for i in range(10)], ["IN", "~{CE}", "R/~{W}", "OUT"]),
    # Four data pins that go both ways: read as inputs, then driven.
    "SRAM_2114": ("RAM4", ["A%d" % i for i in range(10)],
                  ["~{CE}", "~{WR}"] + SRAM_2114_DATA + SRAM_2114_DATA),
    "4116": DRAM_PINS,
    "MK4116": DRAM_PINS,
    "FD1771": ("FD1771", [], ["~{WE}", "~{CS}", "~{RE}", "A0", "A1", "~{MR}", "READY"] +
               ["DI%d" % i for i in range(8)] + ["~{INTRQ}"]),
}

# Retriggerable one-shots, by the schematic's value: for each half, the pins
# of its element (a, b, clear, q, qn), then its Cext and RCext pins. Its
# period comes from the netlist: the resistor from RCext to +5 V and the
# capacitor from RCext to Cext, 0.45 R C (the data sheet's, for large
# capacitors). The element carries it as param * 10^flags nanoseconds.
MONOSTABLES = {
    "74LS123": [((1, 2, 3, 13, 4), 14, 15), ((9, 10, 11, 5, 12), 6, 7)],
}
MONOSTABLE_K = 0.45

# Delay lines, by their library part: the name of the input pin and what the
# names of the taps begin with. The taps follow each other by their number.
DELAY_LINES = {"DDU_4_7835": ("Input", "Tr")}

# A crystal. The inverter whose input is on one of its pins is the oscillator:
# in the model it is a clock that turns over when told to.
CRYSTAL_LIBRARY_PART = "Crystal"

# ROMs are recognised by their library part ("ROM_2364_20L"): address pins
# A0.., data pins D0..D7, and every other signal pin is a chip select, active
# low when its name is written ~{...} and active high otherwise.
ROM_LIBRARY_PREFIX = "ROM_"

# Strapping blocks: a position whose pin n can be joined to the pin across
# from it - pin 17-n of 16, or pin 15-n of the 14 on Rev A, pin 2 of a
# Japanese board's two-pin jumper. For each board, the pairs (by their lower
# pin) that are joined in the configuration the model starts in. Others can
# be set by a test.
#
# The Japanese boards' three-pin jumpers (JP4-JP8 and JP10) are not straps of
# the model: their middle pin is joined to one end or the other, not across.
# Left open, each middle pin floats and reads high. On JP4 and JP5 that is
# what the switchable setting gives the character generator's flip-flop (both
# ends there pulled up); JP6-JP8 and JP10 choose PAL or NTSC for the video
# counters, which the model does not simulate.
STRAP_LIBRARY_PARTS = ("TRS80_Model_I_X3", "TRS80_Model_I_X71",
                       "TRS80_Model_I_X3_A", "TRS80_Model_I_X71_A",
                       "TRS80_Model_I_Jumper_2_Jap")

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
#
# The Japanese TEC 20 board (an 8K ROM at 0000 and a 4K ROM at 2000, each
# with its own select, as on Rev G). The decoder Z61 selects each 1K or 4K
# block; the jumpers of the Address Decoder sheet take three of them:
#   JP1  block 1000 selects ROM A, beside block 0000, which is wired
#   JP2  block 2000 selects ROM B
#   JP3  block 3000-33FF reads through the board's buffers, from the bus the
#        ROMs and the keyboard share: ROM socket D (memory_map.h)
#   JP9  +5 V to pin 1 of the monitor socket, which nothing of the model
#        reads: left open
STRAPS = {
    "reva": {"Z3": [3, 4, 5, 6, 7], "Z71": [1, 3, 5]},
    "revd": {"Z3": [3, 4, 5, 6, 7, 8], "Z71": [1, 3, 5]},
    "reve": {"Z3": [3, 4, 5, 6, 7, 8], "Z71": [1, 3, 5]},
    "revg": {"Z3": [2, 3, 4, 5, 6, 7, 8], "Z71": [1, 3, 5]},
    "jap20": {"JP1": [1], "JP2": [1], "JP3": [1], "JP9": []},
}

# Resistor networks with one common pin (pin 1): "R_Network08_Split".
RESISTOR_NETWORK_PREFIX = "R_Network"

# Resistor packs: separate resistors, pins 1-2, 3-4, ...: "R_Pack04_SIP_Split".
RESISTOR_PACK_PREFIX = "R_Pack"

# Keys and buttons: two pins that are joined while the switch is closed.
SWITCH_LIBRARY_PARTS = ("SW_Push",)

# A resistor between two signal nets is a wire to the model when it is small
# enough to pass a logic level; a larger one is ignored.
SERIES_RESISTOR_MAX_OHMS = 1000
