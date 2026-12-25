"""The assembler of dialogs refuses what is wrong; strings by context, translated or as they are; .po in, .pot out."""
import os
import re
import struct
import sys
import tempfile
from concurrent.futures import ThreadPoolExecutor

sys.path.insert(0, os.path.join(os.path.dirname(__file__), "..", "..", "tools"))
from dgx_ge_anim import Expr  # noqa: E402
from dgx_ge_dialog import DialogError, Strings, assemble_dialog, read_po  # noqa: E402
from dgx_ge_tcl import run_tcl  # noqa: E402

failed = []


def check(ok, what):
    if not ok:
        failed.append(what)


KINDS = {"KID": 3, "KNIFE": 5, "SETTINGS": 6, "SWITCH": 7}
PARAMS = {"KID": {"hp": (0, 3)}, "SETTINGS": {"sound": (0, 1), "volume": (1, 2)}, "SWITCH": {"value": (0, 0)}}
PAGE = "dialog p\ngame SETTINGS\nlabel a\n    choose game\n"
BASE = "dialog d\nroles kid KID\nlabel a\n"
cases = {
    "no dialog": "label a\n    end\n",
    "dialog twice": "dialog d\ndialog e\n    end\n",
    "a role of no kind": "dialog d\nroles kid NOPE\n    end\n",
    "a role named game": "dialog d\nroles game KID\n    end\n",
    "a role twice": "dialog d\nroles kid KID, kid KID\n    end\n",
    "say of no role": BASE + '    say nobody "x"\n',
    "say without quotes": BASE + "    say kid hello\n",
    "something after the string": BASE + '    say kid "x" more\n',
    "an answer leading nowhere": BASE + '    choose kid\n        "x" -> nowhere\n',
    "an answer without its arrow": BASE + '    choose kid\n        "x"\n',
    "a condition of no param": BASE + '    choose kid\n        "x" if strength > 1 -> a\n',
    "goto nowhere": BASE + "    goto nowhere\n",
    "give nothing": BASE + "    give kid KNIFE 0 to kid\n",
    "give of no kind": BASE + "    give kid NOPE 1 to kid\n",
    "tell the game": BASE + "    tell game hit\n",
    "a label twice": BASE + "label a\n    end\n",
    "nothing in it": "dialog d\nroles kid KID\n",
    "no such statement": BASE + "    shout kid \"x\"\n",
"a time of nothing": BASE + '    say kid "x" 0s\n',
    "a time too long": BASE + '    say kid "x" 70s\n',
    "not a time": BASE + '    say kid "x" soon\n',
    "a choice's time leading nowhere": BASE + '    choose kid 3s -> nowhere\n        "x" -> a\n',
    "a choice's time without its label": BASE + '    choose kid 3s\n        "x" -> a\n',
    "a role name not quoted": "dialog d\nroles kid KID Prince\n    end\n",
    "nine roles": "dialog d\nroles " + ", ".join(f"r{i} KID" for i in range(9)) + "\n    end\n",
    "a control of no kind": PAGE + '        "x" control NOPE sound\n',
    "a control of no param": PAGE + '        "x" control SWITCH loudness\n',
    "a control of the game with no game kind": 'dialog p\nlabel a\n    choose game\n        "x" control SWITCH sound\n',
    "the game's kind twice": "dialog p\ngame SETTINGS\ngame SETTINGS\n    end\n",
    "the game of no kind": "dialog p\ngame NOPE\n    end\n",
    "a control before its condition": PAGE + '        "x" control SWITCH sound if volume > 1\n',
    "a face of no picture": 'dialog d\nroles kid KID "Kid" face NOPE\n    end\n',
    "a face before the name": 'dialog d\nroles kid KID face FACE "Kid"\n    end\n',
    "pause with words after it": "dialog d\npause now\n    end\n",
    "pause twice": "dialog d\npause\npause\n    end\n",
}
for name, text in cases.items():
    try:
        assemble_dialog(text, Strings(), KINDS, PARAMS, images={"FACE": 4})
        failed.append(f"{name} was not refused")
    except DialogError:
        pass

# pause: the flags byte after the roles (DGX_GE_DIALOG_PAUSE); none: 0, as before
q = assemble_dialog('dialog q\npause\n    say game "x"\n    end\n', Strings(), KINDS, PARAMS)
r = assemble_dialog('dialog r\n    say game "x"\n    end\n', Strings(), KINDS, PARAMS)
check(q.blob[7] == 1 and r.blob[7] == 0 and q.blob[8:] == r.blob[8:], f"pause flags {q.blob[7]} {r.blob[7]}")

# strings: one msgid in two contexts, one translated; equal strings once; a '#' in a string is no comment
s = Strings({("first", "Thanks."): "Спасибо."})
a = assemble_dialog('dialog first\nroles kid KID\n    say kid "Thanks."\n    say kid "a # b"\n    say game "Thanks."\n    end\n', s, KINDS, PARAMS)
b = assemble_dialog('dialog second\n    say game "Thanks."\n    say game "Спасибо."\n    end\n', s, KINDS, PARAMS)
check(s.texts == ["Спасибо.", "a # b", "Thanks."], f"strings {s.texts}")
check(s.used == [("first", "Thanks.", None), ("first", "a # b", None), ("second", "Thanks.", None), ("second", "Спасибо.", None)], f"used {s.used}")
check(set("Спасибо") <= set(s.characters()), "the characters of the language for the font")
code = a.blob[16 + 6:]  # past the header, the kind, the name and the face of the one role
check(code[:7] == bytes([1, 0, 0]) + struct.pack("<HH", 0, 0), f"say kid string 0, no time: {code[:7].hex()}")
check(b.roles == [] and a.roles == ["kid"], "roles")
# the blob of strings: "DGSS", version, count, no rule (English: n != 1), offsets, UTF-8 ending in 0
blob = s.blob()
magic, version, count, rule = struct.unpack_from("<IHHI", blob, 0)
first = struct.unpack_from("<I", blob, 12)[0]
check(magic == 0x53534744 and version == 3 and rule == 0, "the header of the strings blob")
check(count == 3 and blob[first:first + len("Спасибо.".encode())].decode() == "Спасибо.", "the strings blob")
# strings of a number: the forms of the language in a row (Russian: three) and its rule after the strings
ru = Strings({("", ""): "Plural-Forms: nplurals=3; plural=(n%10==1 && n%100!=11 ? 0 : n%10>=2 && n%10<=4 && "
                        "(n%100<10 || n%100>=20) ? 1 : 2);\n",
              ("t", "{hp} life"): ["{hp} жизнь", "{hp} жизни", "{hp} жизней"]})
d = assemble_dialog('dialog t\nroles kid KID\n    say kid "{hp} life" "{hp} lives" 1s\n    say kid "{hp} apple" "{hp} apples"\n    end\n',
                    ru, KINDS, PARAMS)
check(ru.texts == ["{hp} жизнь", "{hp} жизни", "{hp} жизней", "{hp} apple", "{hp} apples", "{hp} apples"], f"forms {ru.texts}")
code = d.blob[16 + 6:]
check(code[:9] == bytes([8, 0, 0]) + struct.pack("<HHBB", 0, 1000, 3, 0), f"say_n kid string 0, 1s, 3 forms, param hp: {code[:9].hex()}")
_, _, _, rule = struct.unpack_from("<IHHI", ru.blob(), 0)
check(rule and ru.blob()[rule:] == ru.rule() and len(ru.rule()) == 201, "the rule at its offset, to the end")
# the rule is a table: the form of 0..199, by which every larger number goes, and of the numbers below 0
RULES = {
    "Russian": (3, "(n%10==1 && n%100!=11 ? 0 : n%10>=2 && n%10<=4 && (n%100<10 || n%100>=20) ? 1 : 2)"),
    "Polish": (3, "(n==1 ? 0 : n%10>=2 && n%10<=4 && (n%100<12 || n%100>14) ? 1 : 2)"),
    "Arabic": (6, "n==0 ? 0 : n==1 ? 1 : n==2 ? 2 : n%100>=3 && n%100<=10 ? 3 : n%100>=11 ? 4 : 5"),
    "French": (2, "(n > 1)"),
    "Czech": (3, "!(n!=1) ? 0 : n>=2 && n<=4 ? 1 : 2"),
}


def formed(table, n):
    return table[200 if n < 0 else n if n < 200 else 100 + n % 100]


tables = {language: Strings({("", ""): f"Plural-Forms: nplurals={count}; plural={text};\n"}) for language, (count, text) in RULES.items()}
script = []
for language, strings in tables.items():
    table, text = strings.rule(), RULES[language][1]
    check(not strings.warnings(), f"{language}: {strings.warnings()}")
    words = re.sub(r"!(?!=)", " not ", text.replace("&&", " and ").replace("||", " or "))
    wrong = [n for n in range(-5, 1001) if formed(table, n) != Expr(words, {"n": n}, {}, False, language).constant()]
    check(not wrong, f"{language}: the forms of {wrong[:5]}")
    script.append(f"set forms {{{' '.join(map(str, table))}}}\nfor {{set n 0}} {{$n <= 1000000}} {{incr n}} {{\n"
                  "if {[lindex $forms [expr {$n < 200 ? $n : 100 + $n % 100}]] != (" + text.replace("n", "$n") + f")}} {{puts \"{language} $n\"; break}}\n}}\n")
with ThreadPoolExecutor() as pool:
    wrong = "".join(pool.map(lambda text: run_tcl(text, "forms.tcl"), script))
check(not wrong, f"forms up to a million: {wrong}")
check(Strings({("", ""): "Plural-Forms: nplurals=2; plural=(n != 1);\n"}).rule() is None, "the rule of English needs no table")
# a rule that goes on otherwise past 199 is told, one that is none refused
for text, number in (("n == 1000 ? 1 : 0", "1000"), ("n == 1 ? 0 : n != 0 && n % 1000000 == 0 ? 2 : 1", "1000000")):
    said = Strings({("", ""): f"Plural-Forms: nplurals=3; plural={text};\n"}).warnings()
    check(len(said) == 1 and number in said[0].replace(",", " ").split() and "Plural-Forms" in said[0], f"{text}: {said}")
for text, word in (("n == ", "missing operand"), ("m > 1", "m"), ("[exit]", "[exit]"), ("n % 10", "form 3")):
    try:
        Strings({("", ""): f"Plural-Forms: nplurals=3; plural={text};\n"}).rule()
        failed.append(f"the rule {text} was taken")
    except ValueError as e:
        check("Plural-Forms" in str(e) and word in str(e), f"the rule {text}: {e}")
check(ru.forms() == (3, "(n%10==1 && n%100!=11 ? 0 : n%10>=2 && n%10<=4 && (n%100<10 || n%100>=20) ? 1 : 2)"), "the forms of the header")
pot = ru.pot()
check('msgid "{hp} life"\nmsgid_plural "{hp} lives"\nmsgstr[0] ""\nmsgstr[1] ""' in pot, "a string of a number in the template")
for name, text in (("two params shown", 'dialog t\nroles kid KID\n    say kid "{hp} of {gold}"\n    end\n'),
                   ("a param of nobody", 'dialog t\nroles kid KID\n    say kid "{gold} gold" "{gold} gold"\n    end\n'),
                   ("a plural of no param", 'dialog t\nroles kid KID\n    say kid "one" "many"\n    end\n')):
    try:
        assemble_dialog(text, Strings(), KINDS, PARAMS)
        failed.append(f"{name} was not taken as wrong")
    except DialogError:
        pass
# a line of several numbers translated: the same names in the line's order stay as they are; in another order each
# {name} is stored as {i}, its place in the msgid's order (the engine shows that number), its forms too; a name the
# line has not, refused (a line of one number too)
PS = "dialog p\ngame SETTINGS\n    say game \"Sound {sound}, volume {volume}.\"\n    say game \"{volume} loud\" \"{volume} louder\"\n    end\n"
tr = Strings({("", ""): "Plural-Forms: nplurals=3; plural=n%10==1 ? 0 : n<5 ? 1 : 2;\n",
              ("p", "Sound {sound}, volume {volume}."): "Громкость {volume}, звук {sound}.",
              ("p", "{volume} loud"): ["{volume} громко", "{volume} громче", "{volume} громче всех"]})
assemble_dialog(PS, tr, KINDS, PARAMS)
check(tr.texts == ["Громкость {1}, звук {0}.", "{volume} громко", "{volume} громче", "{volume} громче всех"], f"numbers by name {tr.texts}")
same = Strings({("p", "Sound {sound}, volume {volume}."): "Звук {sound}, громкость {volume}."})
assemble_dialog(PS, same, KINDS, PARAMS)
check(same.texts[0] == "Звук {sound}, громкость {volume}.", f"numbers in order {same.texts}")
for name, translation in (("a number the line has not", {("p", "Sound {sound}, volume {volume}."): "Звук {sound}, громкость {volum}."}),
                          ("a number of one the line has not", {("p", "{volume} loud"): ["{volum} громко", "{volume} громче"]})):
    try:
        assemble_dialog(PS, Strings(translation), KINDS, PARAMS)
        failed.append(f"{name} was not refused")
    except DialogError:
        pass
# a choose: answers with conditions of the kind's params and of pockets; important lines
c = assemble_dialog('dialog c\nroles kid KID\nlabel top\n    say! kid "!"\n    choose kid\n        "x" if hp > 1 -> top\n'
                    '        "y" if count(KNIFE) > 0 -> top\n        "z" -> top\n    end\n', Strings(), KINDS, PARAMS)
code = c.blob[22:]
check(code[0] == 1 and code[2] == 1, "say! is important")
check(code[7] == 2 and code[9] == 3 and code[10:14] == bytes(4), f"choose kid of three answers, no time: {code[7:14].hex()}")
# times: a line, a choice and where its silence leads
d = assemble_dialog('dialog t\nlabel a\n    say game "x" 3s\n    choose game 500ms -> b\n        "y" -> a\nlabel b\n    end\n', Strings(), KINDS, PARAMS)
code = d.blob[16:]
check(struct.unpack_from("<H", code, 5)[0] == 3000 and struct.unpack_from("<HH", code, 10) == (500, d.labels["b"]), f"times {code.hex()}")
# names roles are shown by: msgids in the dialog's context, a comma inside one is no separator; none: 0xFFFF
sn = Strings({("n", "Guard"): "Стражник"})
n = assemble_dialog('dialog n\nroles guard KID "Guard", kid KID "Prince, the", x KID\n    end\n', sn, KINDS, PARAMS)
names = struct.unpack_from("<3H", n.blob, 16 + 6)
check(n.roles == ["guard", "kid", "x"] and sn.texts[names[0]] == "Стражник" and sn.texts[names[1]] == "Prince, the" and names[2] == 0xFFFF,
      f"role names {names} {sn.texts}")
# faces: a picture a role, after the names; none: 0xFFFF
f = assemble_dialog('dialog f\nroles guard KID "Guard" face FACE, kid KID face FACE2, x KID\n    end\n', Strings(), KINDS, PARAMS,
                    images={"FACE": 4, "FACE2": 9})
check(struct.unpack_from("<3H", f.blob, 16 + 12) == (4, 9, 0xFFFF), f"role faces {f.blob[28:34].hex()}")
# controls: the game's params by its kind, an answer with no label stays (0xFFFF), the events of the interface added to
# the pack's and named in the header; no controls: none named
events = ["hit"]
p = assemble_dialog(PAGE + '        "Sound" control SWITCH sound\n        "Loud" if volume > 1 control SWITCH volume -> a\n'
                    '        "Back" -> b\nlabel b\n    end\n', Strings(), KINDS, PARAMS, events)
check(events == ["hit", "activate", "more", "less"] and p.blob[12:16] == bytes([1, 2, 3, 0xFF]), f"ui events {events} {p.blob[12:16].hex()}")
code = p.blob[16:]
first = struct.unpack_from("<HHHBB", code, 7)
check(first[1:] == (0xFFFF, 7, 0, 0) and code[15] == 0, f"a control of sound, staying: {first} {code[15]}")
second = struct.unpack_from("<HHHBB", code, 16)
check(second[1:] == (0, 7, 1, 0) and code[24] > 0, f"a control of volume leading to a, a condition: {second}")
check(d.blob[12:16] == b"\xff" * 4, "no controls: no events named")
# .po in (with a multi-line msgstr and an untranslated entry), .pot out
po = tempfile.NamedTemporaryFile("w", suffix=".po", delete=False, encoding="utf-8")
po.write('msgid ""\nmsgstr ""\n\nmsgctxt "d"\nmsgid "Hello"\nmsgstr ""\n"При"\n"вет"\n\nmsgctxt "d"\nmsgid "Bye"\nmsgstr ""\n\n'
         'msgctxt "e"\nmsgid "Say \\"hi\\""\nmsgstr "Скажи \\"привет\\""\n')
po.close()
t = read_po(po.name)
os.unlink(po.name)
check(t == {("d", "Hello"): "Привет", ("e", 'Say "hi"'): 'Скажи "привет"'}, f"read_po {t}")
# .po with a header of forms and a string of a number
po = tempfile.NamedTemporaryFile("w", suffix=".po", delete=False, encoding="utf-8")
po.write('msgid ""\nmsgstr ""\n"Plural-Forms: nplurals=3; plural=n%10==1 ? 0 : n<5 ? 1 : 2;\\n"\n\n'
         'msgctxt "c"\nmsgid "{n} min"\nmsgid_plural "{n} mins"\nmsgstr[0] "{n} минута"\nmsgstr[1] "{n} минуты"\nmsgstr[2] ""\n"{n} минут"\n\n'
         'msgctxt "c"\nmsgid "{n} s"\nmsgid_plural "{n} ss"\nmsgstr[0] ""\nmsgstr[1] ""\nmsgstr[2] ""\n')
po.close()
t = read_po(po.name)
os.unlink(po.name)
check(t.get(("c", "{n} min")) == ["{n} минута", "{n} минуты", "{n} минут"] and ("c", "{n} s") not in t, f"read_po of forms {t}")
check(Strings(t).forms() == (3, "n%10==1 ? 0 : n<5 ? 1 : 2"), f"forms {Strings(t).forms()}")
check('msgctxt "first"\nmsgid "Thanks."\nmsgstr ""' in s.pot(), "the template of translations")
# the game's constants in conditions: the bytes of the numbers; a name the game has not, refused
named = assemble_dialog('dialog k\nroles kid KID\n    choose kid\n        "x" if hp & LOW and hp > ONE -> k_end\n        "y" -> k_end\nlabel k_end\n    end\n',
                        Strings(), KINDS, PARAMS, constants={"LOW": 6, "ONE": 1})
plain = assemble_dialog('dialog k\nroles kid KID\n    choose kid\n        "x" if hp & 6 and hp > 1 -> k_end\n        "y" -> k_end\nlabel k_end\n    end\n',
                        Strings(), KINDS, PARAMS)
check(named.blob == plain.blob, "constants in a condition: not the bytes of the numbers")
try:
    assemble_dialog('dialog k\nroles kid KID\n    choose kid\n        "x" if hp & HIGH -> k_end\nlabel k_end\n    end\n', Strings(), KINDS, PARAMS,
                    constants={"LOW": 6})
    failed.append("a constant the game has not was not refused")
except DialogError:
    pass
# the letters a pack can print: its strings, a hole of a number as the digits and a minus, not its braces nor its name
from dgx_ge_pack import Pack  # noqa: E402
lp = Pack("L")
lp.add_anim("KID", "event go\nparam hp 3\nscript stand\n    hold\n")
lp.add_dialog('dialog t\nroles kid KID\n    say kid "{hp} life" "{hp} lives"\n    say kid "Да."\n    end\n')
check(lp.letters() == "".join(sorted(set("0123456789- lifesvДа."))), f"the letters of a pack {lp.letters()!r}")
# the game's fonts as requests of DGX's fonts: made at points (mono), DGX's as it is, the game's file as it is with its
# letters; the pack's letters for those that print its strings; paths from the file's directory; the table by name
with tempfile.TemporaryDirectory() as tmp:
    lp.add_font("text", points=12, mono=True)
    lp.add_font("hand", dgx="font0ss")
    lp.add_font("time", file=os.path.join(tmp, "fonts", "cga.c"), letters="0123456789:", texts=False)
    lp.add_font("text", points=12, mono=True)  # told again the same: one font
    os.makedirs(os.path.join(tmp, "assets"))
    lp.write_fonts(os.path.join(tmp, "assets", "l.fonts"), os.path.join(tmp, "assets", "l.letters"))
    told = open(os.path.join(tmp, "assets", "l.fonts")).read().splitlines()[1:]
    check(told == ["need text", "size 12pt", "mono 1", "text l.letters", "need hand", "dgx font0ss", "text l.letters", "need time",
                   "file ../fonts/cga.c", "letters 0123456789:"], f"the requests of the fonts {told}")
check("#define L_FONTS(X) X(TEXT, text) X(HAND, hand) X(TIME, time)" in lp.header("L"), "the fonts by name in the header")
for what, args in (("a name not of C", ("the text", {"points": 12})), ("made and kept at once", ("odd", {"points": 12, "dgx": "font0ss"})),
                   ("told twice differently", ("text", {"points": 14})), ("kept with a family", ("pen", {"dgx": "font0ss", "family": "X"}))):
    try:
        lp.add_font(args[0], **args[1])
        failed.append(f"a font {what} was not refused")
    except ValueError:
        pass
# fields of the game: an answer with one is a control of the kind 0xFFFE, its param the field's number; a field the game
# has not, or a control and a field at once, refused
FIELDS = {"name": 0, "motto": 1}
f = assemble_dialog(PAGE + '        "x" field motto -> a\n        "y" field name\n', Strings(), KINDS, PARAMS, fields=FIELDS)
answers = f.blob[f.blob.index(bytes([2, 0xFF, 2])) + 7:]  # CHOOSE game, two answers, no time, silence nowhere: then each answer
check(struct.unpack_from("<HB", answers, 4) == (0xFFFE, 1) and struct.unpack_from("<HB", answers, 4 + 9) == (0xFFFE, 0),
      f"answers with fields {answers[:16].hex()}")
for what, text in (("a field the game has not", PAGE + '        "x" field nope\n'),
                   ("a control and a field at once", PAGE + '        "x" control SWITCH sound field name\n'),
                   ("a field without its name", PAGE + '        "x" field\n')):
    try:
        assemble_dialog(text, Strings(), KINDS, PARAMS, fields=FIELDS)
        failed.append(f"{what} was not refused")
    except DialogError:
        pass
# Pack.add_field: its number and size in the header; what can be typed into it (a keyboard's labels, else its characters
# with shift; letters) and the caret among the letters of the pack; refused: a size past 2..255, a name twice, not a layout
with tempfile.TemporaryDirectory() as tmp:
    kb = os.path.join(tmp, "kb.json")
    with open(kb, "w") as out:
        out.write('{"format": "dgx-di-keyboard", "version": 1, "pages": [{"rows": [[{"char": "q", "upper": "Q"}, {"char": "ж"}, '
                  '{"char": " ", "label": "␣"}, {"action": "erase"}, {"page": 1, "label": "12"}]]}]}')
    fp = Pack("F")
    check(fp.add_field("name", 16, keyboard=kb) == 0 and fp.add_field("pin", 5, letters="0123456789") == 1, "the numbers of fields")
    head = fp.header("F")
    check("#define F_FIELD_NAME 0" in head and "#define F_FIELD_NAME_SIZE 16" in head and "#define F_FIELD_PIN_SIZE 5" in head and
          "#define F_FIELD_COUNT 2" in head, "the fields in the header")
    # what can be typed is not what the pack prints: only a font typed has it, by a file of its own beside the letters
    check(fp.letters() == "" and fp.typed_letters() == "".join(sorted(set("qQж␣12_0123456789"))), f"the letters of fields {fp.typed_letters()!r}")
    fp.add_font("menu", points=12, typed=True)
    fp.add_font("pen", dgx="font0ss")
    os.makedirs(os.path.join(tmp, "assets"))
    fp.write_fonts(os.path.join(tmp, "assets", "f.fonts"), os.path.join(tmp, "assets", "f.letters"))
    told = open(os.path.join(tmp, "assets", "f.fonts")).read().splitlines()[1:]
    check(told == ["need menu", "size 12pt", "text f.letters", "text f.typed", "need pen", "dgx font0ss", "text f.letters"], f"a font typed {told}")
    check(open(os.path.join(tmp, "assets", "f.typed")).read() == fp.typed_letters() + "\n", "the file of what can be typed")
    with open(os.path.join(tmp, "pad.json"), "w") as out:
        out.write('{"format": "dgx-di-pad"}')
    for what, args in (("of a byte", ("one", 1)), ("of 256 bytes", ("big", 256)), ("named twice", ("name", 8)), ("not named so C takes it", ("a b", 8))):
        try:
            fp.add_field(*args)
            failed.append(f"a field {what} was not refused")
        except ValueError:
            pass
    try:
        fp.add_field("odd", 8, keyboard=os.path.join(tmp, "pad.json"))
        failed.append("a field of a layout not a keyboard's was not refused")
    except ValueError:
        pass
print("test_dialog_rules.py: ok" if not failed else "test_dialog_rules.py: " + "\n".join(failed))
sys.exit(1 if failed else 0)
