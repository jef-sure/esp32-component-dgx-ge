"""
The keys rules in the tools: key(), fresh(), pressed() of a button (forward and back by the way the actor faces), image,
in(table, value) in expressions, where they may be read and where not; a keys block of lines (event, use, signal, stop,
by commas, if a condition), a piece put in by include, the table of the rules in the blob's header and the code of its
lines; what is refused; a blob without rules as it was; the explainer's words.
"""
import os
import struct
import sys

sys.path.insert(0, os.path.join(os.path.dirname(__file__), "..", "..", "tools"))
from dgx_ge_anim import EXPR, K, KEYS, USE_BACK, USE_FWD, AnimError, Expr, assemble  # noqa: E402
from dgx_ge_dialog import Strings, assemble_dialog  # noqa: E402
from dgx_ge_explain import explain  # noqa: E402

failed = []


def check(ok, what):
    if not ok:
        failed.append(what)


def refused(text, what):
    try:
        assemble(text)
        failed.append(f"taken: {what}")
    except AnimError:
        pass


check(EXPR["key"] == 56 and EXPR["image"] == 57 and EXPR["in"] == 58, "the numbers of the steps of an expression")
check(K == {"end": 0, "line": 1, "event": 2, "use": 3, "signal": 4, "stop": 5}, "the codes of a line")
check(KEYS["fwd"] == 30 and KEYS["back"] == 31 and KEYS["select"] == 6 and KEYS["a"] == KEYS["action"] == 4, "the buttons' numbers")

# a button: its number, how it is read in bits 5-6
games = []
for text, code in (("pressed(tap)", 2 << 5 | 29), ("key(up)", 2), ("fresh(fwd)", 1 << 5 | 30), ("pressed(select)", 2 << 5 | 6), ("key(back)", 31), ("fresh(r3)", 1 << 5 | 16)):
    got = Expr(text, {}, {}, False, "t", games=games).code()
    check(got == bytes([2, EXPR["key"], code]), f"{text}: {got.hex()}")
check(Expr("image", {}, {}, False, "t", games=games).code() == bytes([1, EXPR["image"]]), "image")
# in(): the table's offset; of a constant, worked out here
tables = {"a": (0, [3, 5]), "b": (6, [7])}
check(Expr("in(b, image)", {}, {}, False, "t", tables=tables, games=games).code() == bytes([4, EXPR["image"], EXPR["in"], 6, 0]), "in(b, image)")
check(Expr("in(a, 5)", {}, {}, False, "t", tables=tables, games=games).constant() == 1.0, "in of a constant: 1")
check(Expr("in(a, 4)", {}, {}, False, "t", tables=tables, games=games).constant() == 0.0, "in of a constant: 0")
# a param or a define of those names is the param, the define
check(Expr("image", {}, {"image": (2, 0)}, False, "t", games=games).code() == bytes([2, EXPR["param"], 2]), "a param named image")
# not in a path, a tile (no actor), a dialog's condition; no such button; no such table
for text, args in (("key(up)", dict(allow_t=True)), ("key(up)", dict(actor=False)), ("key(nose)", {}), ("pressed(back_button)", {}),
                   ("image", dict(allow_t=True)), ("in(none, 1)", {})):
    try:
        allow_t = args.pop("allow_t", False)
        Expr(text, {}, {}, allow_t, "t", games=games, tables=tables, **args)
        failed.append(f"taken: {text} {args}")
    except AnimError:
        pass
try:
    assemble_dialog('dialog d\nroles kid KID\nlabel a\n    choose kid\n        "up" if key(up) -> a\n', Strings(), {"KID": 3}, {"KID": {"hp": (0, 3)}})
    failed.append("taken: key() in a dialog's condition")
except Exception:
    pass

# a blob without rules: none in its header, as before
plain = assemble("event go\nscript s\n    frame 0 100ms\n    hold\n").blob
check(struct.unpack_from("<H", plain, 18)[0] == 0, "no rules: 0 in the header")

# a block: the table after the scripts' code, its lines
TEXT = """event jump, go
param dead 0
keys alive
    stop if dead
keys s
    include alive
    event jump, use up fwd, stop if fresh(fwd) and fresh(up)
    signal 3 + 4
    use arrows back if key(down)
    event go if 0
script s
    frame 0 100ms
    hold
script t
    frame 1 100ms
    hold
on jump: s -> t now
"""
done = assemble(TEXT)
blob = done.blob
scripts, events, params, code_size = struct.unpack_from("<HHHI", blob, 6)
at = struct.unpack_from("<H", blob, 18)[0]
code = blob[20 + 2 * scripts + 2 * params + 2 * scripts * events:][:code_size]
check(at and at - 1 + 2 * scripts == code_size, "the table at the end of the code")
table = struct.unpack_from(f"<{scripts}H", code, at - 1)
check(table[1] == 0 and table[0], f"rules of s, none of t: {table}")
block = code[table[0] - 1:at - 1]
dead = Expr("dead", {}, {"dead": (0, 0)}, False, "t", games=games).code()
cond = Expr("fresh(fwd) and fresh(up)", {}, {}, False, "t", games=games).code()
want = (struct.pack("<BH", K["line"], 1) + dead + bytes([K["stop"]])                                  # the piece put in
        + struct.pack("<BH", K["line"], 2 + 5 + 1) + cond + struct.pack("<BBBIB", K["event"], 0, K["use"], 1 << 2 | USE_FWD, K["stop"])
        + struct.pack("<BHB", K["line"], 2, 0) + bytes([K["signal"], 7])                              # always: no condition
        + struct.pack("<BH", K["line"], 5) + Expr("key(down)", {}, {}, False, "t", games=games).code()
        + struct.pack("<BI", K["use"], 0xF | USE_BACK)
        + bytes([K["end"]]))                                                                          # if 0: never, not kept
check(block == want, f"the block:\n{block.hex()}\n{want.hex()}")

# refused: a line not of the rules, an action not of them, an event not declared, a piece never included or including
# itself, a script given rules twice, a block of a script and a name that is none, a signal not a constant
refused(TEXT.replace("    stop if dead\n", "    frame 0 100ms\n"), "a frame in keys rules")
refused(TEXT.replace("signal 3 + 4", "jump"), "a line of no action")
refused(TEXT.replace("signal 3 + 4", "event nosuch"), "an event not declared")
refused(TEXT.replace("    include alive\n", ""), "a piece never included")
refused(TEXT.replace("    stop if dead\n", "    include alive\n"), "a piece including itself")
refused(TEXT + "keys s\n    stop\n", "a script given rules twice")
refused(TEXT.replace("keys s\n", "keys s, nosuch\n"), "a block of a name that is none")
refused(TEXT.replace("signal 3 + 4", "signal dead"), "a signal not a constant")
refused(TEXT.replace("use arrows back", "use nose"), "use of no button")
refused(TEXT.replace("use arrows back", "use tap"), "use of the pointer")
refused(TEXT.replace("keys alive", "keys s"), "two blocks of one script (a piece named as a script is rules of it)")
# a group gives its scripts the same block
grouped = assemble(TEXT.replace("keys s\n", "keys both\n").replace("on jump", "group both: s, t\non jump")).blob
scripts, events, params, code_size = struct.unpack_from("<HHHI", grouped, 6)
gcode = grouped[20 + 2 * scripts + 2 * params + 2 * scripts * events:][:code_size]
gtable = struct.unpack_from("<2H", gcode, struct.unpack_from("<H", grouped, 18)[0] - 1)
check(gtable[0] == gtable[1] != 0, f"a group: one block for its scripts {gtable}")
# a statement of the animation ends the rules (a param after a block is a param); event is a line of them, so events are
# declared before: one after a block is refused, with the reason
check(assemble("keys s\n    stop\nparam p 2\nscript s\n    frame 0 100ms\n    hold\n").params == ["p"], "a param after the rules")
try:
    assemble("keys s\n    stop\nevent go, come\nscript s\n    frame 0 100ms\n    hold\n")
    failed.append("taken: events declared after the rules")
except AnimError as e:
    check("declared before" in str(e), f"the reason: {e}")

# the explainer: its section, a piece, a line's condition and what it does
for lang, words in (("en", ("Buttons", "the piece “alive”", "if fresh(fwd) and fresh(up): the event `jump`, use up, fwd until let go, no more lines",
                            "the rules “alive”")),
                    ("ru", ("Кнопки", "кусок «alive»", "если fresh(fwd) and fresh(up): событие `jump`, занять up, fwd до отпускания, дальше не смотреть",
                            "правила «alive»"))):
    told = explain(TEXT, lang)
    for w in words:
        check(w in told, f"{lang}: {w} not in\n{told}")
    check("include" not in told.split("###")[1], f"{lang}: the rules' lines are not the last script's")

print("test_keys_rules.py: ok" if not failed else "test_keys_rules.py: " + "\n".join(failed))
sys.exit(1 if failed else 0)
