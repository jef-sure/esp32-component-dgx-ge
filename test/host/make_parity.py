"""
The scripts of parity.anim for test_tcl_parity.c: parity_anim.h, the blob of the animation, the names of its scripts,
events and params in their order, and the parts of it that a kind of Tcl takes as they are (its rules and their groups,
the values its params start with, its pockets and stack); and parity.tcmd, the names of the pack for tcl_parity.tcl,
so both machines have the same numbers.
"""
import os
import struct
import sys

sys.path.insert(0, os.path.join(os.path.dirname(__file__), "..", "..", "tools"))
from dgx_ge_anim import assemble, groups_of  # noqa: E402

IMAGES = {"STAND": 1, "WALK_1": 2, "WALK_2": 3, "TURN": 4, "FALLEN": 5, "BLADE_1": 6, "BLADE_2": 7}
MASKS = {"BODY": 0, "FEET": 1, "TIP": 2}
KIND = ("WALKER", 7)  # the animation itself as a kind of the pack: its scripts make more of it appear
POINTS = {"hand": 4, "off": 0, "belt": 255}  # where things are held; belt is one more than an actor holds at
TIMERS = ["clock", "bomb"]
MUSICS = ["theme", "boss"]
GAME_VARS = ["score", "lives", "light"]  # as tcl_game.tcmd has them
EXITS = {"door": 3, "lift": 4}  # go <exit> of tcl_parity.tcl; in parity.anim the signal it is


def array(ctype, name, items):
    """An array of C; one of no items holds a 0, which nobody reads."""
    return f"static {ctype} {name}[] = {{" + ", ".join(str(i) for i in items or [0]) + "};"


def names(name, items):
    return array("const char *const", name, [f'"{i}"' for i in items])


source, out = sys.argv[1], sys.argv[2]
with open(source, encoding="utf-8") as f:
    made = assemble(f.read(), images=IMAGES, points=POINTS, masks=MASKS, own=KIND, timers=TIMERS, musics=MUSICS, game_vars=GAME_VARS)

blob = made.blob
scripts, events, params, _, rules, pockets, stack = struct.unpack_from("<HHHHHBB", blob, 6)
at_params = 20 + 2 * scripts
at_rules = at_params + 2 * params
at_groups = at_rules + 4 * rules
groups = groups_of(blob)

lines = ["/* made by make_parity.py from parity.anim */", "#pragma once", "#include <stdint.h>", "",
         array("const uint8_t", "parity_blob", list(blob)),
         names("parity_scripts", made.scripts),
         names("parity_events", made.events),
         names("parity_params", made.params),
         array("const int32_t", "parity_initial", list(struct.unpack_from(f"<{params}h", blob, at_params))),
         array("const uint8_t", "parity_rules", list(blob[at_rules:at_groups])),
         array("const uint8_t", "parity_groups", list(blob[at_groups:at_groups + groups * ((scripts + 7) // 8)]))]
lines += [f"#define PARITY_{name} {number}" for name, number in
          (("SCRIPTS", scripts), ("EVENTS", events), ("PARAMS", params), ("RULES", rules), ("GROUPS", groups),
           ("POCKETS", pockets), ("STACK", stack))]
lines += [f"#define PARITY_EV_{e.upper()} {i}" for i, e in enumerate(made.events)]
lines.append(f"#define PARITY_KIND {KIND[1]}")
with open(os.path.join(out, "parity_anim.h"), "w", encoding="utf-8") as f:
    f.write("\n".join(lines) + "\n")

with open(os.path.join(out, "parity.tcmd"), "w", encoding="utf-8") as f:
    f.write("# made by make_parity.py: the names of the pack for tcl_parity.tcl\n")
    numbered = {"image": {**IMAGES, "none": -1}, "point": POINTS, "mask": MASKS, "kind": {"any": -1, "cell": -2, **dict([KIND])}, "exit": EXITS,
                "timer": {name: i for i, name in enumerate(TIMERS)}, "music": {name: i for i, name in enumerate(MUSICS)}}
    for kind, members in numbered.items():
        f.write(f"enum {kind} " + " ".join(f"{{{name} {number}}}" for name, number in members.items()) + "\n")
