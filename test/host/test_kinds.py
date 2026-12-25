"""
Kinds whose scripts are Tcl in the packer (tools/dgx_ge_tcl.py, Pack.add_kinds): their blobs (DGAN 14) byte by byte, the
numbers of the pack in their scripts, those of what is added after them too, series of pictures, the header, what is
refused and where it says the mistake is. It writes build/kinds/kinds.pack, a pack of a document with a kind of each
language, from kinds/, and build/kinds/examples/, the packs of the examples of the documents, which test_examples.c plays.
"""
import os
import re
import shutil
import struct
import subprocess
import sys

from PIL import Image

sys.path.insert(0, os.path.join(os.path.dirname(__file__), "..", "..", "tools"))
from dgx_ge_anim import AnimError  # noqa: E402
from dgx_ge_graph import Graph  # noqa: E402
from dgx_ge_pack import Pack  # noqa: E402

here = os.path.dirname(os.path.abspath(__file__))
out = os.path.join(here, "build", "kinds")
shutil.rmtree(out, ignore_errors=True)
os.makedirs(out)
failed = []


def check(ok, what):
    if not ok:
        failed.append(what)


def equal(got, want, what):
    check(got == want, f"{what}: {got!r}, not {want!r}")


def refused(what, call, words=()):
    """call raises an error of the packer (or of .anim) whose message has all the words; the message."""
    try:
        call()
    except (ValueError, AnimError) as e:
        check(all(w in str(e) for w in words), f"{what}: {e}")
        return str(e)
    except Exception as e:  # noqa: BLE001
        check(False, f"{what}: {type(e).__name__} {e}, not a refusal")
        return ""
    check(False, f"{what}: taken")
    return ""


def files(folder, **texts):
    """Files of scripts in a new folder of the build, <name>.tcl each (scripts_<name>: in scripts/): [(name, path)]."""
    made = []
    for name, text in texts.items():
        sub, name = ("scripts", name[8:]) if name.startswith("scripts_") else ("", name)
        path = os.path.join(out, folder, sub, name + ".tcl")
        os.makedirs(os.path.dirname(path), exist_ok=True)
        with open(path, "w", encoding="utf-8") as f:
            f.write(text)
        made.append((name, path))
    return made


def new_pack(images=("A", "B")):
    p = Pack("K")
    s = p.add_set("SET", [(255, 0, 0)])
    for name in images:
        p.add_image(name, s, 1, 1, [1], 4)
    return p


def written(p, name="k", **more):
    """The pack written as the build writes it; its blobs by their names."""
    p.write(os.path.join(out, name + ".pack"), os.path.join(out, name + "_pack.h"), **more)
    return dict(p.blobs)


def read_kind(blob):
    """The parts of a blob of a kind of Tcl, by the layout of include/dgx_ge_anim.h."""
    magic, version, scripts, events, params, rules, groups, pockets, stack, cls, names, takes, keys = struct.unpack_from("<4sHHHHHHBBHHHB", blob)
    equal((magic, version, blob[25:28]), (b"DGAN", 14, bytes(3)), "the head of a kind of Tcl")
    at, got = 28, {"events": events, "pockets": pockets, "stack": stack, "class": cls}

    def part(form, count):
        nonlocal at
        values = list(struct.iter_unpack("<" + form, blob[at:at + struct.calcsize("<" + form) * count]))
        at += struct.calcsize("<" + form) * count
        return [v[0] if len(v) == 1 else v for v in values]

    got["methods"] = part("H", scripts)
    got["keys"] = part("H", scripts) if keys else None
    got["initial"] = part("i", params)
    got["rules"] = part("BBBB", rules)
    got["groups"] = [bytes(part("B", (scripts + 7) // 8)) for _ in range(groups)]
    got["event_of"] = part("B", names)
    got["takes"] = part("BBBBH", takes)
    got["names"] = [n.decode() for n in blob[at:].split(b"\0")[:-1]]
    check(len(blob) == at + sum(len(n.encode()) + 1 for n in got["names"]), "a blob of a kind of Tcl ends with its names")
    return got


def anim_of(p, name):
    return next(a for a in p.anims if a[0] == name)


BASE = """enum event hit push
oo::class create THING {
    variable hp
    constructor {} {set hp 6}
    method stand {} {frame A 100}
    method hidden {} {incr hp}
    unexport hidden
}
"""
DOOR = """oo::class create DOOR {
    superclass THING
    variable speed
    constructor {} {set speed -4}
    method shut {} {frame A 100; my hidden}
    method opens {} {frame B 100}
    method buttons {} {send push}
}
on push stand opens now
on hit opens shut branch
keys buttons stand
"""
TUNE = "#synth chip\n@1 = square 25%\nA t120 o4 @1 $ c e g\n"
ONE = "oo::class create DOOR {\n    method stand {} {%s}\n}\n"  # a kind of one script


def run_of_build():
    """Scripts the build runs itself (run_tcl): what they print; an error with its place; a DGX that cannot."""
    from dgx_ge_tcl import run_tcl
    equal(run_tcl("puts [expr {round(-5/4.0)}]\nputs Привет", "t.tcl"), "-1\nПривет\n", "what a script prints")
    refused("an error of a script of the build", lambda: run_tcl("puts 1\nputs [expr {1 / 0}]", "table.tcl"), ("table.tcl:2: divide by zero",))
    refused("a mistake in a script of the build", lambda: run_tcl('puts "', "table.tcl"), ("table.tcl:1:",))
    old = os.path.join(out, "old_tclc")
    with open(old, "w", encoding="utf-8") as f:
        f.write("#!/bin/sh\necho 'usage: dgx_tclc [-c commands.tcmd] file.tcl' >&2\nexit 2\n")
    os.chmod(old, 0o755)
    os.environ["DGX_TCLC"] = old
    try:
        refused("a DGX whose compiler runs nothing", lambda: run_tcl("puts 1", "t.tcl"), ("DGX 0.13", old))
    finally:
        del os.environ["DGX_TCLC"]


def procs():
    """What the compiler lists of a module, read."""
    from dgx_ge_tcl import read_procs
    got = read_procs("stand 0 2\n{a b} 1 0\nclass 2 0\nclass THING 0 {}\nmethod THING stand 0 1\nvariable THING hp 0 6\nclass DOOR 1 THING\n"
                     "method DOOR stand 0 1\nmethod DOOR class 2 0\nvariable DOOR hp 0 6\nvariable DOOR speed 1 -4\nfield DOOR x 0\n"
                     "declare DOOR take 0 {po ckets} -talk a\\ b\nenum {my things.tcl} event hit 0\nenum {my things.tcl} event push 1\n")
    equal(got.procs, [("stand", 0, 2), ("a b", 1, 0), ("class", 2, 0)], "the procedures")
    door = got.classes["DOOR"]
    equal((door.number, door.base, door.methods), (1, "THING", [("stand", 0, True), ("class", 2, False)]), "a class and its methods")
    equal((door.variables, door.fields), ([("hp", 6), ("speed", -4)], ["x"]), "its variables and fields")
    equal(got.classes["THING"].base, None, "a class of no base")
    equal(got.declared, [("DOOR", "take", ["0", "po ckets", "-talk", "a b"])], "the declarations")
    equal(got.enums, {("my things.tcl", "event"): ["hit", "push"]}, "the names a file gives")


def methods():
    """The scripts of a kind: the methods its class exports, those of its base too, but those of its rules of keys."""
    p = new_pack()
    (_, base), door = files("methods", scripts_THING=BASE, DOOR=DOOR)
    equal(p.add_kinds([door], [base]), [0], "the number of the kind")
    name, scripts, events, params = anim_of(p, "DOOR")
    equal((scripts, params), (["stand", "shut", "opens"], ["hp", "speed"]), "the scripts and params of DOOR")
    blobs = written(p)
    got = read_kind(blobs["DOOR"])
    listed = p.tcl.module.procs.classes["DOOR"]
    number = {n: proc for n, proc, _ in listed.methods}
    equal(got["methods"], [number[s] for s in scripts], "the methods by their numbers in the module")
    equal(got["class"], listed.number, "the class by its number")
    equal((got["initial"], got["names"]), ([6, -4], ["hp", "speed"]), "the values the params start with, their names")
    equal(got["keys"], [number["buttons"] + 1, 0, 0], "the method of the rules of keys")
    check(blobs["SCRIPTS"][:4] == b"DGXT" and blobs["SCRIPTS"] == p.tcl.module.bytes, f"the module as it is: {blobs['SCRIPTS'][:8]}")
    check(out.encode() not in blobs["SCRIPTS"] and b"scripts/THING.tcl" in blobs["SCRIPTS"], "the module names its files as the author does")
    # written again: the same
    before = p.build()
    written(p)
    check(p.build() == before, "a pack written twice")
    # kinds added in two goes: one module, the first ones keep their numbers
    p = new_pack()
    p.add_kinds([door], [base])
    (cat,) = files("methods", CAT="oo::class create CAT {method sit {} {frame B 1; shoot 0 DOOR}}\n")
    equal(p.add_kinds([cat]), [1], "a kind added later")
    blobs = written(p)
    equal((read_kind(blobs["DOOR"])["class"], read_kind(blobs["CAT"])["class"]), (1, 2), "the kinds of one module")


def events():
    """The events of a kind are those of its base's file; the pack knew them in another order."""
    p = new_pack()
    p.add_anim("OLD", "event push, hit\nscript stand\n    hold\n")
    (_, base), door = files("events", scripts_THING=BASE, DOOR=DOOR)
    p.add_kinds([door], [base])
    equal(p.events, ["push", "hit"], "the events of the pack")
    p.add_anim("NEW", "event later\nscript stand\n    hold\n")
    got = read_kind(written(p)["DOOR"])
    equal((got["event_of"], got["events"]), ([1, 0], 3), "the events of the file by the numbers of the pack")
    equal(got["rules"], [(0, 0, 3, 0), (1, 2, 2, 1)], "the rules by the events of the pack")
    header = p.header("K")
    check("#define K_DOOR_EVENT_PUSH 0\n" in header and "#define K_DOOR_EVENT_HIT 1\n" in header, "the events in the header")
    # a base two files up, given last
    mid = files("events", scripts_MID="oo::class create MID {superclass THING}\n")[0][1]
    (kind,) = files("events", GATE="oo::class create GATE {superclass MID; method opens {} {frame A 1}}\non hit stand opens end\n")
    p = new_pack()
    p.add_kinds([kind], [mid, base])
    equal(read_kind(written(p)["GATE"])["rules"], [(0, 0, 2, 2)], "a base of a base gives the events")


def declared():
    """The declarations of a kind, in bytes written by hand."""
    text = """enum event hit open
oo::class create DOOR {
    method stand {} {frame A 100}
    method shut {} {frame B 100}
    method opens {} {frame B 100}
    method one {} {send hit}
    method two {} {send open}
}
group unused stand
group closed stand shut
on open opens shut end
on hit closed opens now
on open closed opens branch
on hit opens stand branch
take hit pockets -draw hand -event open -talk HELLO
take open search
pockets 4
stack 10
keys one closed
keys two opens
"""
    p = new_pack()
    p.add_point(0, "FOOT", 0, 0)
    p.add_point(0, "HAND", 0, 0)
    p.add_dialog('dialog HELLO\n    say game "Hi." 1s\n')
    p.add_kinds(files("declared", DOOR=text))
    got = written(p)["DOOR"]
    want = (b"DGAN" + bytes([14, 0, 3, 0, 2, 0, 0, 0, 4, 0, 1, 0, 4, 10, 0, 0, 2, 0, 2, 0, 1, 0, 0, 0])
            + bytes([0, 0, 1, 0, 2, 0])  # methods
            + bytes([4, 0, 4, 0, 5, 0])  # methods of the rules of keys, + 1
            + bytes([0, 2, 1, 1, 0, 0, 3, 0x80, 1, 2, 2, 2, 1, 0, 3, 0x81])  # rules
            + bytes([0b011])  # the group closed: the one the rules name
            + bytes([0, 1])  # events
            + bytes([0, 1, 1, 1, 0, 0, 1, 3, 0xFF, 0xFF, 0xFF, 0xFF]))  # take
    check(got == want, f"the blob of the declarations: {got.hex(' ')}\n    not {want.hex(' ')}")
    # the other ways of take: into the hand, a point in small letters, the talk by its number
    p = new_pack()
    p.add_point(0, "HAND", 0, 0)
    p.add_kinds(files("declared", DOOR="enum event hit\n" + ONE % "hold" + "take hit hand hand -talk 300\n"))
    got = read_kind(written(p)["DOOR"])
    equal((got["takes"], got["stack"], got["pockets"], got["keys"]), ([(0, 2, 0, 0xFF, 300)], 1, 0, None), "take into the hand")


def later():
    """What is added after the scripts has its number in them once the pack is written."""
    text = ("enum event hit\noo::class create DOOR {\n    variable talk\n    constructor {} {set talk $HELLO}\n"
            "    method stand {} {music play theme; timer start bomb; go out; frame A 100}\n}\ntake hit search -talk HELLO\n")
    names = {"talk": ["HELLO"], "exit": ["out"], "timer": ["bomb"], "music": ["theme"]}
    kinds = files("later", DOOR=text)

    def pack(first):
        p = new_pack()
        p.add_kinds(kinds, later=names)
        if first:  # others before them, for another number
            p.add_dialog('dialog BYE\n    say game "Bye." 1s\n')
            p.add_timer("clock", every="1s")
            p.add_music("intro", TUNE)
        p.add_dialog('dialog HELLO\n    say game "Hi." 1s\n')
        p.add_timer("bomb", once="2s")
        p.add_music("theme", TUNE)
        g = Graph("WORLD")
        g.map("m")
        a = g.scene("m", 1)
        if first:
            g.exit(a, "away", a, "in")
        g.exit(a, "out", a, "in")
        g.entry(a, "in", 0, 0)
        g.start(a, "in")
        p.add_graph(g)
        blobs = written(p)
        return p, read_kind(blobs["DOOR"]), blobs["SCRIPTS"]

    p, got, module = pack(True)
    hello = [n for n, _ in p.blobs].index("HELLO")
    equal((got["takes"], got["initial"]), ([(0, 3, 0xFF, 0xFF, hello)], [hello]), "the dialog by its number")
    # the module is that of the numbers themselves
    q = new_pack()
    q.add_kinds(files("numbers", DOOR=text.replace("play theme", "play 1").replace("start bomb", "start 1").replace("go out", "go 1")
                      .replace("$HELLO", str(hello)).replace("talk HELLO", f"talk {hello}")))
    check(written(q, "numbers")["SCRIPTS"] == module, "the module of the numbers")
    module_0 = pack(False)[2]
    check(module != module_0, "other numbers, another module")
    # promised and never added: the name and what it is
    for word, line in (("talk", "take hit search -talk HELLO"), ("exit", "go out"), ("timer", "timer start bomb"), ("music", "music play theme")):
        name = names[word][0]
        script = ONE % ("frame A 1" if word == "talk" else line + "; frame A 1") + (line + "\n" if word == "talk" else "")
        p = new_pack()
        p.add_kinds(files("never", DOOR="enum event hit\n" + script), later={word: [name]})
        refused(f"a {word} promised and not added", lambda: written(p, "never"), ("DOOR.tcl:", name, "dialog" if word == "talk" else word))
        p = new_pack()
        refused(f"a {word} the pack knows nothing of", lambda: p.add_kinds(files("never", DOOR="enum event hit\n" + script)),
                ("DOOR.tcl:5:" if word == "talk" else "DOOR.tcl:3:", name))
    p = new_pack()
    p.add_kinds(files("never", DOOR="oo::class create DOOR {\n    variable talk\n    constructor {} {set talk $HELLO}\n    method stand {} {hold}\n}\n"),
                later=names)
    refused("a dialog promised, read as a constant", lambda: written(p, "never"), ("DOOR.tcl:3:", "HELLO", "talk"))
    refused("a word of later there is not", lambda: new_pack().add_kinds(files("never", DOOR=ONE % "hold"), later={"dialog": ["HELLO"]}), ("dialog", "talk"))
    # an exit of two graphs, by other numbers in each
    p = new_pack()
    for name, exits in (("ONE", ("out",)), ("TWO", ("away", "out"))):
        g = Graph(name)
        g.map("m")
        a = g.scene("m", 1)
        for ex in exits:
            g.exit(a, ex, a, "in")
        g.entry(a, "in", 0, 0)
        g.start(a, "in")
        p.add_graph(g)
    p.add_kinds(files("graphs", DOOR=ONE % "go away; hold"))
    refused("an exit of two graphs", lambda: p.add_kinds(files("graphs", GATE=(ONE % "go out; hold").replace("DOOR", "GATE"))), ("GATE.tcl:2:", "out", "two graphs"))
    # promised, and in no script: nothing to number
    p = new_pack()
    p.add_kinds(files("unused", DOOR=ONE % "frame A 1"), later=names)
    written(p, "unused")


def rules():
    """The rules of maps, kinds of Tcl: named by the graph, one for several maps; what is no kind is refused."""
    level = """enum event death
oo::class create RULES {
    variable deaths
    constructor {} {set deaths 0}
    method rest {} {hold}
    method died {} {incr deaths; go out; goto rest}
}
on death rest died now
"""

    def ruled(name, *maps):
        g = Graph(name)
        for m, of in maps:
            g.map(m, rules=of)
            a = g.scene(m, 1)
            g.entry(a, "in", 0, 0)
            g.exit(m, "out", a, "in")
        g.start(0, "in")
        return g

    p = new_pack()
    p.add_kinds(files("rules", RULES=level), later={"exit": ["out"]})
    p.add_graph(ruled("WORLD", ("hall", "RULES"), ("cellar", "RULES"), ("roof", None)))
    blobs = written(p, "rules")
    kind = [n for n, _ in p.blobs].index("RULES")
    equal(struct.unpack_from("<9H", blobs["WORLD"], 18), (0xFFFF, kind, 0, 0xFFFF, kind, 0, 0xFFFF, 0xFFFF, 0), "the rules of the maps, one kind for two")
    check(not any(n.endswith("_RULES") for n in blobs), f"no blob of their own for the rules: {list(blobs)}")
    equal(read_kind(blobs["RULES"])["initial"], [0], "the kind of the rules is a kind")
    with open(os.path.join(out, "rules_pack.h"), encoding="utf-8") as f:
        check("#define K_RULES_PARAM_DEATHS 0" in f.read(), "the names of the rules by their kind")
    p = new_pack()
    refused("rules that are no kind", lambda: p.add_graph(ruled("WORLD", ("cellar", "RULES"))), ("graph WORLD: map cellar", "no kind RULES"))
    p = new_pack()
    p.add_blob("RULES", b"1234")
    refused("rules that are a blob, no kind", lambda: p.add_graph(ruled("WORLD", ("cellar", "RULES"))), ("graph WORLD: map cellar", "no kind RULES"))
    # of a document: <rules>.tcl beside it, whose maps share it or have none
    import json

    def of_document(name, scripts, **maps):
        folder = doc_in(name)
        for file, text in scripts.items():
            with open(os.path.join(folder, file), "w", encoding="utf-8") as f:
                f.write(text)
        path = os.path.join(folder, "kinds.json")
        with open(path, encoding="utf-8") as f:
            doc = json.load(f)
        doc["maps"][0]["rules"] = "rules"
        doc["maps"].append({"name": "yard", "rules": "rules"})
        with open(path, "w", encoding="utf-8") as f:
            json.dump(doc, f)
        q = Pack("K")
        q.add_sprites(path)
        return q

    q = of_document("rules_doc", {"rules.tcl": level})
    blobs = written(q, "rules_doc")
    kind = [n for n, _ in q.blobs].index("RULES")
    equal(struct.unpack_from("<6H", blobs["WORLD"], 18)[1::3], (kind, kind), "a document: the rules of its maps from rules.tcl")
    refused("rules in both languages", lambda: of_document("rules_both", {"rules.tcl": level, "rules.anim": "script rest\n    hold\n"}), ("rules.anim", "rules.tcl"))
    refused("rules in no file", lambda: of_document("rules_none", {}), ("rules", "no rules.tcl"))


def order():
    """The scripts of a kind made of another are those of that one first, whichever of the two is added first."""
    base = "oo::class create %s {\n    method rest {} {hold}\n    method acts {} {hold}\n}\n"
    own = "oo::class create %s {\n    superclass %s\n    method acts {} {frame A 1}\n    method more {} {hold}\n}\n"
    texts = {"FIRST": own % ("FIRST", "SECOND"), "SECOND": own.replace("more", "other") % ("SECOND", "THIRD"), "THIRD": base % "THIRD"}
    for name, kinds in (("order", ("FIRST", "SECOND", "THIRD")), ("order_back", ("THIRD", "SECOND", "FIRST"))):
        p = new_pack()
        p.add_kinds(files(name, **{k: texts[k] for k in kinds}))
        written(p, name)
        equal([n for n, _ in p.blobs][:3], list(kinds), "the kinds in the order they are added")
        for kind, scripts in (("FIRST", ["rest", "acts", "other", "more"]), ("SECOND", ["rest", "acts", "other"]), ("THIRD", ["rest", "acts"])):
            equal(anim_of(p, kind)[1], scripts, f"{name}: the scripts of {kind}")


def series():
    """Pictures <name>_<n> one after another in the pack: the first and how many, by their name."""
    from dgx_ge_tcl import series_of
    images = ["X", "A_1", "A_2", "A_3", "B_1", "B_2", "B", "C_1", "X_9", "C_2", "D_7", "E_9", "E_10", "F_2", "F_1", "G_1", "G_01"]
    got, broken = series_of(images)
    equal(got, {"A": 1 | 3 << 16, "E": 11 | 2 << 16}, "the series of the pack")
    equal(sorted(broken), ["C", "F", "G"], "pictures of a name that are none")
    equal(series_of([f"P{i}" for i in range(32766)] + ["Z_1", "Z_2"])[0], {"Z": 32766 | 2 << 16}, "a series up to picture 32767")
    equal(series_of([f"P{i}" for i in range(32767)] + ["Z_1", "Z_2"])[0], {}, "a series beyond picture 32767")
    walk = "oo::class create DOOR {\n    variable s\n    constructor {} {set s $A}\n    method stand {} {frame A 100 -n 2}\n}\n"

    def first(images):
        p = new_pack(images)
        p.add_kinds(files("series", DOOR=walk))
        p.add_image("A_4", 0, 1, 1, [1], 4)  # added after the scripts: they do not know it
        return read_kind(written(p, "series")["DOOR"])["initial"]

    equal(first(["X", "A_1", "A_2", "A_3"]), [1 | 3 << 16], "a series in a script")
    equal(first(["X", "A_1", "A_2", "A"]), [3], "a picture of the name itself")
    p = new_pack(["A_1", "X", "A_2"])
    refused("pictures that are no series", lambda: p.add_kinds(files("series", DOOR=ONE % "frame A 100")),
            ('DOOR.tcl:2: bad image "A"', "A_1", "one after another"))


def refusals():
    """What is refused, and where the error says it is."""
    typo = "oo::class create DOOR {\n    method stand {} {\n        frame A 1\n    }\n\n    method shut {} {\n        frame NOPE 100\n    }\n}\n"
    refused("a picture there is not", lambda: new_pack().add_kinds(files("refused", DOOR=typo)), ('DOOR.tcl:7: bad image "NOPE"',))
    refused("no class of the name", lambda: new_pack().add_kinds(files("refused", DOOR=(ONE % "frame A 1").replace("DOOR", "GATE"))),
            ("DOOR.tcl", "oo::class create DOOR"))
    base = files("refused", scripts_THING="oo::class create THING {\n    method stand {} {\n        frame NOPE 1\n    }\n}\n")[0][1]
    refused("a mistake in a file of a base", lambda: new_pack().add_kinds(files("refused", DOOR=ONE % "frame A 1"), [base]), ("scripts/THING.tcl:3:",))
    many = "oo::class create DOOR {\n" + "%s}\n"
    refused("256 scripts", lambda: new_pack().add_kinds(files("refused", DOOR=many % "".join(f"    method s{i} {{}} {{hold}}\n" for i in range(256)))),
            ("DOOR.tcl", "256 scripts", "255"))
    p = new_pack()
    p.add_kinds(files("refused", DOOR=many % "".join(f"    method s{i} {{}} {{hold}}\n" for i in range(255))))
    equal(len(read_kind(written(p)["DOOR"])["methods"]), 255, "255 scripts")
    refused("no script", lambda: new_pack().add_kinds(files("refused", DOOR=many % "    method S {} {hold}\n")), ("DOOR.tcl", "no scripts"))
    refused("an object made", lambda: new_pack().add_kinds(files("refused", DOOR="# DOOR new\n" + ONE % "frame A 1; DOOR new")), ("DOOR.tcl:3:", "new"))
    refused("a class not at the start of its line", lambda: new_pack().add_kinds(files("refused", DOOR="  " + ONE % "hold")), ("DOOR.tcl", "start of a line"))
    p = new_pack()
    p.add_constants(now=3)
    refused("a constant of the name of a field", lambda: p.add_kinds(files("refused", DOOR=ONE % "hold")), ("the names of the pack", '"now"'))
    refused("a kind twice", lambda: new_pack().add_kinds(files("refused", DOOR=ONE % "hold") * 2), ("DOOR", "twice"))
    refused("a class twice", lambda: new_pack().add_kinds(files("refused", DOOR=ONE % "hold", GATE=ONE % "hold")), ("GATE.tcl:1:", "DOOR"))

    rules = "enum event hit push\n" + many % "    method a {} {hold}\n    method b {} {hold}\n    method k {} {send hit}; method j {} {}\n"  # 6 lines
    for what, lines, words in (
            ("a rule given otherwise", "on hit a b now\non hit a b end\n", ("DOOR.tcl:8:", "hit", "DOOR.tcl:7")),
            ("a rule given otherwise by a group", "group g a b\non hit g b now\non push g b now\non hit b a now\n", ("DOOR.tcl:10:", "DOOR.tcl:8")),
            ("a rule to the method of the keys", "keys k a\non hit a k now\n", ("DOOR.tcl:8:", "k")),
            ("rules of keys twice", "keys k a b\nkeys j b\n", ("DOOR.tcl:8:", "keys")),
            ("a way of taking there is not", "take hit carry\n", ("DOOR.tcl:7:", "take", "pockets")),
            ("an option of take there is not", "take hit search -sing a\n", ("DOOR.tcl:7:", "-sing")),
            ("an option of no word", "take hit search -talk\n", ("DOOR.tcl:7:", "-talk")),
            ("a hand of no point", "take hit hand\n", ("DOOR.tcl:7:",)),
            ("a hand at no such point", "take hit hand nose\n", ("DOOR.tcl:7:", "point", "nose")),
            ("a draw at no such point", "take push pockets -draw nose\n", ("DOOR.tcl:7:", "point", "nose")),
            ("a draw of a search", "take push search -draw hand\n", ("DOOR.tcl:7:", "-draw")),
            ("an event there is not", "take hit search -event none\n", ("DOOR.tcl:7:", "event", "none")),
            ("a dialog there is not", "take hit search -talk NOBODY\n", ("DOOR.tcl:7:", "dialog", "NOBODY")),
            ("a thing taken in two ways", "take hit search\ntake hit pockets\n", ("DOOR.tcl:8:", "hit")),
            ("300 pockets", "pockets 300\n", ("DOOR.tcl:7:", "pockets", "255")),
            ("a stack of 0", "stack 0\n", ("DOOR.tcl:7:", "stack"))):
        p = new_pack()
        p.add_point(0, "HAND", 0, 0)
        refused(what, lambda: p.add_kinds(files("refused", DOOR=rules + lines)), words)
    # the same said twice is one rule
    p = new_pack()
    p.add_kinds(files("refused", DOOR=rules + "on hit a b now; on hit a b now\n"))
    equal(read_kind(written(p)["DOOR"])["rules"], [(0, 0, 2, 0)], "a rule said twice")
    p = new_pack()
    for i in range(256):
        p.add_variable(f"v{i}")
    refused("256 variables of the game", lambda: p.add_kinds(files("refused", DOOR=ONE % "hold")), ("255", "variables"))
    p = new_pack()
    p.add_variable("near")
    refused("a question named as a variable", lambda: p.add_kinds(files("refused", DOOR="enum game near\n" + ONE % "hold")),
            ("DOOR.tcl:", "near", "variable"))
    # a variable of the game the pack has not, whether it has others or none at all
    for word in ("incr ::game(score)", "set x $::game(score)", "frame A 1; set ::game(score) 0"):
        text = (ONE % "\n        %s; hold\n    ") % word
        said = refused("a variable of the game, and the pack has none", lambda: new_pack().add_kinds(files("refused", DOOR=text)),
                       ("no variables of the game", 'add_variable("score"', "before"))
        check(said.startswith('DOOR.tcl:3: bad field "score" of game: '), f"where the variable is named: {said}")
        p = new_pack()
        p.add_variable("lives")
        refused("a variable of the game the pack has not", lambda: p.add_kinds(files("refused", DOOR=text)), ('DOOR.tcl:3: bad field "score" of game: must be lives',))
    # told of nowhere but where it is named; a game that links variables of its own describes them itself
    p = new_pack()
    p.add_kinds(files("refused", DOOR=ONE % "frame A 1; # ::game(score)"))
    written(p)
    own = os.path.join(out, "own_game.tcmd")
    with open(own, "w") as f:
        f.write("struct game my_game_t {score int32}\n")
    p = new_pack()
    p.add_kinds(files("refused", DOOR=ONE % "incr ::game(score); hold"), commands=[own])
    written(p)
    refused("a variable the description of the game has not", lambda: new_pack().add_kinds(files("refused", DOOR=ONE % "incr ::game(lives); hold"), commands=[own]),
            ("DOOR.tcl:2:", "lives", "score"))


CAT = """event hit, purr
param naps 2
script sit
    timer start nap
    music purring 1s
    sense DOOR within 40 where its.speed < count(DOOR) into _, _, _, naps = its.hp
    appear DOOR, push, 1, 2 with speed = naps
    shoot HAND DOOR 5 0
    frame A 100ms
    hold
script sleeps
    frame A timer(dream)
on purr: sit -> sleeps now
"""
PET = """enum event hit push
oo::class create DOOR {
    variable hp speed
    constructor {} {set hp 6; set speed -4}
    method stand {} {
        sense find CAT 40 seen
        appear CAT push 1 2 -with {naps 3}
        if {[pocket count CAT]} {shoot 0 CAT 5}
        timer start nap; timer stop dream; music play purring
        frame A 100
    }
    method seen {far dx dy} {set speed [its naps]}
}
take hit search -event purr
"""


def together():
    """Kinds of the two languages that name one another, whatever their order; what one names of the pack the other has."""
    doors = files("together", DOOR=PET)

    def pack(door, before=()):
        p = new_pack()
        p.add_point(0, "HAND", 0, 0)
        for name in before:
            p.add_blob(name, b"")
        if door:
            numbers = p.add_both([("CAT", CAT)], door)
        else:  # the same door in the other language: its params, its events
            numbers = p.add_anims([("CAT", CAT), ("DOOR", "event hit, push\nparam hp 6\nparam speed -4\nscript stand\n    hold\n")])
        equal(numbers, [len(before), len(before) + 1], "the kinds of .anim first, then those of Tcl")
        for name in ("dream", "nap"):
            p.add_timer(name, once="2s")
        p.add_music("purring", TUNE)
        return p, written(p, "together")

    for before in ((), ("MAP", "ROAD", "SKY")):
        p, blobs = pack(doors, before)
        cat = len(before)
        equal((p.timers, p.musics, p.events), (["nap", "dream"], ["purring"], ["hit", "purr", "push"]), "what the kinds name, the cat's first")
        equal([(a[0], a[3]) for a in p.anims], [("CAT", ["naps"]), ("DOOR", ["hp", "speed"])], "the kinds and their params")
        check(struct.pack("<BBHH", 40, 0, cat + 1, 40) in blobs["CAT"], "the cat senses the door by its number")
        # a kind of .anim does not see which language the other is in
        check(blobs["CAT"] == pack(None, before)[1]["CAT"], "the cat beside a door of Tcl and beside one of .anim")
        # the module is that of the numbers themselves
        q = new_pack()
        text = re.sub(r"(find|appear|count|shoot 0) CAT", rf"\1 {cat}", PET)
        text = text.replace("start nap", "start 0").replace("stop dream", "stop 1").replace("play purring", "play 0").replace("purr\n", "0\n")
        q.add_kinds(files("together_numbers", DOOR=text))
        check(written(q, "numbers")["SCRIPTS"] == blobs["SCRIPTS"], "the door names the cat, its timers and its music by their numbers")
        equal(read_kind(blobs["DOOR"])["takes"], [(0, 3, 0xFF, 1, 0xFFFF)], "an event of the cat's in the door")
    # a param the door has not, a kind there is not, a timer nobody names: each by its file and line
    cat = os.path.join(out, "together", "CAT.anim")
    refused("a param the other has not", lambda: new_pack().add_both([("CAT", CAT.replace("its.hp", "its.mp"), cat)], doors), ("CAT.anim", "line 6", "mp"))
    refused("a kind there is not", lambda: new_pack().add_both([("CAT", CAT)], files("refused", DOOR=PET.replace("find CAT", "find DOG"))),
            ('DOOR.tcl:6: bad kind "DOG"',))
    refused("a timer nobody names", lambda: new_pack().add_both([("CAT", CAT + "# timer start noon\n")], files("refused", DOOR=PET.replace("start nap", "start noon"))),
            ('DOOR.tcl:9: bad timer "noon"',))
    refused("one name in two languages", lambda: new_pack().add_both([("DOOR", "script stand\n    hold\n")], doors), ("DOOR", "twice"))
    equal(new_pack().add_both([("CAT", "script sit\n    hold\n")]), [0], "the kinds of one language alone")


def names_of_params():
    """The names of the params of the kinds of .anim, for the scripts in Tcl: bytes written by hand."""
    door = files("params", DOOR=ONE % "frame A 1")
    still = "script sit\n    hold\n"

    def names(anims, before=()):
        p = new_pack()
        for name in before:
            p.add_blob(name, b"")
        p.add_both(anims, door)
        return p, written(p, "params").get("PARAM_NAMES")

    cat = ("CAT", "param naps 2\nparam hp 0\n" + still)
    want = b"DGPN" + bytes([1, 0, 1, 0]) + bytes([0, 0, 12, 0]) + b"naps\0hp\0"
    p, got = names([cat])
    equal(got, want, "the params of the cat")
    equal([n for n, _ in p.blobs], ["CAT", "DOOR", "PARAM_NAMES", "SCRIPTS"], "their blob before the scripts")
    pack = p.build()
    equal((written(p, "params")["PARAM_NAMES"], p.build() == pack), (want, True), "a pack written twice")
    # a kind of no params is not listed; the numbers are those of the blobs
    equal(names([("STONE", still), cat, ("DOG", "param bones 1\n" + still)], ("MAP",))[1],
          b"DGPN" + bytes([1, 0, 2, 0]) + bytes([2, 0, 16, 0, 3, 0, 24, 0]) + b"naps\0hp\0" + b"bones\0", "two kinds of params, one of none")
    # by the numbers of the kinds, though the one of Tcl was added first
    p = new_pack()
    p.add_kinds(door)
    p.add_anim(*cat)
    equal(written(p, "params")["PARAM_NAMES"], b"DGPN" + bytes([1, 0, 1, 0]) + bytes([1, 0, 12, 0]) + b"naps\0hp\0", "a kind of .anim added after")
    # none where nobody asks for them, or there are none
    equal(names([("STONE", still)])[1], None, "kinds of .anim of no params")
    p = new_pack()
    p.add_kinds(files("params", DOOR=(ONE % "hold").replace("    method", "    variable hp\n    constructor {} {set hp 6}\n    method")))
    check("PARAM_NAMES" not in written(p, "params"), "a pack of Tcl alone")
    p = new_pack()
    p.add_anims([cat])
    check("PARAM_NAMES" not in written(p, "params"), "a pack of .anim alone")
    # offsets of 16 bits: 65535 bytes at most, in all
    long = ["p" * 250 + f"{i:04}" for i in range(256)]

    def many(last):
        """Kinds with 8 params of 255 bytes each, NUL and all, and one more of a name of so many letters."""
        kinds = [(f"K{i}", "".join(f"param {n} 0\n" for n in long[8 * i:8 * i + 8]) + still) for i in range(32)]
        return kinds + [("LAST", f"param {'q' * last} 0\n" + still)]

    room = 65535 - 8 - 4 * 33 - 255 * 256
    equal(len(names(many(room - 1))[1]), 65535, "65535 bytes of names")
    refused("65536 bytes of names", lambda: names(many(room)), ("params", "65536", "65535"))


def own_name():
    """The names SCRIPTS and PARAM_NAMES: the packer's in a pack with kinds of Tcl, the game's in any other."""
    door = files("own", DOOR=ONE % "frame A 1")
    for own in ("SCRIPTS", "PARAM_NAMES"):
        p = new_pack()
        p.add_blob(own, b"the game's")
        p.add_anim("CAT", "param naps 2\nscript sit\n    hold\n")
        equal(written(p, "own")[own], b"the game's", f"a blob of the game named {own}")
        refused(f"kinds of Tcl after a blob {own}", lambda: p.add_kinds(door), (own,))
        equal(written(p, "own")[own], b"the game's", "the blob of the game after the refusal")
        p = new_pack()
        p.add_kinds(door)
        for name in (own, own.lower()):
            refused(f"a blob {own} after kinds of Tcl", lambda: p.add_blob(name, b""), (name, own))
        written(p, "own")
        refused(f"a blob {own} after the pack is written", lambda: p.add_blob(own, b""), (own,))
        equal(p.add_kinds([("GATE", files("own", GATE=(ONE % "frame A 1").replace("DOOR", "GATE"))[0][1])]), [2], "more kinds after the pack is written")
        refused(f"a kind named {own}", lambda: new_pack().add_kinds(files("own", **{own: (ONE % "hold").replace("DOOR", own)})), (own,))


def names_many():
    """A pack of a thousand pictures: a mistake names those alike, not all of them."""
    images = [f"HERO_WALK_{i}{c}" for i in range(500) for c in "ab"]
    p = new_pack(images)
    p.add_kinds(files("many", DOOR=ONE % "frame HERO_WALK_499b 100"))
    written(p, "many")
    got = refused("a picture misspelt among a thousand", lambda: new_pack(images).add_kinds(files("many", DOOR=ONE % "frame HERO_WLAK_499b 100")),
                  ('DOOR.tcl:2: bad image "HERO_WLAK_499b"', "HERO_WALK_499b"))
    check(len(got) < 300, f"the error is short: {len(got)}")
    # a name no script can write as it is: the others stay
    p = new_pack(["stand-1", "A"])
    p.add_kinds(files("many", DOOR=ONE % "frame A 100"))
    written(p, "many")


def doc_in(folder):
    """The document of kinds/ in a folder of the build, its pictures drawn there."""
    folder = os.path.join(out, folder)
    shutil.copytree(os.path.join(here, "kinds"), folder)
    for kind, pictures in (("CAT", ("sit",)), ("DOOR", ("shut", "open_1", "open_2", "open_3"))):
        os.makedirs(os.path.join(folder, kind))
        for i, name in enumerate(pictures):
            im = Image.new("P", (4, 3))
            im.putpalette([0, 0, 0, 255, 0, 0, 0, 255, 0] + [0] * 759)
            im.putdata([0, 1, 1, 0, 0, 1, 1, i % 3, 2, 2, 2, 2])
            im.save(os.path.join(folder, kind, name + ".png"))
    return folder


def packed(folder, name, **more):
    p = Pack("KINDS")
    p.add_sprites(os.path.join(folder, "kinds.json"), **more)
    p.write(os.path.join(out, name + ".pack"), os.path.join(out, name + "_pack.h"))
    return p


def documents():
    """A document with a kind of each language beside its sets; its names, those of its dialogs and scenes too."""
    p = packed(doc_in("doc"), "kinds")
    blobs = [n for n, _ in p.blobs]
    equal(blobs[:2], ["CAT", "DOOR"], "the kinds of .anim first")
    _, scripts, _, params = anim_of(p, "DOOR")
    equal((scripts, params), (["stand", "shut", "opens", "seen"], ["hp", "speed"]), "the scripts and params of the door")
    got = read_kind(dict(p.blobs)["DOOR"])
    equal(p.events[:3], ["hit", "purr", "push"], "the events of the pack")
    equal((got["event_of"], got["events"]), ([0, 2], len(p.events)), "the events of the door")
    equal(got["takes"], [(0, 1, p.point_names["HAND"], 1, blobs.index("HELLO"))], "what is done with the door taken")
    # each names the other, by its number
    cat = dict(p.blobs)["CAT"]
    check(struct.pack("<BBHH", 40, 0, 1, 60) in cat and struct.pack("<BHB", 42, 1, p.events.index("push")) in cat, "the cat senses the door, and one appears")
    equal(anim_of(p, "CAT")[3], ["naps", "speed"], "the params of the cat")
    scene = dict(p.blobs)["SCENE_HALL"]
    check(struct.pack("<HBB", 1, 2, 0) in scene, "a door in a scene, by its script")
    data = dict(p.blobs)["VARIABLES"]
    equal(data, struct.pack("<IHHii", 0x52564744, 2, 2, 5, 3) + b"score\0lives\0", "the variables, their names after them")
    # the kinds of two languages of one set
    folder = doc_in("both")
    with open(os.path.join(folder, "DOOR.anim"), "w") as f:
        f.write("script stand\n    hold\n")
    refused("a set of two languages", lambda: packed(folder, "both"), ("DOOR.anim", "DOOR.tcl"))
    # a mistake is told by the file as it lies beside the document
    os.remove(os.path.join(folder, "DOOR.anim"))
    with open(os.path.join(folder, "scripts", "THING.tcl"), "a") as f:
        f.write("on hit stand nowhere now\n")
    message = refused("a mistake in scripts/", lambda: packed(folder, "both"), ("scripts/THING.tcl:16:", "nowhere"))
    check(message.startswith("scripts/THING.tcl:16:"), f"the file by its name beside the document: {message}")


DOCS = os.path.join(here, "..", "..", "docs")
# what the examples of the documents name of a pack
PICTURES = """LAMP_ON LAMP_OFF BIRD_WING_1 BIRD_WING_2 BIRD_WING_3 BIRD_SITS CRAB_WALK_1 CRAB_WALK_2 CRAB_WALK_3 CRAB_WALK_4 FLAKE
HEN_WALK_1 HEN_WALK_2 HEN_PECK DOG_RUN_1 DOG_RUN_2 DOG_SIT SHEEP_POSE_1 SHEEP_POSE_2 SHEEP_POSE_3 SHEEP_POSE_4 RUNNER_STAND RUNNER_RUN_1 RUNNER_RUN_2
RUNNER_RUN_3 RUNNER_LEAP HERO_STAND HERO_STEP HERO_RUN_1 HERO_RUN_2 HERO_RUN_3 HERO_RUN_4 HERO_LEAP HOVER STONE_FLIES STONE_LIES
WALKER_WALK_1 WALKER_WALK_2 WALKER_FALLS WALKER_LANDS KNIGHT_STAND KNIGHT_STRIKE_1 KNIGHT_STRIKE_2 KNIGHT_STRIKE_3 KNIGHT_STAGGERS FLASK
FLASK_SHARDS THROWER_STAND THROWER_THROW_1 THROWER_THROW_2 THROWER_THROW_3 DAGGERS_1 DAGGERS_2 DAGGERS_3 SWORD_1 SWORD_2 SWORD_3
WOLF_STANDS WOLF_RUNS_1 WOLF_RUNS_2 LANTERN BOMB BOMB_BURNS_1 BOMB_BURNS_2 BOMB_BURSTS_1 BOMB_BURSTS_2 SPARK COIN_1 COIN_2 COIN_3
COIN_4 COIN_GOES PAC_LEFT_1 PAC_LEFT_2 PAC_FULL PAC_DIE_1 PAC_DIE_2 PAC_DIE_3""".split()


def examples_in(text):
    """
    The examples of a document that a comment above them marks, [(line, kind or None, text)]: <!-- file KIND.tcl -->, a
    whole file (scripts/ in its name: one that kinds share); <!-- steps -->, a piece of a script, put into one here.
    """
    found = []
    for m in re.finditer(r"^<!-- (file (\S+)\.tcl|steps) -->\n```tcl\n(.*?)^```$", text, flags=re.M | re.S):
        line = text[:m.start()].count("\n") + 1
        found.append((line, m.group(2), m.group(3)))
    return found


def example_pack(files_of, name):
    """A pack of the files of some examples, {name: text}, and its lines for test_examples.c."""
    p = new_pack(PICTURES)
    for mask, called in enumerate(("BODY", "FEET", "BLADE", "SHIELD", "TIP")):
        p.name_mask(mask, called)
    p.add_point(PICTURES.index("THROWER_THROW_1"), "HAND", 0, 0)
    p.add_constants(WIDTH=320, STEP=3, STRIDE=1)
    p.add_variable("score", 0)
    p.add_timer("fuse", once="3s", event="burst")
    p.add_music("theme", TUNE)
    # a floor, and the feet it is felt with: for the C of the overview (test_doc_c.c)
    p.add_tileset("GROUND", 8, 8, [{"name": "floor", "bodies": [{"dx": 0, "dy": 0, "w": 8, "h": 8}], "pieces": []}], ["back"])
    for i, called in enumerate(PICTURES):
        if called.startswith("WALKER"):
            p.add_mask(i, 1, 0, 0, 1, 1, [1])
    kinds, bases = [], []
    for file, text in files_of.items():
        path = os.path.join(out, "examples", name + "_files", file + ".tcl")
        os.makedirs(os.path.dirname(path), exist_ok=True)
        with open(path, "w", encoding="utf-8") as f:
            f.write(text)
        bases.append(path) if file.startswith("scripts/") else kinds.append((file, path))
    p.add_kinds(kinds, bases)
    blobs = list(written(p, os.path.join("examples", name)))
    lines = []
    for kind, scripts, _, _ in p.anims:
        # the methods the engine asks (of a sense, of a path) are named as scripts are, and no actor is ever in them
        asked = re.findall(r"sense where \S+ \S+ (\w+)|method (\w+) {\w", files_of[kind])
        asked = [name for pair in asked for name in pair]
        lines += [f"{name} {blobs.index('SCRIPTS')} {blobs.index('VARIABLES')} {kind} {blobs.index(kind)} {script} {i} {len(p.events)}"
                  for i, script in enumerate(scripts) if script not in asked]
    return lines


def code_of(language, body):
    """The lines of an example without its comments: what is the same in the documents of both languages."""
    if language == "c":
        body = re.sub(r"/\*.*?\*/", "", body, flags=re.S)
    elif language == "tcl":
        body = re.sub(r"^[ \t]*#.*$|[ \t]*;#.*$", "", body, flags=re.M)
    return [line.rstrip() for line in body.split("\n") if line.strip()]


def same_examples():
    """
    The documents in Russian show the code of those in English, but for its comments: every example in Tcl, marked or a
    piece, and the C that is marked, built (<!-- c -->) or no more than the same in both (<!-- same -->); in the document
    of the scripts whatever else has a language as well.
    """
    for name in ("animation", "workflow", "overview"):
        shown = []
        for language in ("en", "ru"):
            with open(os.path.join(DOCS, f"{name}-{language}.md"), encoding="utf-8") as f:
                text = f.read()
            blocks = re.findall(r"^(?:<!-- (.*?) -->\n)?```(\w+)\n(.*?)^```$", text, flags=re.M | re.S)
            shown.append([(mark, kind, code_of(kind, body)) for mark, kind, body in blocks
                          if name == "animation" or kind == "tcl" or mark in ("c", "same")])
        en, ru = shown
        check(len(en) > 0, f"{name}: no example is found")
        marks = [(mark, kind) for mark, kind, _ in en]
        equal([(mark, kind) for mark, kind, _ in ru], marks, f"{name}-ru: the examples, in their order")
        if [(mark, kind) for mark, kind, _ in ru] == marks:
            for (mark, kind, want), (_, _, got) in zip(en, ru):
                equal(got, want, f"{name}-ru: the example {mark or kind + ', ' + want[0]}")


def examples():
    """The examples of the documents compile as they stand there, a reader's copy as well; test_examples.c plays them."""
    os.makedirs(os.path.join(out, "examples"))
    runs, count = [], 0
    for document in ("animation-en", "workflow-en", "overview-en", "animation-ru", "workflow-ru", "overview-ru"):
        with open(os.path.join(DOCS, document + ".md"), encoding="utf-8") as f:
            text = f.read()
        marks = len(re.findall(r"^<!-- (?:file|steps)\b", text, flags=re.M))
        found = examples_in(text)
        equal(len(found), marks, f"{document}: each mark has an example under it")
        whole = {name: "\n" * line + body for line, name, body in found if name}
        equal(len(whole), sum(1 for _, name, _ in found if name), f"{document}: a file is shown once")
        for i, (_, _, body) in enumerate(e for e in found if e[1] is None):
            whole[f"STEPS_{i + 1}"] = f"oo::class create STEPS_{i + 1} {{\n    variable hp n\n    method stand {{}} {{\n{body}        frame LAMP_ON 1\n    }}\n}}\n"
        count += len(whole)
        if not whole:
            check(False, f"{document}: no example is marked")
            continue
        try:
            runs += example_pack(whole, document.replace("-", "_"))
        except ValueError as e:
            check(False, f"{document}.md, an example: {e}")
    check(count > 40, f"examples of the documents: {count}")
    with open(os.path.join(out, "examples", "examples.txt"), "w", encoding="utf-8") as f:
        f.write("\n".join(runs) + "\n")


def same_bytes():
    """Two runs in two folders, one pack: no path of the machine in it, no order of chance."""
    code = ("import os, sys; sys.path.insert(0, sys.argv[1]); from dgx_ge_pack import Pack; p = Pack('KINDS');"
            "p.add_sprites(os.path.join(sys.argv[2], 'kinds.json')); p.write(sys.argv[3], sys.argv[4])")
    got = []
    for i, name in enumerate(("first", os.path.join("other", "folder"))):
        folder = doc_in(name)
        pack, header = os.path.join(out, f"same{i}.pack"), os.path.join(out, f"same{i}.h")
        run = subprocess.run([sys.executable, "-I", "-c", code, os.path.join(here, "..", "..", "tools"), folder, pack, header],
                             capture_output=True, text=True, cwd=folder)
        equal((run.returncode, run.stderr), (0, ""), "a run of its own")
        got.append([open(path, "rb").read() for path in (pack, header) if os.path.exists(path)])
    check(got[0] == got[1] and len(got[0]) == 2, "two runs in two folders, one pack")


def beside():
    """The kinds of .anim are the same bytes with a kind of Tcl beside them and without."""
    folder = doc_in("alone")
    with open(os.path.join(folder, "CAT.anim"), "w", encoding="utf-8") as f:
        f.write("event hit, purr\nparam naps 2\nscript sit\n    frame CAT_SIT 100ms\n    hold\non purr: sit -> sit now\n")  # it names no door
    alike = packed(folder, "alone")
    os.remove(os.path.join(folder, "DOOR.tcl"))
    with open(os.path.join(folder, "kinds.json"), encoding="utf-8") as f:
        text = f.read()
    with open(os.path.join(folder, "kinds.json"), "w", encoding="utf-8") as f:
        f.write(text.replace('"type": "actor", "name": "door", "set": "DOOR", "script": "opens", "x": 30, "y": 28, "params": {"speed": 7}',
                             '"type": "actor", "name": "door", "set": "CAT", "x": 30, "y": 28'))
    alone = packed(folder, "alone")
    check(alone.tcl is None and alike.tcl is not None, "with a kind of Tcl and without")
    equal(alone.blobs[0], alike.blobs[0], "the kind of .anim")
    blobs = dict(alone.blobs)
    check("SCRIPTS" not in blobs and struct.unpack_from("<IH", blobs["VARIABLES"])[1] == 1, "no kind of Tcl: no module, the variables as before")
    check("TCL" not in alone.header("KINDS") and "ACTOR_CELLS" not in alone.header("KINDS"), "no kind of Tcl: nothing of it in the header")


def header():
    """What the build of the game takes from the header: the cells of a script, the commands to keep, an error with no Tcl."""
    text = ("oo::class create DOOR {\n    method stand {} {frame A 100; goto on_it}\n"
            "    method on_it {} {foreach {a b c d} {1 2 3 4} {frame A 1; set e $a}}\n    unexport on_it\n"
            "    method count {} {set a 1; set b 2; set c 3; set d 4; set e 5; set f 6; set g 7; set h 8; return $h}\n    unexport count\n"
            "    method opens {} {my count; frame A [lindex [lsort {3 1 2}] 0]; if {[key held a]} {branch}}\n}\n")
    p = new_pack()
    p.add_kinds(files("header", DOOR=text))
    lines = p.header("K").splitlines()
    check("#define K_ACTOR_CELLS 7" in lines, f"the cells of a label, not those of a method called: {[n for n in lines if 'CELLS' in n]}")
    check('#define K_TCL_COMMANDS "branch,frame,goto,key held,lsort"' in lines, f"the commands: {[n for n in lines if 'COMMANDS' in n]}")
    p = new_pack()
    p.add_kinds(files("header", DOOR=ONE % "hold"))
    check("#define K_ACTOR_CELLS 1" in p.header("K").splitlines(), "a cell at least")
    # a label or a procedure the actor goes to, however it is written: its 5 variables counted; what is only called is not
    jumps = ("proc far {{n 0}} {set b 2; set c 3; set d 4; set e 5; frame A 100}\nproc sum {} {set a 1; set b 2; set c 3; set d 4; set e 5; set f 6}\n"
             "oo::class create THING {\n    method Low {} {set a 1; set b 2; set c 3; set d 4; set e 5; frame A 100}\n}\n"
             "oo::class create DOOR {\n    superclass THING\n    method stand {} {\n        # no goto\n        sum; set x far; %s\n    }\n"
             "    method Lab {} {set a 1; set b 2; set c 3; set d 4; set e 5; frame A 100}\n"
             "    method Nook-2 {} {set a 1; set b 2; set c 3; set d 4; set e 5; frame A 100}\n}\n")
    own = os.path.join(out, "leap.tcmd")
    with open(own, "w") as f:
        f.write("prefix game_\ncommand leap {to method}\ncommand spring up {to method} {n int 0}\n")
    named = ("goto Lab", "goto {Lab}", 'goto "Lab"', "goto \\\n            Lab", "goto \\\n            {Lab}", '"goto" Lab', "::goto Lab", "goto Nook-2",
             "goto Low", "if {$image > 1} {goto Lab}", "catch {goto Lab}", "tailcall my Lab", "tailcall my {Lab}", 'tailcall my "Lab"',
             "tailcall my \\\n            Lab", "tailcall \\\n            my Lab", "tailcall \\\n            my \\\n            {Lab}", "{tailcall} {my} Low",
             "tailcall far", "tailcall ::far 1", 'tailcall "far"', "catch {tailcall far}", "tailcall tailcall far", "leap Lab", "spring up {Lab} 3")
    computed = ("goto L\\x61b", "tailcall $x", "tailcall [set x]", "tailcall {*}{far 1}", "set c tailcall; $c $x")  # any of them: the 6 of sum too
    for go, cells in [(g, 5) for g in named] + [(g, 6) for g in computed]:
        p = new_pack()
        p.add_kinds(files("header", DOOR=jumps.replace("%s", go)), commands=[own])
        got = [n for n in p.header("K").splitlines() if "define K_ACTOR_CELLS" in n]
        equal(got, [f"#define K_ACTOR_CELLS {cells}"], f"the cells of what the actor goes to by {go!r}")
    p = new_pack()
    p.add_kinds(files("header", DOOR=jumps.replace("%s", "my Lab")))
    check("#define K_ACTOR_CELLS 1\n" in p.header("K"), "a method called, and a word goto in a comment, count for nothing")
    # as C reads it, with a header of the engine that says only what is asked of it
    p = new_pack()
    p.add_kinds(files("header", DOOR=text))
    written(p, "cells")
    with open(os.path.join(out, "dgx_ge_anim.h"), "w") as f:
        f.write("#define DGX_GE_ANIM_PARAMS 4\n#if DGX_GE_TCL && !defined(DGX_GE_ACTOR_CELLS)\n#define DGX_GE_ACTOR_CELLS 4\n#endif\n")
    with open(os.path.join(out, "cells.c"), "w") as f:
        f.write('#include "cells_pack.h"\nconst char *const commands = K_TCL_COMMANDS;\n')
    for flags, words in (([], ("CONFIG_DGX_GE_TCL",)), (["-DDGX_GE_TCL=1"], ("DGX_GE_ACTOR_CELLS", "dgx_ge_params_of_pack")),
                         (["-DDGX_GE_TCL=1", "-DDGX_GE_ACTOR_CELLS=7"], None)):
        run = subprocess.run([os.environ.get("CC", "gcc"), "-fsyntax-only", "-I", out, *flags, os.path.join(out, "cells.c")], capture_output=True, text=True)
        check(run.returncode == 0 if words is None else run.returncode != 0 and all(w in run.stderr for w in words) and run.stderr.count("error: #error") == 1,
              f"a build with {flags}: {run.returncode} {run.stderr[-400:]}")


def machines():
    """A pack with a kind of .anim, or with the rules of a map, stops a build that has no machine for them; one of Tcl alone does not."""
    folder = os.path.join(out, "machines")
    os.makedirs(folder)
    with open(os.path.join(folder, "dgx_ge_anim.h"), "w") as f:  # of the engine's header what is asked of it, but not whether the machine is there
        f.write("#define DGX_GE_ANIM_PARAMS 4\n#define DGX_GE_TCL 1\n#define DGX_GE_ACTOR_CELLS 4\n")
    door = files("machines", DOOR=ONE % "frame A 1")

    def ruled(kinds):
        p = new_pack()
        if kinds:
            p.add_kinds(kinds)
        g = Graph("WORLD")
        g.map("m", rules="script begin\n    hold\n")
        a = g.scene("m", 1)
        g.entry(a, "in", 0, 0)
        g.start(a, "in")
        p.add_graph(g)
        return p

    def both(anims, kinds):
        p = new_pack()
        p.add_both(anims, kinds)
        return p

    cat = [("CAT", "script sit\n    hold\n")]
    for what, p, old in (("anim", both(cat, ()), True), ("both", both(cat, door), True), ("rules", ruled(()), True), ("rules_tcl", ruled(door), True),
                         ("tcl", both((), door), False), ("none", new_pack(), False)):
        written(p, os.path.join("machines", what))
        source = os.path.join(folder, what + ".c")
        with open(source, "w") as f:
            f.write(f'#include "{what}_pack.h"\nint one;\n')
        for flags, taken in (([], True), (["-DDGX_GE_ANIM=1"], True), (["-DDGX_GE_ANIM=0"], not old)):
            run = subprocess.run([os.environ.get("CC", "gcc"), "-fsyntax-only", "-I", folder, *flags, source], capture_output=True, text=True)
            check(run.returncode == 0 if taken else run.returncode != 0 and "CONFIG_DGX_GE_ANIM" in run.stderr and run.stderr.count("error: #error") == 1,
                  f"a pack of {what}, a build with {flags}: {run.returncode} {run.stderr[-400:]}")
        equal("DGX_GE_ANIM)" in p.header("K"), old, f"a pack of {what}: whether its header asks for the machine")


def lines():
    """The tables of lines in a file of their own, and not in the pack."""
    p = new_pack()
    p.add_kinds(files("lines", DOOR=ONE % "frame A 100"))
    whole = len(written(p, "whole")["SCRIPTS"])
    path = os.path.join(out, "lines.txt")
    short = written(p, "short", lines_path=path)["SCRIPTS"]
    check(len(short) < whole, f"a module of no lines is smaller: {len(short)}, {whole}")
    with open(path, encoding="utf-8") as f:
        check("DOOR.tcl" in f.read(), "the tables of lines")


def commands():
    """The commands in C of the game itself, and a command named as the script runs told of."""
    path = os.path.join(out, "own.tcmd")
    with open(path, "w") as f:
        f.write("prefix game_\ncommand quake {n int} {t talk}\n")
    p = new_pack()
    p.add_kinds(files("commands", DOOR=ONE % "quake 3 HELLO; set c hold; $c"), commands=[path], later={"talk": ["HELLO"]})
    p.add_dialog('dialog HELLO\n    say game "Hi." 1s\n')
    check('"hold' not in p.header("K") and "quake" in p.header("K"), "a command of the game")
    told, sys.stderr = sys.stderr, open(os.path.join(out, "told.txt"), "w")
    try:
        written(p, "commands")
    finally:
        sys.stderr.close()
        sys.stderr = told
    with open(os.path.join(out, "told.txt")) as f:
        text = f.read()
    check(text.count("DOOR.tcl:2: warning") == 1, f"a command named as the script runs: {text}")
    check(any("DOOR.tcl:2:" in w for w in p.warnings), "among the warnings of the pack")
    # those of a document
    folder = doc_in("own_commands")
    with open(os.path.join(folder, "DOOR.tcl"), "a", encoding="utf-8") as f:
        f.write("oo::define DOOR method falls {} {quake 3 HELLO; hold}\n")
    refused("a command of the game not described", lambda: packed(folder, "own_commands"), ("DOOR.tcl:", "quake"))
    p = packed(folder, "own_commands", commands=[path])
    check("falls" in anim_of(p, "DOOR")[1] and "quake" in p.header("KINDS"), "a command of the game in a document")


def names():
    """The fingerprint of the names of a pack (<PREFIX>_PACK_NAMES) with kinds of Tcl: of the header, not of the scripts."""
    def built(folder, script):
        p = new_pack()
        p.add_kinds(files(folder, DOOR=ONE % script))
        return p, written(p, folder)["SCRIPTS"], re.search(r"#define K_PACK_NAMES (\w+)", p.header("K")).group(1)

    _, module, was = built("names", "frame A 100")
    _, other, same = built("names_time", "frame A 200")
    check(module != other, "another constant of a script: another module")
    equal(same, was, "another constant of a script: the same names")
    _, _, more = built("names_more", "frame A 100}\n    method shut {} {hold")
    check(more != was, f"a new script: other names, {more}")
    _, _, command = built("names_command", "frame A 100; flip")
    check(command != was, f"a command the firmware did not keep: other names, {command}")
    # the same scripts and dialogs in another language: another pack, one header for both
    po = os.path.join(out, "names.po")
    with open(po, "w", encoding="utf-8") as f:
        f.write('msgid ""\nmsgstr "Content-Type: text/plain; charset=UTF-8\\n"\n\nmsgctxt "HELLO"\nmsgid "Hi."\nmsgstr "Привет, привет!"\n')
    got = []
    for language in (None, po):
        p = new_pack()
        if language:
            p.translate(language)
        p.add_kinds(files("names", DOOR=ONE % "frame A 100"))
        p.add_dialog('dialog HELLO\n    say game "Hi." 1s\n')
        got.append((written(p, "language")["STRINGS"], p.header("K")))
    check(got[0][0] != got[1][0] and got[0][1] == got[1][1], "a pack in two languages: other strings, the same header")


def compiler():
    """The compiler of DGX: built once for its sources, where the user's cache is; or the one that is named."""
    from dgx_ge_tcl import compiler as compiler_of
    from dgx_ge_tcl import dgx_dir
    path = compiler_of()
    check(path.startswith(os.path.join(os.environ["XDG_CACHE_HOME"], "dgx-ge")), f"in the cache: {path}")
    made = os.stat(path).st_mtime_ns
    equal((compiler_of(), os.stat(path).st_mtime_ns), (path, made), "built once")
    door = files("compiler", DOOR=ONE % "frame A 1")

    def pack():
        p = new_pack()
        p.add_kinds(door)

    # the one named, by a path from where the packer runs as well; one that is not there, or does not run
    os.environ["DGX_TCLC"] = os.path.relpath(path)
    equal(compiler_of(), path, "the one named, from here")
    pack()
    os.environ["DGX_TCLC"] = os.path.join("somewhere", "dgx_tclc")
    refused("one named that is not there", pack, ("DGX_TCLC", os.path.abspath(os.path.join("somewhere", "dgx_tclc"))))
    os.environ["DGX_TCLC"] = own = os.path.join(out, "no_program")
    with open(own, "w") as f:
        f.write("no program\n")
    refused("one named that does not run", pack, ("DGX_TCLC", own))
    del os.environ["DGX_TCLC"]
    # the cache: by a path from here as well; one that cannot be written, or whose compiler does not run
    cache = os.environ["XDG_CACHE_HOME"]
    os.environ["XDG_CACHE_HOME"] = os.path.relpath(cache)
    equal(compiler_of(), path, "a cache named from here")
    pack()
    os.environ["XDG_CACHE_HOME"] = shut = os.path.join(out, "shut")
    with open(shut, "w") as f:
        f.write("a file, and no folder\n")
    refused("a cache that is no folder", pack, ("XDG_CACHE_HOME", os.path.join(shut, "dgx-ge")))
    if os.name != "nt" and os.geteuid():
        for name, locked in (("read_only", ""), ("read_only_inside", "dgx-ge")):
            os.environ["XDG_CACHE_HOME"] = shut = os.path.join(out, name)
            locked = os.path.join(shut, locked)
            os.makedirs(locked)
            os.chmod(locked, 0o555)
            refused(f"a cache that cannot be written: {name}", pack, ("XDG_CACHE_HOME", os.path.join(shut, "dgx-ge")))
            os.chmod(locked, 0o755)
        os.environ["XDG_CACHE_HOME"] = idle = os.path.join(out, "idle")
        os.makedirs(os.path.join(idle, "dgx-ge"))
        with open(os.path.join(idle, "dgx-ge", os.path.basename(path)), "w") as f:
            f.write("no program\n")
        refused("a cache whose compiler does not run", pack, ("XDG_CACHE_HOME", os.path.join(idle, "dgx-ge")))
    os.environ["XDG_CACHE_HOME"] = cache
    was = os.environ["DGX_DIR"]
    os.environ["DGX_DIR"] = os.path.join(out, "nothing")
    refused("a DGX that is not there", dgx_dir, ("DGX_DIR", "nothing"))
    os.makedirs(os.path.join(out, "old", "src"))
    refused("a DGX of no Tcl", lambda: compiler_of(os.path.join(out, "old")), ("old", "Tcl", "0.12.24 or newer"))
    os.environ["DGX_DIR"] = was

    # a DGX older than the engine's own descriptions: said so, before the words of its compiler (which one stands in for here)
    line = 'dgx_ge_actor.tcmd:187: word "list" of the kind args cannot have a value of its own'
    old = os.path.join(out, "old", "dgx_tclc")
    with open(old, "w") as f:
        f.write(f"#!/bin/sh\necho '{line}' >&2\nexit 1\n")
    os.chmod(old, 0o755)
    os.environ["DGX_TCLC"] = old
    said = refused("a DGX older than the engine", lambda: new_pack().add_kinds(files("old", DOOR=ONE % "frame A 1")), ("need DGX 0.12.24 or newer", old))
    check(said.endswith(line), f"a DGX older than the engine: {said}")
    del os.environ["DGX_TCLC"]


def places():
    """
    Where DGX is with no DGX_DIR: where a build of ESP-IDF takes it, in its order (components/ of the project, beside the
    engine, managed_components/), else a checkout beside the engine's; and the folder told is there, also when the engine is
    a component by links to a checkout: what is beside the component is taken, never what is beside the checkout.
    """
    managed, components, name = "managed_components", "components", "jef-sure__dgx"

    def at(*path):
        return os.path.join(out, "places", *path)

    def dgx(*path):
        os.makedirs(os.path.join(at(*path), "src"))
        return at(*path)

    def engine(*path):
        os.makedirs(os.path.join(at(*path), "tools"))
        shutil.copy(os.path.join(here, "..", "..", "tools", "dgx_ge_tcl.py"), os.path.join(at(*path), "tools"))
        return at(*path)

    def found(engine):
        code = f"import sys\nsys.path.insert(0, {os.path.join(engine, 'tools')!r})\nfrom dgx_ge_tcl import dgx_dir\nprint(dgx_dir())"
        r = subprocess.run([sys.executable, "-I", "-B", "-c", code], capture_output=True, text=True, cwd=out,
                           env={k: v for k, v in os.environ.items() if k != "DGX_DIR"})
        return (r.stdout or r.stderr).strip()

    registry = engine("a", managed, "jef-sure__dgx-ge")
    said = found(registry)
    check("ValueError" in said and all(w in said for w in ("DGX_DIR", at("a", components, name), at("a", managed, name))), f"no DGX: {said}")
    of_registry = dgx("a", managed, name)
    equal(found(registry), of_registry, "beside the engine of the registry")
    of_project = dgx("a", components, name)
    equal(found(registry), of_project, "components/ of the project over managed_components/")
    own = engine("b", components, "jef-sure__dgx-ge")
    of_registry = dgx("b", managed, name)
    equal(found(own), of_registry, "the engine in components/, DGX of the registry")
    checkout = engine("c", "esp32-component-dgx-ge")
    beside = dgx("c", "esp32-component-dgx")
    equal(found(checkout), beside, "checkouts side by side")
    parts, whole = at("d", "component", "jef-sure__dgx-ge"), at("e", components, "jef-sure__dgx-ge")
    try:
        os.makedirs(parts)
        os.symlink(os.path.join(checkout, "tools"), os.path.join(parts, "tools"))
        os.makedirs(os.path.dirname(whole))
        os.symlink(checkout, whole)
    except OSError as e:  # Windows without the right to make links
        print(f"test_kinds.py: an engine by links skipped ({e})")
        return
    for linked, where in ((parts, ("d", "component")), (whole, ("e", managed))):
        said = found(linked)
        check("ValueError" in said and beside not in said, f"an engine by links, no DGX beside it: {said}")
        of_build = dgx(*where, name)
        equal(found(linked), of_build, "an engine by links")


for test in (run_of_build, procs, methods, events, declared, later, rules, order, series, refusals, together, names_of_params, own_name, names_many, documents, examples, same_examples, same_bytes, beside, header, machines, names, lines, commands, compiler, places):
    test()

print("test_kinds.py: ok" if not failed else "test_kinds.py:\n  " + "\n  ".join(failed))
sys.exit(1 if failed else 0)
