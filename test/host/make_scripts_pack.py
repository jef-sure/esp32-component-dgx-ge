"""
The packs of test_scripts.c (dgx_ge_scripts.h). scripts.pack is the document of kinds/ with two more: a mouse that reads
and gives the params of the cat by their names and sends events to others by theirs, and a slider, the control of a page of settings. changed.pack is the same
with another constant in a script. own.pack has a command of the game's own (lamp.tcmd). ruled.pack is a graph of scenes
whose maps have rules. The rest are packs a game cannot run: the top of their scripts ends with an error, waits, or never
ends.
"""
import os
import shutil
import sys

sys.path.insert(0, os.path.join(os.path.dirname(__file__), "..", "..", "tools"))
from PIL import Image  # noqa: E402

from dgx_ge_graph import Graph  # noqa: E402
from dgx_ge_pack import Pack  # noqa: E402

here = os.path.dirname(os.path.abspath(__file__))
out = os.path.abspath(sys.argv[1])

MOUSE = """enum event push purr

oo::class create MOUSE {
    variable naps far
    constructor {} {set naps -1; set far -1}
    method looks {} {sense find CAT 100 sees; frame CAT_SIT 100; hold}
    method sees {found dx dy} {set far $found; if {$found >= 0} {set naps [its naps]}}
    method calls {} {appear CAT push 1 2 -with {naps 3}; frame CAT_SIT 100; hold}
    method waits {} {frame CAT_SIT 100; hold}
    method warns {} {set cat 7; send purr -to cat; send push -to level; send push -to holder; talk page; frame CAT_SIT $cat; hold}
    method buttons {} {if {[key held a]} {send purr -to cat; send push -to holder; talk page; send push}; if {[key held b]} {send purr -held 3}}
    method pets {} {send purr -held 3; frame CAT_SIT 100; hold}
}
on push looks calls now
on push waits warns now
on purr waits pets now
keys buttons waits
"""

SLIDER = """
oo::class create SLIDER {
    variable value least most step
    constructor {} {set value 0; set least -2; set most 100000; set step 2}
    method rest {} {frame CAT_SIT 100; hold}
}
"""

PAGE = """enum role game

oo::class create page {
    method start {} {setting "Lives" SLIDER lives; choose game}
}
"""

LAMP = """
oo::class create LAMP {
    variable lit
    method burns {} {lamp 40; set lit [half 40]; frame CAT_SIT 100; hold}
}
proc half {n} {expr {$n / 2}}
"""

# the lamp of the game with commands of its own. The event first is of the pack and not of the file, whose gust is its second
# there and the third of the pack
OWN = LAMP.replace("oo::class create LAMP {\n    variable lit\n", """enum event calm gust

oo::class create LAMP {
    variable lit
    method waits {} {frame CAT_SIT 100; hold}
    method blown {} {frame CAT_SIT 30; hold}
    method stirs {} {set lit 5; rouse gust -line 7; set lit 6; frame CAT_SIT 100; hold}
    method shakes {} {rouse gust; set lit 9; frame CAT_SIT 100; hold}
    method numbers {} {set e 5; rouse $e; frame CAT_SIT 100; hold}
    method buttons {} {rouse gust}
""") + """on gust waits blown now
on gust shakes blown now
keys buttons waits
catch {rouse gust} why
puts lit:$why
"""

# the rules of maps: died twice, back at the mark, the third time from the start, and counting anew; the end leads on. The
# hall has more to say than the maps it shares the rest with
LEVEL = """enum event death end

oo::class create LEVEL {
    variable deaths
    constructor {} {set deaths 0}
    method rest {} {hold}
    method died {} {
        if {[incr deaths] <= 2} {go checkpoint} else {set deaths 0; go start}
        goto rest
    }
    method ended {} {go next; goto rest}
}
on death rest died now
on end rest ended now
"""

HALL = """oo::class create HALL {
    superclass LEVEL
    method ended {} {cell press 9; go next; goto rest}
}
on death rest died now
on end rest ended now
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
    pack.add_who("cat", "level")
    pack.add_kinds([("MOUSE", written(f"{name}/MOUSE.tcl", MOUSE)), ("SLIDER", written(f"{name}/SLIDER.tcl", SLIDER))],
                   later={"talk": ["page"]})
    pack.add_dialogs([written(f"{name}/dialogs/page.tcl", PAGE)])
    pack.write(os.path.join(out, name + ".pack"), os.path.join(out, name + "_pack.h"))


def small(name, text, commands=(), lines=False, first=None):
    """A pack of one kind; first: an event of the pack before those of the kind; lines: the tables of the lines of its scripts in a file apart, as a release has them."""
    pack = Pack(name.upper())
    pack.add_image("CAT_SIT", pack.add_set("ART", [(255, 0, 0)]), 1, 1, [1], 4)
    if first:
        pack.add_timer("clock", every="1s", event=first)
    pack.add_kinds([("LAMP", written(f"{name}/LAMP.tcl", text))], commands=commands)
    pack.write(os.path.join(out, name + ".pack"), os.path.join(out, name + "_pack.h"),
               **({"lines_path": os.path.join(out, name + ".lines")} if lines else {}))


def ruled(name):
    """A pack whose graph has two maps of the same rules, a third of its own, made of them, and a fourth of none."""
    pack = Pack(name.upper())
    pack.add_kinds([("HALL", written(f"{name}/HALL.tcl", HALL)), ("LEVEL", written(f"{name}/LEVEL.tcl", LEVEL))],
                   later={"exit": ["start", "checkpoint", "next"]})
    graph = Graph("WORLD")
    rules = {"attic": "LEVEL", "cellar": "LEVEL", "hall": "HALL", "yard": None}
    for room in rules:
        graph.map(room, rules=rules[room])
        graph.entry(graph.scene(room, 1), "in", 0, 0)
    for room in ("attic", "cellar", "hall"):
        for number, way in enumerate(("start", "checkpoint", "next")):
            graph.exit(room, way, number, "in")
    graph.start(0, "in")
    pack.add_graph(graph)
    pack.write(os.path.join(out, name + ".pack"), os.path.join(out, name + "_pack.h"))


os.makedirs(out, exist_ok=True)
ruled("ruled")
# an error the top of the scripts catches itself is none
whole("scripts", [("scripts/THING.tcl", "enum event hit push\n", "enum event hit push\ncatch {error caught}\n")])
whole("changed", [("scripts/THING.tcl", "enum event hit push\n", "enum event hit push\ncatch {error caught}\n"),
                  ("scripts/THING.tcl", "$n / 2", "$n / 4")])
small("own", OWN, [os.path.join(here, "lamp.tcmd")], first="first")
still = LAMP.replace("lamp 40; ", "")
small("fails", still + 'error "no oil"\n')
small("fails_short", still + 'error "no oil"\n', lines=True)
small("waits", still + "after 1000\n")
small("endless", still + "while 1 {}\n")
