"""
The packs of test_scripts.c, whose scripts are Tcl (dgx_ge_scripts.h). scripts.pack is the document of kinds/, a kind of
.anim and one of Tcl, with two more: a mouse that reads and gives the params of the cat by their names, and a slider, the
control of a page of settings. changed.pack is the same with another constant in a script. own.pack has a command of the
game's own (lamp.tcmd). The rest are packs a game cannot run: the top of their scripts ends with an error, waits, or
never ends.
"""
import os
import shutil
import sys

sys.path.insert(0, os.path.join(os.path.dirname(__file__), "..", "..", "tools"))
from PIL import Image  # noqa: E402

from dgx_ge_pack import Pack  # noqa: E402

here = os.path.dirname(os.path.abspath(__file__))
out = os.path.abspath(sys.argv[1])

MOUSE = """enum event push

oo::class create MOUSE {
    variable naps far
    constructor {} {set naps -1; set far -1}
    method looks {} {sense find CAT 100 sees; frame CAT_SIT 100; hold}
    method sees {found dx dy} {set far $found; if {$found >= 0} {set naps [its naps]}}
    method calls {} {appear CAT push 1 2 -with {naps 3}; frame CAT_SIT 100; hold}
}
on push looks calls now
"""

SLIDER = """
oo::class create SLIDER {
    variable value least most step
    constructor {} {set value 0; set least -2; set most 100000; set step 2}
    method rest {} {frame CAT_SIT 100; hold}
}
"""

LAMP = """
oo::class create LAMP {
    variable lit
    method burns {} {lamp 40; set lit [half 40]; frame CAT_SIT 100; hold}
}
proc half {n} {expr {$n / 2}}
"""


def written(name, text):
    path = os.path.join(out, name)
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, "w", encoding="utf-8") as f:
        f.write(text)
    return path


def document(name, changes=()):
    """The document of kinds/ with its pictures drawn, in a directory of the build; changes: (file, text, text in its place)."""
    folder = os.path.join(out, name)
    shutil.rmtree(folder, ignore_errors=True)
    shutil.copytree(os.path.join(here, "kinds"), folder)
    for kind, pictures in (("CAT", ("sit",)), ("DOOR", ("shut", "open_1", "open_2", "open_3"))):
        os.makedirs(os.path.join(folder, kind))
        for picture in pictures:
            im = Image.new("P", (4, 3))
            im.putpalette([0, 0, 0, 255, 0, 0] + [0] * 762)
            im.putdata([0, 1, 1, 0, 0, 1, 1, 0, 1, 1, 1, 1])
            im.save(os.path.join(folder, kind, picture + ".png"))
    for file, was, now in changes:
        path = os.path.join(folder, file)
        with open(path, encoding="utf-8") as f:
            text = f.read()
        assert text.count(was) == 1, (file, was)
        written(os.path.relpath(path, out), text.replace(was, now))
    return folder


def whole(name, changes=()):
    pack = Pack("SCRIPTS")
    folder = document(name, changes)
    pack.add_sprites(os.path.join(folder, "kinds.json"))
    pack.add_kinds([("MOUSE", written(f"{name}/MOUSE.tcl", MOUSE)), ("SLIDER", written(f"{name}/SLIDER.tcl", SLIDER))])
    pack.add_dialog('dialog page\nchoose game\n    "Lives" control SLIDER game_var.lives\n')
    pack.write(os.path.join(out, name + ".pack"), os.path.join(out, name + "_pack.h"))


def small(name, text, commands=(), lines=False):
    """A pack of one kind; lines: the tables of the lines of its scripts in a file apart, as a release has them."""
    pack = Pack(name.upper())
    pack.add_image("CAT_SIT", pack.add_set("ART", [(255, 0, 0)]), 1, 1, [1], 4)
    pack.add_kinds([("LAMP", written(f"{name}/LAMP.tcl", text))], commands=commands)
    pack.write(os.path.join(out, name + ".pack"), os.path.join(out, name + "_pack.h"),
               **({"lines_path": os.path.join(out, name + ".lines")} if lines else {}))


os.makedirs(out, exist_ok=True)
# an error the top of the scripts catches itself is none
whole("scripts", [("scripts/THING.tcl", "enum event hit push\n", "enum event hit push\ncatch {error caught}\n")])
whole("changed", [("scripts/THING.tcl", "enum event hit push\n", "enum event hit push\ncatch {error caught}\n"),
                  ("scripts/THING.tcl", "$n / 2", "$n / 4")])
small("own", LAMP + "puts lit\n", [os.path.join(here, "lamp.tcmd")])
still = LAMP.replace("lamp 40; ", "")
small("fails", still + 'error "no oil"\n')
small("fails_short", still + 'error "no oil"\n', lines=True)
small("waits", still + "after 1000\n")
small("endless", still + "while 1 {}\n")
