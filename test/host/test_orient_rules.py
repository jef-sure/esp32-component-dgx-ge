"""
An actor's orientation in the packer: the rotation of a show's pictures and actors and of a crowd's groups.
"""
import os
import struct
import sys
import tempfile

sys.path.insert(0, os.path.join(os.path.dirname(__file__), "..", "..", "tools"))
from dgx_ge_pack import Pack  # noqa: E402

failed = []


def check(ok, what):
    if not ok:
        failed.append(what)


# the packer: a show's pictures and actors turned, a crowd's groups (any: by the dice); a rotation not of quarter turns refused
pack = Pack("T")
s = pack.add_set("S", [(1, 2, 3)])
pack.add_image("P", s, 1, 1, [1], 4)
with tempfile.TemporaryDirectory() as folder:
    with open(os.path.join(folder, "K.tcl"), "w") as f:
        f.write("oo::class create K {method s {} {hold}}\n")
    pack.add_kinds([("K", os.path.join(folder, "K.tcl"))])
pack.add_show("SHOW", pictures=[{"picture": "P", "rotation": 90}, {"picture": "P", "flip": True}],
              actors=[{"name": "a", "kind": "K", "flip": True, "rotation": 270}, {"name": "b", "kind": "K", "rotation": -90}], cues=[(0, "end", None)])
b = pack.blobs[-1][1]
check(struct.unpack_from("<IH", b, 0) == (0x48534744, 2), "a show of version 2")
check(b[12 + 7] == 0 and b[12 + 9] == 1 and b[22 + 7] == 1 and b[22 + 9] == 0, "the pictures: flags, turn")
check(b[32 + 8] == 1 | 3 << 1 and b[42 + 8] == 3 << 1, "the actors: facing left, turned")
pack.add_crowd("CROWD", 4, (0, 0, 10, 10), [{"kind": "K"}], groups=[{"kind": "K", "rotation": 180}, {"kind": "K", "rotation": "any", "flip": "either"}])
b = pack.blobs[-1][1]
check(struct.unpack_from("<IH", b, 0) == (0x52434744, 2) and b[24 + 8 + 12:24 + 8 + 14] == bytes([0, 2]) and b[24 + 8 + 16 + 12:24 + 8 + 16 + 14] == bytes([2, 4]),
      "a crowd of version 2: its groups' flip and turn")
for bad in (45, "90", 1.5, True):
    try:
        pack.add_show("BAD", pictures=[{"picture": "P", "rotation": bad}], cues=[(0, "end", None)])
        failed.append(f"a show's rotation {bad!r} taken")
    except ValueError:
        pass
    try:
        pack.add_crowd("BAD", 4, (0, 0, 10, 10), [{"kind": "K"}], groups=[{"kind": "K", "rotation": bad}])
        failed.append(f"a crowd's rotation {bad!r} taken")
    except ValueError:
        pass
print("test_orient_rules.py: ok" if not failed else "test_orient_rules.py: " + "\n".join(failed))
sys.exit(1 if failed else 0)
