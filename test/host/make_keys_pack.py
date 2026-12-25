"""
The pack of test_keys.c: the keys rules of an animation (keys of the language, dgx_ge_actor_control). A kind whose
scripts answer the buttons: a jump that uses its buttons, a turn by the arrow back, a crouch only from a set of
pictures, a piece of rules every row includes (stop when dead), a signal the game answers, lines that go on and
lines that stop; a script that reads a button in its own step; a kind with no keys rules.
"""
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(__file__), "..", "..", "tools"))
from dgx_ge_pack import Pack  # noqa: E402

pack = Pack("KY")
art = pack.add_set("ART", [(16 * i, 0, 0) for i in range(1, 16)])
for name in ("STAND", "STAND_2", "LEAP", "TURNED", "CROUCH", "RUN"):
    pack.add_image(name, art, 1, 1, [1], 4, (0, 0))

here = os.path.join(os.path.dirname(os.path.abspath(__file__)), "kinds", "keys")
pack.add_kinds([(name, os.path.join(here, name + ".tcl")) for name in ("HERO", "PLAIN")])


pack.write(sys.argv[1], sys.argv[2])
