"""
Dialogs of .dlg and expressions of tiles translated into Tcl (tools/dgx_ge_dialog_tcl.py, called by dgx_ge_anim_tcl.py):
what each statement becomes, the names and comments kept, what is told to a person and what is refused. The dialogs are
played by test_talk_tcl.c (make_talks_pack.py translates them). The expressions of tiles are worked out here, in every
cell, and what the packer makes of their translations answers the same.
"""
import json
import os
import random
import re
import struct
import subprocess
import sys

here = os.path.dirname(os.path.abspath(__file__))
tools = os.path.join(here, "..", "..", "tools")
sys.path.insert(0, tools)
from dgx_ge_anim import FUNCS, AnimError, Expr, half_away  # noqa: E402
from dgx_ge_dialog_tcl import translate_dialog, translate_tile_expr  # noqa: E402
from dgx_ge_tcl import cell_tables  # noqa: E402

out = os.path.abspath(sys.argv[1])
os.makedirs(out, exist_ok=True)
failed = []


def check(ok, what):
    if not ok:
        failed.append(what)


def whole(what, text, want, *notes):
    """The translation of a dialog, all of it after its first line; notes: words of each line it tells a person, in order."""
    made, told = translate_dialog(text, "talk.dlg")
    head, _, rest = made.partition("\n\n")
    check(head.endswith(": translated from talk.dlg by tools/dgx_ge_anim_tcl.py"), f"{what}: its first line is {head}")
    check(rest == want, f"{what}: not\n{want}\nbut\n{rest}")
    check(len(told) == len(notes) and all(n in t for n, t in zip(notes, told)), f"{what}: it tells {told}, not {notes}")


def has(what, text, *lines, notes=()):
    """The lines, one after another, stand in the translation (however far they are set in)."""
    made, told = translate_dialog(text, "talk.dlg")
    want = "\n".join(line.strip() for line in lines)
    check(want in "\n".join(line.strip() for line in made.splitlines()), f"{what}: no\n{want}\nin\n{made}")
    check(len(told) == len(notes) and all(n in t for n, t in zip(notes, told)), f"{what}: it tells {told}, not {notes}")
    return made


def refused(what, text, *words):
    try:
        translate_dialog(text, "talk.dlg")
    except AnimError as e:
        check(all(w in str(e) for w in words), f"{what}: {e}")
        return
    check(False, f"{what}: translated")


whole("a guard", """# The guard of the door.
# He drinks.

dialog guard_post
roles guard GUARD "Guard" face GUARD_FACE, kid KID "Prince" face KID_FACE   # two of them
style talk
label start
    say guard "Halt! Who goes there?"
    choose kid 8s -> silent   # he waits
        "A friend." -> friend
        # with something to give
        "Have a drink." if count(WINE) > 0 -> drink   # wine only
        "Your death." -> fight
# let in
label friend
    tell guard calm
    say guard "Pass, then." 2s
    end
label drink
    give kid WINE 1 to guard
    goto friend
label silent
    say! guard "Well? Speak!" 500ms
    goto start
label fight
    end
""", """# The guard of the door.
# He drinks.

enum role game guard kid
enum event calm

oo::class create guard_post {
    method start {} {
        style talk
        say guard "Halt! Who goes there?"
        answer "A friend." Friend
        # with something to give
        if {[role count kid WINE] > 0} {answer "Have a drink." Drink}  ;# wine only
        answer "Your death." Fight
        silence 8000 Silent
        choose kid  ;# he waits
    }

    # let in
    method Friend {} {
        role tell guard calm
        say guard "Pass, then." -ms 2000
    }

    method Drink {} {
        role give kid WINE 1 guard
        goto Friend
    }

    method Silent {} {
        say guard "Well? Speak!" -ms 500 -important
        goto start
    }

    method Fight {} {}
}

# two of them
cast guard GUARD -name "Guard" -face GUARD_FACE
cast kid KID -name "Prince" -face KID_FACE
""")

whole("a page of settings", """dialog options
pause
style menu
choose game
    "Sound" control SWITCH game_var.sound
    "Smooth" if game_var.board & BOARD_SCALED control SLIDER3 game_var.smooth
    "Clear" if game_var.board & BOARD_PAD and game_var.pad control SLIDER game_var.clear
    "Name" if not game_var.board field name
    "Back" -> back
label back
    end
""", """enum role game

oo::class create options {
    method start {} {
        style menu
        setting "Sound" SWITCH sound
        if {$::game(board) & $BOARD_SCALED} {setting "Smooth" SLIDER3 smooth}
        if {$::game(board) & $BOARD_PAD && $::game(pad)} {setting "Clear" SLIDER clear}
        if {!$::game(board)} {field "Name" name}
        answer "Back" Back
        choose game
    }

    method Back {} {}
}

pause
""")

# a line of numbers, for one and for many; what a text may hold that Tcl reads otherwise
has("numbers", 'dialog d\nroles kid KID\nsay kid "{hp} life" "{hp} lives" 2s\nsay! game "Clear {game_var.clear}"\n',
    'say kid "{hp} life" "{hp} lives" -ms 2000', 'say game "Clear {game_var.clear}" -important')
made = has("a text as it was", r'''dialog d
roles kid KID "[A] $b"
say kid "it costs $5 [cash] \"now\" \\ {open"
say kid "}{ {hp}"
''', r'say kid "it costs \$5 \[cash] \"now\" \\ \{open"', r'say kid "\}\{ {hp}"')
check(r'cast kid KID -name "\[A] \$b"' in made, f"a name as it was: {made}")

# where a dialog goes on
has("into the next label", 'dialog d\nsay game "a"\nlabel b\nsay game "b"\ngoto b\n', "method start {} {", 'say game "a"', "goto B", "}", "",
    "method B {} {", 'say game "b"', "goto B", "}")
has("past a choice with nothing to choose", 'dialog d\nlabel start\nchoose game\n    "a" if game_var.a -> b\nsay game "none"\nlabel b\nend\n',
    "method start {} {", 'if {$::game(a)} {answer "a" B}', "choose game", 'say game "none"', "goto B", "}")
has("a style of the first label alone", 'dialog d\nstyle one\nlabel a\nsay game "a"\ngoto b\nlabel b\nstyle two\ngoto a\n',
    "method start {} {", "style one", "goto A", "}", "", "method A {} {", 'say game "a"', "goto B")
has("a label named start that is not the first", 'dialog d\nsay game "a"\nlabel start\nsay game "b"\ngoto start\n', "goto Start_", "}", "",
    "method Start_ {} {", 'say game "b"', "goto Start_")
has("labels alike", 'dialog d\nsay game "a"\nlabel b\nsay game "b"\nlabel B\nend\n', "method B {} {", 'say game "b"', "goto B2", "}", "", "method B2 {} {}")
has("what is never reached", 'dialog d\nsay game "a"\nend\nsay game "b"\n', 'say game "a"', "}", notes=["talk.dlg:4: never reached: left out"])
has("a page after a line: a method of its own", 'dialog d\nlabel start\nsay game "a"\nchoose game\n    "S" control SWITCH game_var.s\n    "b" -> start\n',
    'say game "a"', "goto Page", "}", "", "method Page {} {", 'setting "S" SWITCH s', 'answer "b" start', "choose game", "}")
has("the same after another choice", 'dialog d\nchoose game\n    "a" if game_var.a -> b\nchoose game\n    "S" control SWITCH game_var.s\nlabel b\nend\n',
    "choose game", "goto Page", "}", "", "method Page {} {", 'setting "S" SWITCH s', "choose game", "}")

# the one who chooses, or the game's own actor
has("params", 'dialog d\nroles kid KID\ngame SETTINGS\nchoose kid\n    "a" if hp > MOST and timer(clock) < 0 -> b\nchoose game\n    "a" if loud and count(KNIFE) -> b\nlabel b\nend\n',
    'if {[role param kid hp] > $MOST && [timer ms clock] < 0} {answer "a" B}', "choose kid",
    'if {[role param game loud] && [role count game KNIFE]} {answer "a" B}', "choose game")
check("cast game SETTINGS\n" in translate_dialog('dialog d\ngame SETTINGS\nsay game "{loud}"\n', "talk.dlg")[0], "the game's own actor")

# what a person must look at
has("a setting that led on", 'dialog d\nlabel a\nchoose game\n    "S" control SWITCH game_var.s -> a\n    "N" field name -> a\n',
    '# TODO: it led on to a once changed: in Tcl a setting and a field do not, an answer beside it does', 'setting "S" SWITCH s',
    '# TODO: it led on to a once changed: in Tcl a setting and a field do not, an answer beside it does', 'field "N" name', "choose game",
    notes=["talk.dlg:4: TODO: it led on to a", "talk.dlg:5: TODO: it led on to a"])
has("a setting of a param", 'dialog d\ngame SETTINGS\nchoose game\n    "S" control SWITCH sound\n',
    "# TODO: sound was a param of SETTINGS: in Tcl a setting changes a variable of the game, sound is to be one", 'setting "S" SWITCH sound',
    notes=["talk.dlg:4: TODO: sound was a param of SETTINGS"])
has("a number in an answer", 'dialog d\nchoose game\n    "{n} left" -> a\nlabel a\nend\n', '# TODO: {n} was shown as it is written: an answer in Tcl shows no numbers',
    'answer "{n} left" A', "choose game", notes=["talk.dlg:3: TODO: {n} was shown"])

for what, text, words in (
        ("no such statement", 'dialog d\n    shout game "a"\n', ("talk.dlg:2", "no such statement 'shout'")),
        ("a line without a role", 'dialog d\nsay "a"\n', ("talk.dlg:2",)), ("no dialog", "# nothing\n", ("no dialog",)),
        ("a statement before dialog", 'say game "a"\n', ("talk.dlg:1", "dialog <name> first")),
        ("no such label", 'dialog d\ngoto a\n', ("talk.dlg:2", "no label 'a'")), ("no such role", 'dialog d\ntell kid hit\n', ("talk.dlg:2", "no role 'kid'")),
        ("an answer to nowhere", 'dialog d\nchoose game\n    "a"\n', ("talk.dlg:3",)), ("a time", 'dialog d\nsay game "a" 2h\n', ("talk.dlg:2", "a time")),
        ("a broken expression", 'dialog d\nchoose game\n    "a" if 1 + -> b\nlabel b\nend\n', ("talk.dlg:3",)),
        ("a label twice", "dialog d\nlabel a\nlabel a\n", ("talk.dlg:3", "a"))):
    refused(what, text, *words)

# --- expressions of tiles ----------------------------------------------------------------------------------------------
FIELDS = {"q": ("mod", 2, 6), "lo": ("mod", 0, 2), "f11": ("variant", 4, 2)}
for text, want in (("mod > 0 and lo == 2", "$mod > 0 && $lo == 2"), ("not f11", "!$f11"), ("40 - q", "40 - $q"), ("7", "7"),
                   ("q / 2", "$q / 2.0"), ("q % 4", "$q % 4"), ("lo ? 1 : 2", "$lo ? 1 : 2"), ("(mod & 0x7F) == 2", "($mod & 0x7F) == 2")):
    notes = []
    made = translate_tile_expr(text, FIELDS, "here", notes)
    check(made == want and not notes, f"{text}: {made}, not {want}; {notes}")
notes = []
check(translate_tile_expr("mod > 0 and variant == 0", FIELDS, "tile wall", notes) == "$mod > 0 && $variant == 0" and len(notes) == 1
      and "tile wall: 'mod > 0 and variant == 0' reads 40 bits of its cell, 12 at most in Tcl: name the bits of variant it is about as a field" in notes[0],
      f"the whole of variant: {notes}")
for text in ("hp + 1", "rnd(3)", "1 +", "count(WINE)"):
    try:
        check(False, f"{text}: {translate_tile_expr(text, FIELDS, 'here')}")
    except AnimError as e:
        check("here" in str(e), f"{text}: {e}")


class Cell(Expr):
    """An expression of a tile in the language it was in: its names stay names, to be worked out in a cell."""

    def atom(self):
        tok = self.take()
        if tok == "(":
            node = self.choice()
            self.take(")")
            return node
        if tok[0].isdigit() or tok[0] == ".":
            return ("number", float(int(tok, 16)) if tok[:2] == "0x" else float(tok))
        if tok not in FUNCS:
            return ("name", tok)
        self.take("(")
        args = [self.choice()]
        while self.peek() == ",":
            self.take()
            args.append(self.choice())
        self.take(")")
        return ("op", "bitfield" if tok == "field" else tok, args)


def worked_out(node, cell):
    if node[0] == "op":
        return Expr._calc(node[1], [worked_out(a, cell) for a in node[2]])
    return node[1] if node[0] == "number" else cell[node[1]]


def looked_up(table, words):
    """What a table of answers says of a cell, its modifier and its variant (dgx_ge_tiles.h)."""
    if isinstance(table, int):
        return table
    reads, width, low = struct.unpack_from("<BBh", table)
    n = at = 0
    for i in range(reads):
        word, first, bits = table[4 + 3 * i:7 + 3 * i]
        n |= (words[word] >> first & (1 << bits) - 1) << at
        at += bits
    body = table[4 + 3 * reads:]
    return low + (body[n >> 3] >> (n & 7) & 1 if not width else int.from_bytes(body[n * width:(n + 1) * width], "little"))


CELL = {"mod": ("mod", 0, 8), "shift": ("variant", 0, 4), "mark": ("variant", 4, 2), "top": ("variant", 28, 4), "nibble": ("mod", 4, 4)}
WRITTEN = ("-mod / 4", "shift", "mark", "mark + 1", "mark >= 2 and not shift == 3", "8 - mod", "mod < 6", "6 - mod", "mod * 100 - 12000", "mod / 2",
           "0 - mod / 2", "mod % 7 - 3", "(mod & 0x0F) | (shift & 3)", "mod == 3 or shift == 5", "nibble > 6 ? -shift : mark * 3",
           "min(shift, 9) - max(mark, 1)", "abs(shift - 8) * 2", "sin(mod / 10) * 100", "cos(shift) * 30", "sqrt(mod) * 3", "exp(-shift / 4) * 200",
           "top - shift", "top * 1000 - 8000", "xor(shift, mark)", "bits(mod)", "field(mod, 2, 3)", "nibble * 16 + shift", "mod - nibble",
           "0.5 - mark", "shift > 7 ? 0.4 : 0.6")
dice = random.Random(20261225)  # more of them made by dice, always the same


def some(depth):
    if depth == 0:
        return dice.choice(("shift", "mark", "shift", "mark", "0", "1", "2", "3", "7", "0.5", "12"))
    a, b = some(dice.randrange(depth)), some(depth - 1)
    return dice.choice((f"({a}) + ({b})", f"({a}) - ({b})", f"({a}) * {dice.choice('123')}", f"({a}) / ({b})", f"({a}) % ({b})", f"({a}) & ({b})",
                        f"({a}) | ({b})", f"(({a}) == ({b}))", f"(({a}) < ({b}))", f"({a}) and ({b})", f"({a}) or ({b})", f"(not ({a}))", f"-({a})",
                        f"(({a}) ? {b} : {a})", f"min({a}, {b})", f"max({a}, {b})", f"abs({a})", f"bits({a})", f"xor({a}, {b})", f"field({a}, 1, 2)"))


texts = list(WRITTEN)
while len(texts) < len(WRITTEN) + 120:
    text = some(dice.randrange(1, 4))
    if "shift" in text and "mark" in text and text not in texts:
        texts.append(text)
in_tcl = {text: translate_tile_expr(text, CELL, text) for text in texts}
tables = cell_tables({made: text for text, made in in_tcl.items()}, {n: (("mod", "variant").index(word), first, bits) for n, (word, first, bits) in CELL.items()})
vary = 0
for text, made in in_tcl.items():
    tree, table = Cell(text, False, text).tree, tables[made]
    names, answers = set(re.findall(r"[a-z]+", text)), set()
    for mod in range(256) if names & {"mod", "nibble"} else (0,):
        for low in range(64):
            for top in range(16) if "top" in names else (0,):
                cell = {"mod": mod, "nibble": mod >> 4, "shift": low & 15, "mark": low >> 4, "top": top}
                want, got = half_away(worked_out(tree, cell)), looked_up(table, (mod, low | top << 28))
                answers.add(want)
                if got != want:
                    check(False, f"{text} is {made}, in the cell {cell} {got}, not {want}")
                    break
            else:
                continue
            break
        else:
            continue
        break
    vary += len(answers) > 1
check(vary > 30 + 60, f"{vary} of {len(texts)} expressions of tiles are not the same in every cell")

# --- as a program ------------------------------------------------------------------------------------------------------
tool = os.path.join(tools, "dgx_ge_anim_tcl.py")


def run(name, text, *options):
    path = os.path.join(out, name)
    with open(path, "w", encoding="utf-8") as f:
        f.write(text)
    return subprocess.run([sys.executable, "-I", tool, path, *options], capture_output=True, text=True, encoding="utf-8")


done = run("a talk.dlg", 'dialog d\nsay game "\u0419\u043e."\n')
check(done.returncode == 0 and "oo::class create d {" in done.stdout and "\u0419\u043e." in done.stdout and not done.stderr, f"a dialog to the standard output: {done}")
done = run("a talk.dlg", "dialog d\nshout\n")
check(done.returncode == 1 and done.stderr.startswith("a talk.dlg:2: "), f"a mistake in a dialog: {done}")
doc = {"name": "\u0437\u0430\u043b", "tilesets": [{"name": "WALLS", "fields": {"q": ["mod", 2, 6]}, "tiles": [
    {"name": "wall", "bodies": [{"dx": "q - 1", "w": 3, "when": "mod == 2"}], "opening": {"dx": 1, "h": "q * 2"},
     "pieces": [{"layer": "back", "dx": "q / 2", "dy": -3, "pick": "q", "when": "$q > 1", "color": ["ART", "q + 1"]}, {"layer": "back", "color": "q", "when": "variant == 1"}]}]}],
    "sets": [{"when": "mod"}]}
done = run("doc.json", json.dumps(doc, ensure_ascii=False, indent=4) + "\n", "-o", os.path.join(out, "made.json"))
with open(os.path.join(out, "made.json"), encoding="utf-8") as f:
    text = f.read()
want = json.loads(json.dumps(doc))
tile = want["tilesets"][0]["tiles"][0]
tile["bodies"][0].update(dx="$q - 1", when="$mod == 2")
tile["opening"]["h"] = "$q * 2"
tile["pieces"][0].update(dx="$q / 2.0", pick="$q", color=["ART", "$q + 1"])
tile["pieces"][1].update(color="$q", when="$variant == 1")
check(text == json.dumps(want, ensure_ascii=False, indent=4) + "\n", f"a document:\n{text}")
check(done.returncode == 0 and done.stderr.count("\n") == 1 and "doc.json: tileset WALLS: tile wall: 'variant == 1' reads 32 bits" in done.stderr, f"a document: {done}")
again = run("made.json", text)
check(again.returncode == 0 and again.stdout == text, f"a document translated already: {again}")

for what in failed:
    print("FAILED", what)
print("test_translate_talks.py:", f"{len(failed)} failed" if failed else "ok")
sys.exit(1 if failed else 0)
