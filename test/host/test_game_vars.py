"""
The game's variables in the packer: declared in a pack (and in a document), named in the header, their blob; shown in the
lines of dialogs; refused where they would be wrong (named as a constant, a number of the game or a question, a tile's).
What scripts and dialogs do with them test_kinds.py and test_talk_rules.py look at.
"""
import json
import os
import shutil
import struct
import sys

sys.path.insert(0, os.path.join(os.path.dirname(__file__), "..", "..", "tools"))
from dgx_ge_dialog import DialogError, Strings, _numbers_by_name  # noqa: E402
from dgx_ge_pack import Pack  # noqa: E402

here = os.path.dirname(os.path.abspath(__file__))
out = os.path.join(here, "build", "game_vars")
shutil.rmtree(out, ignore_errors=True)
os.makedirs(out)
failed = []


def check(ok, what):
    if not ok:
        failed.append(what)


def refused(what, call, words=()):
    """call raises a ValueError (a DialogError) whose message has all the words."""
    try:
        call()
    except (ValueError, DialogError) as e:
        check(all(w in str(e) for w in words), f"{what}: {e}")
        return
    except Exception as e:  # noqa: BLE001
        check(False, f"{what}: {type(e).__name__} {e}, not a refusal")
        return
    check(False, f"{what}: taken")


def kind(name, body, before=""):
    """A kind in Tcl, its class of this body in a file: as add_kinds takes one."""
    path = os.path.join(out, f"{name}.tcl")
    with open(path, "w") as f:
        f.write(f"{before}\noo::class create {name} {{{body}}}\n")
    return [(name, path)]


# the pack: declared in order, the header names them and how many, the blob VARIABLES the values they begin with
p = Pack("V")
p.add_variable("volume", 2)
p.add_variable("score")
p.add_variable("best", -5.0)  # a whole number as a JSON writer may give it
p.add_kinds(kind("HERO", "variable hp; constructor {} {set hp 3}; method stand {} {incr ::game(score) [expr {$::game(volume) * 10}]; hold}"))
p.write(os.path.join(out, "v.pack"), os.path.join(out, "v_pack.h"))
header = open(os.path.join(out, "v_pack.h")).read()
for line in ("#define V_GAME_VAR_VOLUME 0", "#define V_GAME_VAR_SCORE 1", "#define V_GAME_VAR_BEST 2", "#define V_GAME_VAR_COUNT 3",
             "#define V_BLOB_VARIABLES 1"):
    check(line in header, f"the header has no {line!r}")
blob = dict(p.blobs)["VARIABLES"]
check(blob == struct.pack("<IHH3i", 0x52564744, 2, 3, 2, 0, -5) + b"volume\0score\0best\0", f"the blob of the variables {blob.hex()}")
check("V_HERO_GAME_" not in header and "#define V_ANIM_PARAMS 2" in header, "the variables are no params, no questions")
# none declared: no blob, no lines
p = Pack("N")
p.add_kinds(kind("HERO", "method stand {} {hold}"))
check("VARIABLES" not in dict(p.blobs) and "GAME_VAR" not in p.header("N"), "no variables: nothing of them")

# refusals of the pack: values, names twice, a name of another thing (either order), a name the header would give twice
for bad in (2.5, True, "3", 2 ** 31, None):
    refused(f"a variable of the value {bad!r}", lambda: Pack("R").add_variable("x", bad), ("variable x",))
for bad in ("1x", "a-b", "", "game_var.x"):
    refused(f"a variable named {bad!r}", lambda: Pack("R").add_variable(bad, 0), ("variable",))
p = Pack("R")
p.add_variable("lives", 3)
refused("a variable declared twice", lambda: p.add_variable("lives", 4), ("declared already",))
refused("a variable named as another in upper case", lambda: p.add_variable("LIVES", 4), ("declared already",))
refused("a constant named as a variable", lambda: p.add_constants(lives=3), ("constant lives", "variable"))
refused("a number of the game named as a variable", lambda: p.add_game(Lives=3), ("Lives", "variable"))
ASKS = "method stand {} {hold}"
refused("a question named as a variable", lambda: p.add_kinds(kind("HERO", ASKS, "enum game lives")), ("lives", "variable"))
p = Pack("R")
p.add_variable("lives", 3)
refused("a question named as a variable in upper case", lambda: p.add_kinds(kind("HERO", ASKS, "enum game LIVES")), ("LIVES", "variable"))
p = Pack("R")
p.add_constants(BOARD_PAD=1)
p.add_game(kinds=8)
p.add_kinds(kind("HERO", ASKS, "enum game far"))
refused("a variable named as a constant", lambda: p.add_variable("board_pad", 0), ("board_pad", "constant"))
refused("a variable named as a number of the game", lambda: p.add_variable("kinds", 0), ("kinds", "number of the game"))
refused("a variable named as a question", lambda: p.add_variable("far", 0), ("far", "question", "HERO"))
# a number of the game VAR_SCORE is V_GAME_VAR_SCORE too: two things, refused even with the same number
p = Pack("R")
p.add_game(VAR_SCORE=1)
p.add_variable("score", 0)
refused("a number of the game named as a variable's macro", lambda: p.header("R"), ("R_GAME_VAR_SCORE",))
p = Pack("R")
p.add_variable("score", 0)
p.add_game(kinds=0)
p.add_game(VAR_SCORE=0)  # its place 1, the variable's number 0: other lines
refused("a number of the game named as a variable's macro, another number", lambda: p.header("R"), ("R_GAME_VAR_SCORE",))
# the most a pack declares: a variable's number is a byte
p = Pack("R")
for i in range(256):
    p.add_variable(f"v{i}", i)
refused("a variable past the most", lambda: p.add_variable("more", 0), ("256",))

# a document: its variables, [{"name", "value"}] by their numbers, before its dialogs read them
doc = {"format": "dgx-ge-sprites", "formatVersion": 1, "sets": [], "variables": [{"name": "volume", "value": 3}, {"name": "score"}]}
os.makedirs(os.path.join(out, "doc", "dialogs"))
with open(os.path.join(out, "doc", "game.json"), "w") as f:
    json.dump(doc, f)
with open(os.path.join(out, "doc", "dialogs", "page.tcl"), "w") as f:
    f.write('enum role game\noo::class create page {method start {} {say game "Score {game_var.score}" -ms 1000}}\n')
p = Pack("D")
p.add_sprites(os.path.join(out, "doc", "game.json"))
check(p.variables == [("volume", 3), ("score", 0)], f"the document's variables {p.variables}")
# the letters the pack can print: a hole of a variable is the digits and the minus, not its braces nor its name
check(p.letters() == "".join(sorted(set("0123456789- Scoer"))), f"the letters of a line of a variable {p.letters()!r}")

# a translation of a line shows the same variables, in its own order
s = Strings({("o", "{game_var.score} of {game_var.sound}"): "из {game_var.sound} — {game_var.score}"})
s.id("o", "{game_var.score} of {game_var.sound}", _numbers_by_name(["game_var.score", "game_var.sound"], "o"))
check(s.texts == ["из {1} — {0}"], f"a translation of a line of variables in another order: {s.texts}")

print("test_game_vars.py: ok" if not failed else "test_game_vars.py:\n  " + "\n  ".join(failed))
sys.exit(1 if failed else 0)
