"""
The strings of a pack: by context, translated or as they are, the forms of a number and their rule; .po in, .pot out; the
letters a pack prints, the requests of its fonts, its text fields.
"""
import os
import re
import struct
import sys
import tempfile
from concurrent.futures import ThreadPoolExecutor

sys.path.insert(0, os.path.join(os.path.dirname(__file__), "..", "..", "tools"))
from dgx_ge_anim import Expr  # noqa: E402
from dgx_ge_dialog import DialogError, Strings, _numbers_by_name, read_po  # noqa: E402
from dgx_ge_pack import Pack  # noqa: E402
from dgx_ge_tcl import run_tcl  # noqa: E402

failed = []


def check(ok, what):
    if not ok:
        failed.append(what)


class Rule(Expr):
    """A rule of forms, of n, as C works it out."""

    def atom(self):
        tok = self.take()
        if tok == "(":
            node = self.choice()
            self.take(")")
            return node
        return ("n",) if tok == "n" else ("number", float(tok))


def of_rule(node, n):
    if node[0] == "op":
        return Expr._calc(node[1], [of_rule(a, n) for a in node[2]])
    return n if node[0] == "n" else node[1]


# strings: one msgid in two contexts, one translated; equal strings once
s = Strings({("first", "Thanks."): "Спасибо."})
got = [s.id(*of) for of in (("first", "Thanks."), ("first", "a # b"), ("first", "Thanks."), ("second", "Thanks."), ("second", "Спасибо."))]
check(got == [0, 1, 0, 2, 0], f"the numbers of strings {got}")
check(s.texts == ["Спасибо.", "a # b", "Thanks."], f"strings {s.texts}")
check(s.used == [("first", "Thanks.", None), ("first", "a # b", None), ("second", "Thanks.", None), ("second", "Спасибо.", None)], f"used {s.used}")
check(set("Спасибо") <= set(s.characters()), "the characters of the language for the font")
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
check([ru.id_plural("t", "{hp} life", "{hp} lives"), ru.id_plural("t", "{hp} apple", "{hp} apples")] == [(0, 3), (3, 3)], "strings of a number, three forms each")
check(ru.texts == ["{hp} жизнь", "{hp} жизни", "{hp} жизней", "{hp} apple", "{hp} apples", "{hp} apples"], f"forms {ru.texts}")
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
    tree = Rule(words, False, language).tree
    wrong = [n for n in range(-5, 1001) if formed(table, n) != of_rule(tree, n)]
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
# a line of several numbers translated: the same names in the line's order stay as they are; in another order each
# {name} is stored as {i}, its place in the msgid's order (the engine shows that number), its forms too; a name the
# line has not, refused (a line of one number too)
SOUND, LOUD = "Sound {sound}, volume {volume}.", "{volume} loud"


def lines_of(translations):
    """The two lines said, as a dialog says them: their strings."""
    strings = Strings(translations)
    strings.id("p", SOUND, _numbers_by_name(["sound", "volume"], "p"))
    strings.id_plural("p", LOUD, "{volume} louder", _numbers_by_name(["volume"], "p"))
    return strings.texts


got = lines_of({("", ""): "Plural-Forms: nplurals=3; plural=n%10==1 ? 0 : n<5 ? 1 : 2;\n", ("p", SOUND): "Громкость {volume}, звук {sound}.",
                ("p", LOUD): ["{volume} громко", "{volume} громче", "{volume} громче всех"]})
check(got == ["Громкость {1}, звук {0}.", "{volume} громко", "{volume} громче", "{volume} громче всех"], f"numbers by name {got}")
got = lines_of({("p", SOUND): "Звук {sound}, громкость {volume}."})
check(got[0] == "Звук {sound}, громкость {volume}.", f"numbers in order {got}")
for name, translation in (("a number the line has not", {("p", SOUND): "Звук {sound}, громкость {volum}."}),
                          ("a number of one the line has not", {("p", LOUD): ["{volum} громко", "{volume} громче"]})):
    try:
        lines_of(translation)
        failed.append(f"{name} was not refused")
    except DialogError:
        pass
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
# the letters a pack can print: its strings, a hole of a number as the digits and a minus, not its braces nor its name
lp = Pack("L")
lp.strings.id_plural("t", "{hp} life", "{hp} lives")
lp.strings.id("t", "Да.")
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
print("test_strings_rules.py: ok" if not failed else "test_strings_rules.py: " + "\n".join(failed))
sys.exit(1 if failed else 0)
