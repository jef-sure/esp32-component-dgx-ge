"""
The robot of the example hello for test_tcl_actor.c, into a directory: hello.pack and hello_pack.h, made of the example's
own game_data/ (its scripts are BOT.tcl) as its build makes them; hello_bot.h, the same robot in .anim (hello_bot.anim)
assembled with the numbers that pack gives the pictures: its blob, the names of its scripts in their order; hello.tcmd,
those pictures by their names, for the example of dgx_ge_actor.tcmd.
"""
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(__file__), "..", "..", "tools"))
from dgx_ge_anim import assemble  # noqa: E402
from dgx_ge_pack import Pack  # noqa: E402

document, source, out = sys.argv[1:]
pack = Pack("HELLO")
pack.add_sprites(document)
pack.write(os.path.join(out, "hello.pack"), os.path.join(out, "hello_pack.h"))
images = {name: i for i, (name, *_) in enumerate(pack.images)}


def write(name, lines):
    with open(os.path.join(out, name), "w", encoding="utf-8") as f:
        f.write("\n".join(lines) + "\n")


with open(source, encoding="utf-8") as f:
    made = assemble(f.read(), images=images)
write("hello_bot.h", ["/* made by make_hello_bot.py from hello_bot.anim */", "#pragma once", "#include <stdint.h>", "",
                      "static const uint8_t hello_bot[] = {" + ", ".join(str(b) for b in made.blob) + "};",
                      "static const char *const hello_bot_scripts[] = {" + ", ".join(f'"{s}"' for s in made.scripts) + "};",
                      f"#define HELLO_BOT_SCRIPTS {len(made.scripts)}"])
write("hello.tcmd", ["# made by make_hello_bot.py: the pictures of hello's pack",
                     "enum image " + " ".join(f"{{{name} {i}}}" for name, i in images.items())])
