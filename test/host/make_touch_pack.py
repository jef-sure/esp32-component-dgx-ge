"""
The pack of test_touch.c: a room of 4 x 3 cells, 8 x 8 points each, and another on its right; a wall, a slab of a
floor, a cloth, a post;
one who feels what is solid about the masks of its picture, and one who watches for touching it.
"""
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(__file__), "..", "..", "tools"))
from dgx_ge_pack import Pack  # noqa: E402
from dgx_ge_graph import Graph  # noqa: E402

pack = Pack("TC")
art = pack.add_set("ART", [(16 * i, 0, 0) for i in range(1, 16)])
box = pack.add_image("BOX", art, 5, 4, [1] * 20, 4, (2, 3))
bare = pack.add_image("BARE", art, 2, 2, [2] * 4, 4, (0, 1))
brick = pack.add_image("BRICK", art, 8, 8, [3] * 64, 4, (0, 7))
pack.name_mask(1, "BODY")
pack.name_mask(2, "FEET")
pack.name_mask(3, "HAND")
pack.name_mask(4, "WIDE")
pack.add_mask(box, 1, -2, -3, 5, 4, [1] * 20)     # the whole picture
pack.add_mask(box, 2, -1, 0, 3, 1, [1] * 3)       # the middle of its lowest row
pack.add_mask(box, 3, 3, -2, 1, 1, [1])           # a point in front of it, where the way it faces and its turn are seen
pack.add_mask(box, 4, -60, 0, 121, 1, [1] * 121)  # over many cells

here = os.path.join(os.path.dirname(os.path.abspath(__file__)), "kinds", "touch")
pack.add_kinds([(name, os.path.join(here, name + ".tcl")) for name in ("FEELER", "WATCHER")])

pack.add_tileset("TILES", 8, 8, [
    {"name": "wall", "bodies": [{"dx": 0, "dy": 0, "w": 8, "h": 8}], "pieces": [{"image": brick, "slot": 0}]},
    {"name": "floor", "bodies": [{"dx": 0, "dy": -6, "w": 8, "h": 2}], "pieces": [{"image": bare, "dy": -6, "slot": 0}]},
    # nobody is stopped by it, though it has a body
    {"name": "cloth", "bodies": [{"dx": 0, "dy": 0, "w": 8, "h": 8}], "pieces": [{"image": brick, "slot": 0}]},
    {"name": "post", "bodies": [{"dx": 3, "dy": 0, "w": 3, "h": 8}], "pieces": [{"image": bare, "dx": 3, "slot": 0}]},
], ["back"])

pack.add_crowd("CROWD", 4, (0, 0, 32, 24), [{"kind": "FEELER", "side": 1}, {"kind": "WATCHER", "side": 1}],
               groups=[{"kind": "FEELER", "count": 1, "area": (4, 15, 1, 1)}, {"kind": "WATCHER", "count": 1, "area": (4, 2, 1, 1)}])

graph = Graph("MAPS")
graph.map("house")
one, two = graph.scene("house", 1), graph.scene("house", 2)
graph.side(one, "right", two)
graph.side(two, "left", one)
graph.entry(one, "start", 0, 0)
graph.start(one, "start")
pack.add_graph(graph)
pack.write(sys.argv[1], sys.argv[2])
