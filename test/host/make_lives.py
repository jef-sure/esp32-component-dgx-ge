"""
Lives of cells assembled as test_tcl_actor.c reads them: of each file tcl_<name>.anim the blob of the animation,
<name>_anim, the names of its scripts in their order, <name>_scripts, and the numbers of its events, <NAME>_<EVENT>.
"""
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(__file__), "..", "..", "tools"))
from dgx_ge_anim import assemble  # noqa: E402

*sources, out = sys.argv[1:]
lines = ["/* made by make_lives.py */", "#pragma once", "#include <stdint.h>", ""]
for source in sources:
    name = os.path.basename(source).removeprefix("tcl_").removesuffix(".anim")
    with open(source, encoding="utf-8") as f:
        made = assemble(f.read())
    lines.append(f"static const uint8_t {name}_anim[] = {{" + ", ".join(str(b) for b in made.blob) + "};")
    lines.append(f"static const char *const {name}_scripts[] = {{" + ", ".join(f'"{s}"' for s in made.scripts) + "};")
    lines += [f"#define {name.upper()}_{e.upper()} {i}" for i, e in enumerate(made.events)]
with open(out, "w", encoding="utf-8") as f:
    f.write("\n".join(lines) + "\n")
