"""
The pack of test_rooms.c: a house of five rooms of 4 x 3 cells, 8 x 8 points each, that does not lie flat, and a yard; the
tiles of its cells, the lives of three of them; things that lie on its floors, one who asks of its cells; a board that falls
through the rooms and a mouse that runs through them.
"""
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(__file__), "..", "..", "tools"))
from dgx_ge_pack import Pack  # noqa: E402
from dgx_ge_graph import Graph  # noqa: E402

pack = Pack("RM")
art = pack.add_set("ART", [(16 * i, 0, 0) for i in range(1, 16)])
dot = pack.add_image("DOT", art, 2, 2, [1, 2, 3, 4], 4, (0, 1))
brick = pack.add_image("BRICK", art, 8, 8, [1 + (i % 7) for i in range(64)], 4, (0, 7))
slab = pack.add_image("SLAB", art, 8, 2, [5] * 16, 4, (0, 1))
lip = pack.add_image("LIP", art, 3, 2, [6] * 6, 4, (0, 1))
bars = pack.add_image("BARS", art, 2, 8, [7] * 16, 4, (0, 7))
pack.add_sound("CRACK", samples=[0, 1000, -1000, 0], rate=8000)

here = os.path.join(os.path.dirname(os.path.abspath(__file__)), "kinds", "rooms")
pack.add_kinds([(name, os.path.join(here, name + ".tcl")) for name in ("GATE", "LOOSE", "POT", "SHARD", "ASKER", "PLANK", "BOARD", "MOUSE")])

SLAB = {"dx": 0, "dy": -6, "w": 8, "h": 2}  # the top of its cell
pack.add_tileset("TILES", 8, 8, [
    {"name": "wall", "solid": {"top": True, "left": True, "right": True, "bottom": True}, "pieces": [{"image": brick, "slot": 0}]},
    # its lip is laid with the cell on its right, only where that is empty: a neighbour's piece, and a rule of neighbours
    {"name": "floor", "bodies": [SLAB], "pieces": [
        {"image": slab, "dy": -6, "slot": 0},
        {"image": lip, "dx": 8, "dy": -6, "slot": 0, "with": "right", "around": {"right": "empty"}},
    ]},
    # it goes up by its modifier; its look is the same from 4 on
    {"name": "gate", "life": "GATE", "bodies": [{"dx": 6, "dy": 0, "w": 2, "h": "8 - $mod"}],
     "pieces": [{"image": bars, "dx": 6, "dy": "-min($mod, 4)", "slot": 1}]},
    {"name": "loose", "life": "LOOSE", "bodies": [SLAB], "pieces": [{"image": slab, "dy": -6, "slot": 0}]},
    # a floor from the middle of its cell to the middle of the next
    {"name": "shelf", "life": "LOOSE", "bodies": [{"dx": 4, "dy": -6, "w": 8, "h": 2}], "pieces": [{"image": slab, "dx": 4, "dy": -6, "slot": 0}]},
    # moss hangs from above only where a wall is over it
    {"name": "moss", "pieces": [{"image": dot, "dx": "$shade", "dy": -4, "slot": 0}, {"image": lip, "slot": 1, "around": {"up": "wall"}}]},
    # a post: a lip of its own where a wall is over it to the right, one laid with the cell on its right where a wall is left of it
    {"name": "post", "pieces": [
        {"image": dot, "slot": 0},
        {"image": lip, "slot": 0, "around": {"up_right": "wall"}},
        {"image": lip, "dx": 8, "slot": 0, "with": "right", "around": {"left": "wall"}},
    ]},
    # a floor that opens by its modifier, the tile the same
    {"name": "hatch", "bodies": [{**SLAB, "when": "$mod < 2"}], "pieces": [{"image": slab, "dy": -6, "slot": 0, "when": "$mod < 2"}]},
    {"name": "water", "pieces": [{"cycle": [(dot, 100), (slab, 100)], "slot": 0}]},
    # a floor whose life lets a board fall
    {"name": "plank", "life": "PLANK", "bodies": [SLAB], "pieces": [{"image": slab, "dy": -6, "slot": 0}]},
], ["back", "front"], fields={"shade": ("variant", 0, 2)})

# the rooms 1 and 2 side by side, 3 under 1, 4 under 2, no way between 3 and 4; 5 right of 2, and from it right to 1 again
graph = Graph("MAPS")
graph.map("house")
graph.map("yard")
r = {n: graph.scene("house", n) for n in (3, 1, 2, 5, 4)}  # the numbers of scenes are not those of rooms
yard = graph.scene("yard", 0)
for a, side, b, back in ((1, "right", 2, "left"), (1, "down", 3, "up"), (2, "down", 4, "up"), (2, "right", 5, "left")):
    graph.side(r[a], side, r[b])
    graph.side(r[b], back, r[a])
graph.side(r[5], "right", r[1])
graph.side(r[3], "down", yard)  # out of the map
graph.entry(r[1], "start", 0, 0)
graph.start(r[1], "start")
pack.add_graph(graph)
pack.write(sys.argv[1], sys.argv[2])
