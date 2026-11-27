"""
What is done with a thing taken in the tools: take on <event>: of an animation, its code past the table of the keys
rules (a table of none when the kind has no keys rules), its event the pack's, a point of the pictures, a dialog added
before by name; what is refused; a kind of no take as it was; the explainer's words.
"""
import os
import struct
import sys

sys.path.insert(0, os.path.join(os.path.dirname(__file__), "..", "..", "tools"))
from dgx_ge_anim import TAKE, AnimError, assemble  # noqa: E402
from dgx_ge_explain import explain  # noqa: E402

failed = []


def check(ok, what):
    if not ok:
        failed.append(what)


POINTS = {"hand": 0, "grip": 1}
KINDS = {"TALE": 9}
BODY = "script lying\n    frame 0 100ms\n    hold\n"


def code_of(blob):
    scripts, events, params, size = struct.unpack_from("<HHHI", blob, 6)
    return blob[20 + 2 * scripts + 2 * params + 2 * scripts * events:][:size], scripts


check(TAKE == {"pockets": 1, "hand": 2, "search": 3}, "the ways of take")
# no take, no keys: the header as before
check(struct.unpack_from("<H", assemble("event picked\n" + BODY).blob, 18)[0] == 0, "no rules: 0 in the header")
# a take with no keys rules: a table of none, then where the take rules are, then they
events = []
done = assemble("event picked\ntake on picked: pockets draw hand, event got, talk TALE\n" + BODY, points=POINTS, kinds=KINDS, events=events)
code, scripts = code_of(done.blob)
table = struct.unpack_from("<H", done.blob, 18)[0] - 1
check(code[table:table + 2 * scripts] == b"\0\0", "a table of no keys rules")
at = struct.unpack_from("<H", code, table + 2 * scripts)[0] - 1
check(at == table + 2 * scripts + 2 and code[at:] == bytes([1]) + struct.pack("<BBBBH", 0, 1, 0, events.index("got"), 9), f"the rule {code[at:].hex()}")
check(events == ["picked", "got"], f"the taker's event the pack's: {events}")
# each way; a number for a talk; keys rules and a take together
for line, want in (("pockets", (1, 0xFF, 0xFF, 0xFFFF)), ("hand grip, event got", (2, 1, 1, 0xFFFF)), ("search, talk 300", (3, 0xFF, 0xFF, 300))):
    done = assemble("event picked, got\ntake on picked: " + line + "\n" + BODY, points=POINTS, kinds=KINDS)
    code, scripts = code_of(done.blob)
    table = struct.unpack_from("<H", done.blob, 18)[0] - 1
    at = struct.unpack_from("<H", code, table + 2 * scripts)[0] - 1
    check(code[at + 2:at + 7] == struct.pack("<BBBH", *want), f"take on picked: {line}: {code[at:].hex()}")
done = assemble("event picked, jump\nkeys lying\n    event jump if key(up)\ntake on picked: pockets\n" + BODY, points=POINTS)
code, scripts = code_of(done.blob)
table = struct.unpack_from("<H", done.blob, 18)[0] - 1
check(struct.unpack_from("<H", code, table)[0] != 0 and code[struct.unpack_from("<H", code, table + 2)[0] - 1] == 1, "keys rules and a take together")
# refused
for text, what in (("take on nothing: pockets\n", "an event not declared"), ("take on picked: pockets draw nose\n", "no such point"),
                   ("take on picked: hand\n", "a hand of no point"), ("take on picked: carry\n", "no such way"),
                   ("take on picked: search, talk NOBODY\n", "a talk of no blob"), ("take on picked: pockets, sing\n", "no such part"),
                   ("take on picked: pockets\ntake on picked: search\n", "twice for one event"), ("take picked: pockets\n", "no on")):
    try:
        assemble("event picked\n" + text + BODY, points=POINTS, kinds=KINDS)
        failed.append(f"taken: {what}")
    except AnimError:
        pass
# a take after a keys block ends the block
done = assemble("event picked, jump\nkeys lying\n    event jump if key(up)\ntake on picked: search\n" + BODY)
check(done.scripts == ["lying"], "a take after a keys block")
# a talk named by a dialog the pack adds after the kind: its number written in then; never added: the pack refused
import tempfile  # noqa: E402
from dgx_ge_pack import Pack  # noqa: E402

pack = Pack("TK")
pack.add_set("ART", [(255, 0, 0)])
pack.add_image("PIC", 0, 1, 1, [1], 1, (0, 0))
coin = pack.add_anim("COINS", "event picked\ntake on picked: pockets, talk FOUND\nscript lying\n    frame PIC 100ms\n    hold\n")
check([t[2] for t in pack.late_talks] == ["FOUND"], f"the talk waits for its dialog: {pack.late_talks}")
# named as the dialog is written (found), not as its blob is (FOUND): the same
other = pack.add_anim("COINS_TOO", "event picked\ntake on picked: search, talk found\nscript lying\n    frame PIC 100ms\n    hold\n")
found = pack.add_dialog('dialog found\nroles kid COINS\n    say kid "a coin" 1s\n    end\n')
blob = pack.blobs[coin][1]
code, scripts = code_of(blob)
table = struct.unpack_from("<H", blob, 18)[0] - 1
at = struct.unpack_from("<H", code, table + 2 * scripts)[0] - 1
check(struct.unpack_from("<H", code, at + 5)[0] == found and not pack.late_talks, f"the dialog's number written in: {code[at:].hex()} {found}")
code, scripts = code_of(pack.blobs[other][1])
table = struct.unpack_from("<H", pack.blobs[other][1], 18)[0] - 1
at = struct.unpack_from("<H", code, table + 2 * scripts)[0] - 1
check(struct.unpack_from("<H", code, at + 5)[0] == found, "a talk named in small letters: the same dialog")
with tempfile.TemporaryDirectory() as out:
    lonely = Pack("TL")
    lonely.add_set("ART", [(255, 0, 0)])
    lonely.add_image("PIC", 0, 1, 1, [1], 1, (0, 0))
    lonely.add_anim("COINS", "event picked\ntake on picked: pockets, talk NOWHERE\nscript lying\n    frame PIC 100ms\n    hold\n")
    try:
        lonely.write(os.path.join(out, "p.pack"), os.path.join(out, "p.h"))
        failed.append("written: a talk of no dialog")
    except ValueError as e:
        check("NOWHERE" in str(e), f"the reason: {e}")
# a dialog added before, named in small letters: numbered at once
third = pack.add_anim("COINS_THREE", "event picked\ntake on picked: search, talk found\nscript lying\n    frame PIC 100ms\n    hold\n")
code, scripts = code_of(pack.blobs[third][1])
table = struct.unpack_from("<H", pack.blobs[third][1], 18)[0] - 1
at = struct.unpack_from("<H", code, table + 2 * scripts)[0] - 1
check(struct.unpack_from("<H", code, at + 5)[0] == found and not pack.late_talks, "a dialog added before, named otherwise: at once")
# alone (not in a pack), a talk of no blob is refused at once
try:
    assemble("event picked\ntake on picked: search, talk NOWHERE\n" + BODY)
    failed.append("taken alone: a talk of no blob")
except AnimError:
    pass

# the explainer
for lang, words in (("en", ("When taken", "by the event `picked`: into the taker's pockets, as many as go in, the rest lies; one into its hand `hand`; "
                            "the taker told `got`; the talk `TALE`")),
                    ("ru", ("Когда взят", "по событию `picked`: в карманы взявшего, сколько войдёт, остальное лежит; одна — ему в руку `hand`; "
                            "взявшему — `got`; разговор `TALE`"))):
    told = explain("event picked\ntake on picked: pockets draw hand, event got, talk TALE\n" + BODY, lang)
    for w in words:
        check(w in told, f"{lang}: {w} not in {told}")

print("test_take_rules.py: ok" if not failed else "test_take_rules.py: " + "\n".join(failed))
sys.exit(1 if failed else 0)
