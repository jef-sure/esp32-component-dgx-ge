"""
The example hello for test_tcl_actor.c, into a directory: hello.pack and hello_pack.h, made of the example's own game_data/
as its build makes them; and hello.tcmd, its pictures by their names, for the example of dgx_ge_actor.tcmd.
"""
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(__file__), "..", "..", "tools"))
from dgx_ge_pack import Pack  # noqa: E402

document, out = sys.argv[1:]
pack = Pack("HELLO")
pack.add_sprites(document)
pack.write(os.path.join(out, "hello.pack"), os.path.join(out, "hello_pack.h"))
with open(os.path.join(out, "hello.tcmd"), "w", encoding="utf-8") as f:
    f.write("# made by make_hello.py: the pictures of hello's pack\n"
            "enum image " + " ".join(f"{{{name} {i}}}" for i, (name, *_) in enumerate(pack.images)) + "\n")
