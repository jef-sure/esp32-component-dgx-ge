"""
The pack of test_glue.c for the room the maps of colors take: sets of a few colors and pictures of 4 bits only, as a
small game has them (test.pack has pictures of 8 bits too).
"""
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(__file__), "..", "..", "tools"))
from dgx_ge_pack import Pack  # noqa: E402

pack = Pack("FEW")
hero = pack.add_set("HERO", [(255, 0, 0), (0, 255, 0), (0, 0, 255)])
land = pack.add_set("LAND", [(90, 60, 30), (20, 120, 20)])
pack.add_image("HERO", hero, 3, 2, [1, 2, 3, 0, 3, 1], 4)
pack.add_image("LAND", land, 2, 2, [1, 2, 2, 1], 4)
pack.write(sys.argv[1], sys.argv[2])
