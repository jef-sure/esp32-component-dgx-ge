"""
The bot of hello (examples/hello/game_data/BOT.anim) assembled as test_tcl_actor.c reads it: the blob of the
animation, the names of its scripts in their order and its events, as a C header. Its pictures take the numbers
hello's set gives them, as tcl_hello.tcmd does for the bot of Tcl.
"""
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(__file__), "..", "..", "tools"))
from dgx_ge_anim import assemble  # noqa: E402

IMAGES = {"BOT_HOP": 0, "BOT_STAND": 1, "BOT_WALK_1": 2, "BOT_WALK_2": 3}

source, out = sys.argv[1], sys.argv[2]
with open(source, encoding="utf-8") as f:
    made = assemble(f.read(), images=IMAGES)
lines = ["/* made by make_hello_bot.py from BOT.anim of hello */", "#pragma once", "#include <stdint.h>", ""]
lines.append("static const uint8_t hello_bot[] = {" + ", ".join(str(b) for b in made.blob) + "};")
lines.append("static const char *const hello_bot_scripts[] = {" + ", ".join(f'"{s}"' for s in made.scripts) + "};")
lines.append(f"#define HELLO_BOT_SCRIPTS {len(made.scripts)}")
for i, e in enumerate(made.events):
    lines.append(f"#define HELLO_BOT_{e.upper()} {i}")
with open(out, "w", encoding="utf-8") as f:
    f.write("\n".join(lines) + "\n")
