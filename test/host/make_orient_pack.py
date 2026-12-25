"""
The pack of test_orient.c: an actor's orientation (its mirror and its quarter turn). A picture of every pixel its own
value, its masks and points; a kind whose scripts turn it (by a number, a param, a variable of the game; into a turn),
move it in its axes, read the turn, sense another, watch a mask in front; a show and a crowd whose actors and pictures
are turned.
"""
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(__file__), "..", "..", "tools"))
from dgx_ge_pack import Pack  # noqa: E402

pack = Pack("OR")
art = pack.add_set("ART", [(16 * i, 0, 0) for i in range(1, 16)])
# 5 x 3, its origin at column 1, row 2: the pixels 1..15 row by row, so every one tells where it went
pack.add_image("ARROW", art, 5, 3, list(range(1, 16)), 4, (1, 2))
pack.add_image("HILT", art, 3, 1, [1, 2, 3], 4, (0, 0))
pack.add_image("BAR", art, 6, 1, [5] * 6, 4, (0, 0))  # long and thin: turned, it stands upright
arrow, hilt = 0, 1
pack.name_mask(1, "BODY")
pack.name_mask(2, "FEET")
# the body: the picture but its top right corner; the feet: its bottom row
pack.add_mask(arrow, 1, -1, -2, 5, 3, [1, 1, 1, 1, 0,  1, 1, 1, 1, 1,  1, 1, 1, 1, 1])
pack.add_mask(arrow, 2, -1, 0, 5, 1, [1, 1, 1, 1, 1])
pack.add_point(arrow, "hand", 3, -1, 1)  # forward and up of the origin
pack.add_point(hilt, "hand", 1, 0)       # where the hilt is held
pack.add_variable("facing", 0)

pack.add_kinds([("TURNER", os.path.join(os.path.dirname(os.path.abspath(__file__)), "kinds", "orient", "TURNER.tcl"))])

pack.add_show("SHOW", pictures=[{"picture": "ARROW", "x": 10, "y": 10, "rotation": 90}, {"picture": "HILT", "x": 30, "y": 10}],
              actors=[{"name": "one", "kind": "TURNER", "x": 20, "y": 20, "flip": True, "rotation": 270},
                      {"name": "two", "kind": "TURNER", "x": 40, "y": 20}],
              cues=[(1000, "end", None)])
pack.add_crowd("CROWD", 8, (0, 0, 200, 200), [{"kind": "TURNER", "side": 1}],
               groups=[{"kind": "TURNER", "count": 2, "area": (10, 10, 50, 50), "rotation": 180},
                       {"kind": "TURNER", "count": 4, "area": (100, 100, 50, 50), "rotation": "any"}])

out = sys.argv[1]
pack.write(out, sys.argv[2])
