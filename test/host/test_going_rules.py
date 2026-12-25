"""
Transitions in the tools: an exit's time in the graph (a whole number 1..65535, none: 0, the engine's), the graph's
version and an exit's ten bytes.
"""
import os
import struct
import sys

sys.path.insert(0, os.path.join(os.path.dirname(__file__), "..", "..", "tools"))
from dgx_ge_graph import VERSION, Graph  # noqa: E402

failed = []


def check(ok, what):
    if not ok:
        failed.append(what)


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
