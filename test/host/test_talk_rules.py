"""
Dialogs in Tcl in the packer (tools/dgx_ge_talk.py, Pack.add_dialogs): their blobs (DGDL 8) by the layout of
include/dgx_ge_dialog.h, the strings and the template of translations, what is refused and where it says the mistake is,
the dialogs of a document.
"""
import json
import os
import re
import shutil
import struct
import subprocess
import sys
import tempfile

sys.path.insert(0, os.path.join(os.path.dirname(__file__), "..", "..", "tools"))
from dgx_ge_anim import AnimError  # noqa: E402
from dgx_ge_dialog import DialogError  # noqa: E402
from dgx_ge_pack import Pack  # noqa: E402

here = os.path.dirname(os.path.abspath(__file__))
out = os.path.join(here, "build", "talks")
shutil.rmtree(out, ignore_errors=True)
os.makedirs(out)
failed = []


def check(ok, what):
    if not ok:
        failed.append(what)


def equal(got, want, what):
    check(got == want, f"{what}: {got!r}, not {want!r}")


def refused(what, call, words=()):
    """call raises an error of the packer whose message has all the words."""
    try:
        call()
    except (ValueError, AnimError, DialogError) as e:
        check(all(w in str(e) for w in words), f"{what}: {e}")
        return
    except Exception as e:  # noqa: BLE001
        check(False, f"{what}: {type(e).__name__} {e}, not a refusal")
        return
    check(False, f"{what}: taken")


KID = "enum event calm\noo::class create KID {\n    variable hp gold\n    constructor {} {set hp 3; set gold 0}\n    method rest {} {frame A 1}\n}\n"
GUARD = "oo::class create GUARD {\n    variable hp anger\n    constructor {} {set hp 5; set anger 1}\n    method rest {} {frame A 1}\n}\n"
WINE = "oo::class create WINE {\n    method rest {} {frame A 1}\n}\n"


def file(folder, name, text):
    path = os.path.join(out, folder, name)
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, "w", encoding="utf-8") as f:
        f.write(text)
    return path


def new_pack(folder, translations=None):
    """A pack of two pictures, three kinds, two variables of the game and a field."""
    p = Pack("K")
    s = p.add_set("SET", [(255, 0, 0)])
    for name in ("A", "GUARD_FACE", "KID_FACE"):
        p.add_image(name, s, 1, 1, [1], 4)
    p.add_variable("level", 1)
    p.add_variable("sound", 1)
    p.add_field("name", 16)
    p.strings.translations.update(translations or {})
    p.add_kinds([("KID", file(folder, "KID.tcl", KID)), ("GUARD", file(folder, "GUARD.tcl", GUARD)), ("WINE", file(folder, "WINE.tcl", WINE))])
    return p


def read_talk(blob):
    """The parts of a blob of a dialog, by the layout of include/dgx_ge_dialog.h."""
    magic, version, roles, flags, texts, numbers, ui, start, at, size = struct.unpack_from("<4sHBBHH3sBII", blob)
    check(magic == b"DGDL" and version == 8, f"the header of a dialog {magic} {version}")
    got = {"roles": roles, "flags": flags, "ui": ui, "start": start, "kind": blob[at:at + size]}
    check(at % 4 == 0 and at + size == len(blob), f"the kind of a dialog lies at {at}, {size} bytes of {len(blob)}")
    pos = 24
    for part in ("kinds", "names", "faces"):
        got[part] = list(struct.unpack_from(f"<{roles}H", blob, pos))
        pos += 2 * roles
    got["texts"] = []
    for _ in range(texts):
        phrase, more, string, forms, count = struct.unpack_from("<HHHBB", blob, pos)
        got["texts"].append((phrase, more, string, forms, list(blob[pos + 8:pos + 8 + count])))
        pos += 8 + count
    got["numbers"] = [list(blob[pos + i * (roles + 2):pos + (i + 1) * (roles + 2)]) for i in range(numbers)]
    pos += numbers * (roles + 2)
    check(at - 4 < pos <= at, f"the parts of a dialog end at {pos}, its kind lies at {at}")
    return got


def talk_of(folder, text, name="guard_post", translations=None, pack=None):
    """A pack with one more dialog of this text: (the pack, its number)."""
    p = pack or new_pack(folder, translations)
    return p, p.add_dialogs([file(folder, f"dialogs/{name}.tcl", text)])[0]


def said(p, number):
    """What a dialog says, in the order of its phrases: (its string or its forms, the numbers it shows)."""
    t = read_talk(p.blobs[number][1])
    return [(p.strings.texts[s] if forms == 1 else p.strings.texts[s:s + forms], [t["numbers"][n] for n in shown]) for _, _, s, forms, shown in t["texts"]]


HEAD = "enum role game guard kid\noo::class create guard_post {\n"
CAST = 'cast guard GUARD -name "Guard" -face GUARD_FACE\ncast kid KID\n'


def example():
    """The dialog the description of the commands shows, taken out of it, and the same in the language of .dlg."""
    with open(os.path.join(here, "..", "..", "src", "tcl", "dgx_ge_actor.tcmd"), encoding="utf-8") as f:
        text = f.read().split("# --- dialogs ---", 1)[1]
    shown = "\n".join(line[6:] for line in text.splitlines() if line.startswith("#     ")) + "\n"
    check("oo::class create guard_post" in shown, "an example of a dialog in the description of the commands")
    p, number = talk_of("example", shown)
    t = read_talk(p.blobs[number][1])
    blobs = [n for n, _ in p.blobs]
    images = [im[0] for im in p.images]
    equal(blobs[number], "GUARD_POST", "the name of the blob")
    equal([blobs[k] for k in t["kinds"]], ["GUARD", "KID"], "the kinds of the roles")
    equal([p.strings.texts[n] for n in t["names"]], ["Guard", "Prince"], "the names of the roles")
    equal([images[f] for f in t["faces"]], ["GUARD_FACE", "KID_FACE"], "the faces of the roles")
    equal((t["flags"], t["ui"]), (0, b"\xff" * 3), "a dialog with no settings, which stops nothing")
    # an answer goes to any method, whatever letter its name begins with: C enters the exported ones only
    equal(struct.unpack_from("<H", t["kind"], 6)[0], 4, "every method of a dialog is a script of it: start, Friend, Drink, Silent")
    head = p.header("K")
    check("#define K_GUARD_POST_ROLE_GUARD 0\n#define K_GUARD_POST_ROLE_KID 1\n" in head, "the roles in the header")
    # the same said in .dlg: the same strings in the same context
    old = new_pack("example")
    old.add_dialog('dialog guard_post\nroles guard GUARD "Guard" face GUARD_FACE, kid KID "Prince" face KID_FACE\n'
                   + "".join(f'    say guard "{m}"\n' for _, m, _ in p.strings.used if m not in ("Guard", "Prince")) + "    end\n")
    equal(sorted(p.strings.used), sorted(old.strings.used), "the strings of the template")
    entries = [set(s.strings.pot().split("\n\n")) for s in (p, old)]
    equal(entries[0], entries[1], "the template of translations")


def layout():
    """The kind of the dialog, its flags, the events of the interface, phrases as the module of the written pack has them."""
    text = ("enum role game guard kid\noo::class create guard_post {\n    variable tries\n    constructor {} {set tries 3}\n"
            '    method before {} {say guard "{tries}"}\n'.replace("{tries}", "{hp} left")
            + '    method start {} {\n        style menu\n        say game "{tries} tries"\n        setting "Sound" KID sound\n        field "Name" name\n'
              '        answer "Back" before\n        choose game\n    }\n}\n' + CAST + "pause\n")
    p, number = talk_of("layout", text)
    t = read_talk(p.blobs[number][1])
    equal(t["flags"], 1, "pause")
    equal([p.events[e] for e in t["ui"]], ["activate", "more", "less"], "the events of a page of settings")
    magic, version, scripts, _, params = struct.unpack_from("<4sHHHH", t["kind"])
    equal((magic, version, scripts, params), (b"DGAN", 14, 2, 1), "the kind of a dialog")
    equal(t["start"], 1, "the number of the method start among the scripts")
    equal(p.styles, ["menu"], "the styles a dialog names")
    equal(said(p, number), [("{hp} left", [[0xFF, 0xFF, 0, 0]]), ("{tries} tries", [[0xFF, 0, 0xFF, 0xFF]]), ("Sound", []), ("Name", []), ("Back", [])],
          "what the dialog says")
    # kinds added after it, with phrases of another dialog before its own: the numbers are those of the module written
    p.add_dialogs([file("layout", "dialogs/another.tcl", 'enum role game\noo::class create another {method start {} {say game "Found!"}}\n')])
    p.add_kinds([("LATE", file("layout", "LATE.tcl", WINE.replace("WINE", "LATE")))])
    strings = list(p.strings.texts)
    p.write(os.path.join(out, "layout.pack"), os.path.join(out, "layout_pack.h"))
    equal(p.strings.texts, strings, "the strings, once the pack is written")
    listed = phrases_of(p)
    for name in ("guard_post", "another"):
        blob = dict(p.blobs)[name.upper()]
        for phrase, more, string, _, _ in read_talk(blob)["texts"]:
            equal((listed[phrase], more), ((name, p.strings.texts[string]), 0xFFFF), "a phrase of the module and its string")
    check([x[0] for x in read_talk(dict(p.blobs)["GUARD_POST"])["texts"]] == sorted(x[0] for x in read_talk(dict(p.blobs)["GUARD_POST"])["texts"]),
          "the texts by their phrases")
    check("#define K_ANIM_PARAMS 2\n" in p.header("K"), "the params of the header")


def phrases_of(p):
    """The phrases of the module of a pack: number -> (class, text)."""
    return {n: (cls, text) for n, (cls, text, _) in enumerate(p.tcl.module.phrases)}


def numbers():
    """Forms of a number, two numbers, a translation with them in another order, params and variables."""
    text = (HEAD + "    method start {} {\n"
            '        say guard "{hp} life" "{hp} lives"\n        say kid "{hp} life" "{hp} lives"\n        say kid "{gold} of {hp}"\n'
            '        say game "Level {game_var.level}"\n        say guard "One key" "{anger} keys"\n        say guard "Halt!"\n'
            '        set r kid\n        say $r "{gold} gold"\n    }\n}\n' + CAST)
    ru = {("", ""): "Plural-Forms: nplurals=3; plural=(n%10==1 && n%100!=11 ? 0 : n%10>=2 && n%10<=4 && (n%100<10 || n%100>=20) ? 1 : 2);\n",
          ("guard_post", "{hp} life"): ["{hp} жизнь", "{hp} жизни", "{hp} жизней"],
          ("guard_post", "{gold} of {hp}"): "Из {hp}: {gold}"}
    p, number = talk_of("numbers", text, translations=ru)
    equal(said(p, number), [(["{hp} жизнь", "{hp} жизни", "{hp} жизней"], [[0xFF, 0xFF, 0, 0]]),
                            ("Из {1}: {0}", [[0xFF, 0xFF, 0xFF, 1], [0xFF, 0xFF, 0, 0]]),
                            ("Level {game_var.level}", [[0, 0xFF, 0xFF, 0xFF]]),
                            (["One key", "{anger} keys", "{anger} keys"], [[0xFF, 0xFF, 1, 0xFF]]),
                            ("Halt!", []), ("{gold} gold", [[0xFF, 0xFF, 0xFF, 1]])], "numbers in lines")
    # what the role game says with a kind of its own
    p, number = talk_of("numbers", HEAD + '    method start {} {say game "{gold} gold"}\n}\n' + CAST + "cast game KID\n")
    t = read_talk(p.blobs[number][1])
    equal((t["flags"], t["numbers"]), (2, [[0xFF, 1, 0xFF, 1]]), "the numbers of the actor of the game")
    # one text as a line of one form and as the first of two
    p, number = talk_of("numbers", HEAD + '    method start {} {say kid "{hp} life"; say kid "{hp} life" "{hp} lives"}\n}\n' + CAST)
    t = read_talk(p.blobs[number][1])
    equal([(x[0], x[1], x[3]) for x in t["texts"]], [(0, 1, 2), (0, 0xFFFF, 1)], "a text with the text for many and without")
    # a file saved with its accents apart: msgids and fonts have them together
    p, number = talk_of("numbers", HEAD + '    method start {} {say kid "Cafe\u0301"}\n}\n' + CAST)
    equal(said(p, number), [("Caf\u00e9", [])], "a text in NFC")


def bases():
    """A dialog made of a class it shares with others: its phrases in the context of that class, its roles."""
    p = new_pack("bases", {("PARTING", "Bye."): "Пока."})
    base = file("bases", "scripts/parting.tcl", 'enum role game guard kid\noo::class create PARTING {method bye {} {say guard "Bye."}; method Later {} {goto bye}}\n')
    talks = [file("bases", f"dialogs/{n}.tcl", f'oo::class create {n} {{superclass PARTING; method start {{}} {{say kid "Hi."; goto bye}}}}\n' + CAST)
             for n in ("first", "second")]
    a, b = p.add_dialogs(talks, bases=[base])
    for number in (a, b):
        equal(sorted(s for s, _ in said(p, number)), ["Hi.", "Пока."], "what a dialog of a base says")
        equal(read_talk(p.blobs[number][1])["roles"], 2, "the roles of the base's file")
        equal(struct.unpack_from("<H", read_talk(p.blobs[number][1])["kind"], 6)[0], 3, "every method of a dialog with a base: bye, Later, start")
    p.write(os.path.join(out, "bases.pack"), os.path.join(out, "bases_pack.h"))
    module = dict(p.blobs)["SCRIPTS"]
    check(b"first.tcl" in module and os.path.dirname(out).encode() not in module and tempfile.gettempdir().encode() + b"/" not in module,
          "no path of the computer in the module")
    check(("PARTING", "Bye.", None) in p.strings.used and ("first", "Hi.", None) in p.strings.used and ("second", "Hi.", None) in p.strings.used,
          f"the contexts {p.strings.used}")


def refusals():
    def talk(what, body, words, head=HEAD, cast=CAST, name="guard_post"):
        refused(what, lambda: talk_of("wrong", head + body + "}\n" + cast, name), words)

    line = "    method start {} {%s}\n"
    at = "dialogs/guard_post.tcl:3: "
    talk("a text put together", line % 'set n 1; say guard "x $n"', (at, "phrase"))
    talk("no role", line % 'say nobody "x"', (at, "nobody"))
    talk("no kind", line % 'say guard "x"', ("dialogs/guard_post.tcl:5: ", "NOPE"), cast="cast guard NOPE\ncast kid KID\n")
    talk("a role with no line cast", line % 'say guard "x"', ("dialogs/guard_post.tcl: ", "kid", "cast"), cast="cast guard GUARD\n")
    talk("a role cast twice", line % 'say guard "x"', ("dialogs/guard_post.tcl:7: ", "guard"), cast=CAST + "cast guard GUARD\n")
    talk("a face of no picture", line % 'say guard "x"', ("dialogs/guard_post.tcl:5: ", "NOPE"), cast="cast guard GUARD -face NOPE\ncast kid KID\n")
    talk("cast with another word", line % 'say guard "x"', ("dialogs/guard_post.tcl:5: ", "-face"), cast="cast guard GUARD -color 3\ncast kid KID\n")
    talk("cast of any kind", line % 'say guard "x"', ("dialogs/guard_post.tcl:5: ", "kind"), cast="cast guard any\ncast kid KID\n")
    talk("no method start", '    method begin {} {say guard "x"}\n', ("dialogs/guard_post.tcl: ", "start"))
    talk("a param the role has not", line % 'say guard "{gold} gold"', (at, "gold", "GUARD"))
    talk("a param no role has", line % 'set r kid; say $r "{hop} left"', (at, "hop"))
    talk("a param beside a variable of the game", line % 'say guard "{hp} of {game_var.level}"', (at, "not both"))
    talk("no such variable of the game", line % 'say guard "{game_var.lives}"', (at, "lives"))
    talk("five numbers", line % 'say guard "{hp}{hp}{hp}{hp}{hp}"', (at, "4"))
    talk("other numbers for many", line % 'say guard "{hp} {anger}" "{anger} {hp}"', (at, "same order"))
    talk("a text for many of no number", line % 'say guard "one" "many"', (at, "number"))
    talk("a line of nothing", line % 'say guard "" "{hp} left"', (at, "text"))
    talk("a number in an answer", line % 'answer "{hp} left" start; choose kid', (at, "{hp}"))
    talk("a time of nothing", line % 'say guard "x" -ms 0', (at, "1..65535"))
    talk("a time too long", line % 'say guard "x" -ms 70000', (at, "1..65535"))
    talk("an answer to no method", line % 'answer "x" nowhere; choose kid', (at, "nowhere"))
    talk("a setting of no variable", line % 'setting "x" KID nope; choose game', (at, "nope"))
    talk("a setting of any kind", line % 'setting "x" any sound; choose game', (at, "kind"))
    talk("a field the game has not", line % 'field "x" nope; choose game', (at, "nope"))
    talk("rules of an actor", line % 'say guard "x"', ("dialogs/guard_post.tcl:7: ", "keys"), cast=CAST + "keys start start\n")
    talk("the first role is no game", line % 'say guard "x"', ("dialogs/guard_post.tcl: ", "game"), head=HEAD.replace("role game", "role"))
    talk("no roles at all", line % "goto start", ("dialogs/guard_post.tcl: ", "enum role game"), head="\noo::class create guard_post {\n", cast="")
    nine = " ".join(f"r{i}" for i in range(9))
    talk("nine roles", line % 'say r0 "x"', ("dialogs/guard_post.tcl: ", "8"), head=f"enum role game {nine}\noo::class create guard_post {{\n",
         cast="".join(f"cast r{i} KID\n" for i in range(9)))
    talk("a class of another name", line % 'say guard "x"', ("dialogs/gate.tcl", "gate"), name="gate")
    # a line said by an actor; a procedure that says one
    refused("a kind that speaks", lambda: new_pack("wrong").add_kinds([("ACTOR", file("wrong", "ACTOR.tcl",
            'enum role game\noo::class create ACTOR {\n    method rest {} {say game "x"}\n}\n'))]), ("ACTOR.tcl:3: ", "dialog"))
    refused("a kind with a line cast", lambda: new_pack("wrong").add_kinds([("ACTOR", file("wrong", "ACTOR.tcl",
            'enum role game kid\noo::class create ACTOR {\n    method rest {} {frame A 1}\n}\ncast kid KID\n'))]), ("ACTOR.tcl:5: ", "dialog"))
    p = new_pack("wrong", {("guard_post", "{hp} left"): "{hop} осталось"})
    refused("a translation of a number the line has not", lambda: talk_of("wrong", HEAD + line % 'say guard "{hp} left"' + "}\n" + CAST, pack=p),
            ("hop", "guard_post"))
    p, _ = talk_of("wrong", HEAD + line % 'say guard "x"' + "}\n" + CAST)
    refused("a dialog twice", lambda: talk_of("wrong", HEAD + line % 'say guard "x"' + "}\n" + CAST, pack=p), ("GUARD_POST", "twice"))


def alone():
    """A pack of dialogs and no kinds of Tcl; what take and later names name."""
    p = Pack("K")
    p.add_dialogs([file("alone", "dialogs/found.tcl", 'enum role game\noo::class create found {method start {} {timer dusk 100; say game "Found!"}}\n'
                                                      .replace("timer dusk 100; ", ""))])
    p.write(os.path.join(out, "alone.pack"), os.path.join(out, "alone_pack.h"))
    check({"FOUND", "SCRIPTS", "STRINGS"} <= {n for n, _ in p.blobs}, f"the blobs of a pack of dialogs {[n for n, _ in p.blobs]}")
    # a script that opens a dialog added after it, and one that names it by take
    p = Pack("K")
    s = p.add_set("SET", [(255, 0, 0)])
    p.add_image("A", s, 1, 1, [1], 4)
    p.add_kinds([("KEY", file("alone", "KEY.tcl", "enum event found\noo::class create KEY {\n    method rest {} {frame A 1}\n}\ntake found search -talk found\n"))],
                later={"talk": ["found"]})
    number = p.add_dialogs([file("alone", "dialogs/found.tcl", 'enum role game\noo::class create found {method start {} {say game "Found!"}}\n')])[0]
    p.write(os.path.join(out, "late.pack"), os.path.join(out, "late_pack.h"))
    check(struct.pack("<H", number) in dict(p.blobs)["KEY"][-12:], "the number of a dialog in a line take")


def documents():
    """The dialogs of a document: dialogs/*.tcl beside it, with the bases of scripts/, beside those of .dlg."""
    from PIL import Image

    folder = os.path.join(out, "doc")
    os.makedirs(os.path.join(folder, "KID"), exist_ok=True)
    for name in ("A", "GUARD_FACE"):
        im = Image.new("P", (1, 1), 1)
        im.putpalette([0, 0, 0, 255, 0, 0])
        im.save(os.path.join(folder, "KID", name + ".png"))
    file("doc", "KID.tcl", KID.replace("frame A 1", "frame KID_A 1"))
    file("doc", "scripts/parting.tcl", 'enum role game kid\noo::class create PARTING {method bye {} {say kid "Bye."}}\n')
    file("doc", "dialogs/gate.tcl", "oo::class create gate {superclass PARTING; method start {} {timer dusk start 100; goto bye}}\ncast kid KID\n"
                                    .replace("timer dusk start 100; ", ""))
    file("doc", "dialogs/old.dlg", 'dialog old\nroles kid KID\n    say kid "Old."\n    end\n')
    doc = {"format": "dgx-ge-sprites", "formatVersion": 1, "sets": [{"name": "KID", "frames": [{"image": "A.png", "width": 1, "height": 1, "origin": {"x": 0, "y": 0}}]}]}
    path = file("doc", "doc.json", json.dumps(doc))
    p = Pack("K")
    p.add_sprites(path)
    equal([n for n, _ in p.dialogs], ["gate", "old"], "the dialogs of a document")
    file("doc", "dialogs/old.tcl", 'enum role game\noo::class create old {method start {} {say game "x"}}\n')
    refused("a dialog in both languages", lambda: Pack("K").add_sprites(path), ("old.dlg", "old.tcl"))


def older():
    """A compiler that tells no phrases is one of an older DGX."""
    script = file("older", "dgx_tclc", '#!/bin/sh\necho "usage: dgx_tclc" >&2\nexit 2\n')
    os.chmod(script, 0o755)
    was = os.environ.get("DGX_TCLC")
    os.environ["DGX_TCLC"] = script
    try:
        refused("an older DGX", lambda: new_pack("older"), ("DGX 0.13 or newer",))
    finally:
        os.environ.pop("DGX_TCLC") if was is None else os.environ.update(DGX_TCLC=was)


for part in (example, layout, numbers, bases, refusals, alone, documents, older):
    part()
print("test_talk_rules.py: ok" if not failed else "test_talk_rules.py: " + "\n".join(failed))
sys.exit(1 if failed else 0)
