"""
Tints and transitions in the tools: the step tint of a script (its layer a constant of the first three, the color and
how much expressions; constants out of range refused), the explainer's words for it; an exit's time in the graph (a
whole number 1..65535, none: 0, the engine's), the graph's version and an exit's ten bytes.
"""
import os
import struct
import sys

sys.path.insert(0, os.path.join(os.path.dirname(__file__), "..", "..", "tools"))
from dgx_ge_anim import OP, AnimError, Expr, assemble  # noqa: E402
from dgx_ge_explain import explain  # noqa: E402
from dgx_ge_graph import VERSION, Graph  # noqa: E402

failed = []


def check(ok, what):
    if not ok:
        failed.append(what)


HEAD = "param k 3\nscript s\n"


def code_of(line):
    """The code of a script of that line and a hold: after the header (20), one script (2), one param (2)."""
    return assemble(HEAD + f"    {line}\n    hold\n").blob[24:]


check(OP["TINT"] == 51, "the number of the step")
rgb = Expr("0xFF40C0", {}, {}, False, "t").code()
amount = Expr("k * 10", {}, {"k": (0, 3)}, False, "t").code()
check(code_of("tint 1, 0xFF40C0, k * 10") == bytes([OP["TINT"], 1]) + rgb + amount + bytes([OP["HOLD"]]), "tint 1, a color, a worked-out amount")
check(code_of("tint 0, 0, 0")[:2] == bytes([OP["TINT"], 0]), "the first layer")
for line in ("tint 3, 0, 0", "tint -1, 0, 0", "tint k, 0, 0", "tint 1, 0x1000000, 5", "tint 1, -1, 5", "tint 1, 0, 256", "tint 1, 0",
             "tint 1, 0, 0, 0", "tint"):
    try:
        assemble(HEAD + f"    {line}\n    hold\n")
        failed.append(f"taken: {line}")
    except AnimError:
        pass
for lang, words in (("en", "the frame tinted, layer 1: color 0xFF40C0, k * 10 of 255"), ("ru", "окраска кадра, слой 1: цвет 0xFF40C0, сила k * 10 из 255")):
    told = explain(HEAD + "    tint 1, 0xFF40C0, k * 10\n    frame 0 100ms\n    hold\n", lang)
    check(words in told, f"{lang}: {words} not in {told}")

# the graph: version 4, an exit of ten bytes, its time last (0: none said)
check(VERSION == 4, "the graph's version")
g = Graph("G")
g.map("m")
a, b = g.scene("m", 1), g.scene("m", 2)
g.exit(a, "door", b, "in", "fade", ms=600)
g.exit(a, "hatch", b, "in", "wipe")
g.entry(b, "in", 1, 2)
g.entry(a, "in", 3, 4)
g.start(a, "in")
blob = g.blob(lambda name: 0xFFFF, lambda e: 0)
exits_at = 18 + 6 + 16 * 2
check(struct.unpack_from("<H", blob, 4)[0] == 4 and struct.unpack_from("<HHBBBBH", blob, exits_at) == (0, 1, 0, 0, 1, 0, 600), "the door: fade, 600 ms")
check(struct.unpack_from("<HHBBBBH", blob, exits_at + 10) == (0, 1, 1, 0, 2, 0, 0), "the hatch: wipe, the engine's time")
for bad in (0, 65536, -5, 1.5, True, "400"):
    try:
        Graph("H").exit(0, "x", 0, "in", "fade", ms=bad)
        failed.append(f"taken: ms={bad!r}")
    except ValueError:
        pass

print("test_going_rules.py: ok" if not failed else "test_going_rules.py: " + "\n".join(failed))
sys.exit(1 if failed else 0)
