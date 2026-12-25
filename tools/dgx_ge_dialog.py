"""
The strings of the dialogs of a pack (Strings): by their context, in the language of the pack, translated by a .po of
gettext (read_po), with the forms its language has of a number; a template of translations of them. The dialogs
themselves are scripts in Tcl (dgx_ge_talk.py).
"""

import re
import struct
import unicodedata

TALK_NUMBERS = 4  # so many numbers a line shows at most (dgx_ge_dialog.h)
UI_EVENTS = ("activate", "more", "less")  # the events of the interface a control is told
SHOWN = r"\{((?:game_var\.)?\w+)\}"  # a number a line shows: {name}, a param of the one saying it; {game_var.name}, a variable of the game


class DialogError(Exception):
    pass


def _numbers_by_name(order, where):
    """
    What a translation of a line of numbers is stored as: its {names} must be those of the line (order: its msgid's);
    in the line's order it stays as it is (the engine shows the next number at each {name}), else each {name} becomes
    {i}, its place in that order (the engine shows that number), so a language may put them in its own order.
    """
    def shape(text):
        shown = re.findall(SHOWN, text)
        for name in shown:
            if name not in order:
                raise DialogError(f"{where}: '{text}' shows {{{name}}}, a number the line has not")
        if all(name == order[min(k, len(order) - 1)] for k, name in enumerate(shown)):
            return text
        return re.sub(SHOWN, lambda m: "{%d}" % order.index(m.group(1)), text)
    return shape


def plural_table(count, text):
    """
    A rule of forms (Plural-Forms of a .po: C, of n) worked out: the table of a blob of strings and the warnings of it. The
    rules of languages go round by 100; one that does not (French has a form for whole millions) is told of.
    """
    from dgx_ge_tcl import run_tcl
    where = f"Plural-Forms: plural={text}"
    wrong = re.sub(r"\bn\b|\b\d+\b|[\s()%!=<>&|?:+*/-]", "", text)
    if wrong:
        raise ValueError(f"{where}: a rule of n and numbers, not of {re.search(r'[A-Za-z_]+|.', wrong)[0]}")
    far = list(range(200, 10000)) + [k * 10 ** e + more for e in range(4, 10) for k in (1, 2) for more in (0, 1)]
    # a rest below 0 is below 0 in C, not in Tcl: of -1 it is -1
    rules = [(re.sub(r"\bn\b", "$n", text), list(range(200)) + far), (re.sub(r"\bn\b", "$n", re.sub(r"\bn\s*%\s*\d+", "n", text)), [-1])]
    try:
        said = run_tcl("".join(f"foreach n {{{' '.join(map(str, numbers))}}} {{puts [expr {{{rule}}}]}}\n" for rule, numbers in rules), "Plural-Forms").split()
    except ValueError as e:
        raise ValueError(f"{where}: {re.sub(r'^Plural-Forms:[0-9]+: ', '', str(e))}") from None
    forms = [int(f) for f in said]
    bad = next((i for i, f in enumerate(forms) if not 0 <= f < count), None)
    if bad is not None:
        raise ValueError(f"{where}: {(list(range(200)) + far + [-1])[bad]} is given form {forms[bad]}, the forms are 0..{count - 1}")
    table = bytes(forms[:200] + forms[-1:])
    other = [n for n, f in zip(far, forms[200:]) if f != table[100 + n % 100]]
    return table, [f"{where}: {other[0]}, and maybe others past 199, is shown in the form of {100 + other[0] % 100}: "
                   "a number past 199 goes by its last two digits"] if other else []


class Strings:
    """
    The strings of a pack in one language: msgid in a context (the name of a
    dialog) to a number. A translation (gettext .po: msgctxt, msgid, msgstr)
    gives what it becomes; none, it stays as it is. Equal strings are kept
    once. A string of a number (msgid, msgid_plural) is as many strings in a
    row as the language has forms (its .po header: Plural-Forms; none: two,
    plural=n != 1), and the rule of the language which of them a number takes
    goes with them. The blob ("DGSS", little-endian): "DGSS", version u16,
    count u16, the offset of the rule u32 (0: none, n != 1), then offsets u32
    of each string from the start of the blob, then the strings, UTF-8, each
    ending in 0, then the rule: 201 bytes, the form of each number 0..199 (a larger
    one goes by 100 + n % 100) and the form of every number below 0.
    """

    MAGIC = 0x53534744  # "DGSS"
    VERSION = 3

    def __init__(self, translations=None):
        self.translations = translations or {}  # (context, msgid) -> msgstr, or the list of its forms; ("", "") the header
        self.texts = []   # the strings, in the language
        self.index = {}   # string -> its number
        self.ruled = {}   # a rule of forms (how many, its text) -> its table and the warnings of it
        self.used = []    # (context, msgid, msgid_plural or None) in the order met: the template of translations

    def id(self, context, msgid, shape=None):
        """A string: its number. shape: what the language's text is stored as (a line of numbers: by their names)."""
        if (context, msgid, None) not in self.used:
            self.used.append((context, msgid, None))
        text = self.translations.get((context, msgid)) or msgid
        if isinstance(text, list):
            raise ValueError(f"{context}: '{msgid}' is translated as a string of a number (msgid_plural)")
        # a line of no numbers shows its {names} as they are written: a translation may not show one the line has not
        unknown = shape is None and next((n for n in re.findall(SHOWN, text) if n not in re.findall(SHOWN, msgid)), None)
        if unknown:
            raise DialogError(f"{context}: '{text}' shows {{{unknown}}}, a number the line '{msgid}' has not")
        text = shape(text) if shape else text
        if text not in self.index:
            self.index[text] = len(self.texts)
            self.texts.append(text)
        return self.index[text]

    def forms(self):
        """How many forms a string of a number has in the language, and the rule which one n takes (C, as in .po)."""
        header = self.translations.get(("", ""), "")
        m = re.search(r"Plural-Forms:\s*nplurals\s*=\s*(\d+)\s*;\s*plural\s*=\s*([^;\n]+)", header)
        return (int(m.group(1)), m.group(2).strip()) if m else (2, "n != 1")

    def id_plural(self, context, msgid, plural, shape=None):
        """A string of a number: the number of its first form and how many there are (in a row); shape as id's."""
        if (context, msgid, plural) not in self.used:
            self.used.append((context, msgid, plural))
        count, _ = self.forms()
        text = self.translations.get((context, msgid))
        if not isinstance(text, list) or not any(text):
            text = [msgid] + [plural] * (count - 1)  # not translated: the first form for one, the other for the rest
        if len(text) != count:
            raise ValueError(f"{context}: '{msgid}' has {len(text)} forms, the language {count}")
        text = [shape(t) for t in text] if shape else text
        first = len(self.texts)
        for t in text:
            self.texts.append(t)
            self.index.setdefault(t, len(self.texts) - 1)
        return first, count

    def characters(self):
        """Every character the strings use: for the font (font2c -f)."""
        return "".join(sorted(set("".join(self.texts))))

    def rule(self):
        """The rule of forms as a table (see the blob), None for n != 1."""
        return self._ruled()[0]

    def warnings(self):
        """What a person is told of the rule: a number the table gives another form than the rule does."""
        return self._ruled()[1]

    def _ruled(self):
        count, text = self.forms()
        if (count, text) not in self.ruled:
            self.ruled[count, text] = (None, []) if re.fullmatch(r"\(?\s*n\s*!=\s*1\s*\)?", text) else plural_table(count, text)
        return self.ruled[count, text]

    def blob(self):
        data = [t.encode("utf-8") + b"\0" for t in self.texts]
        at, offsets = 12 + 4 * len(data), []
        for d in data:
            offsets.append(at)
            at += len(d)
        rule = self.rule()
        out = struct.pack("<IHHI", self.MAGIC, self.VERSION, len(data), at if rule else 0)
        return out + b"".join(struct.pack("<I", o) for o in offsets) + b"".join(data) + (rule or b"")

    def pot(self):
        """The template of translations: every msgid in its context, msgstr empty (msgid_plural: msgstr[0], [1])."""
        def q(s):
            return '"' + s.replace("\\", "\\\\").replace('"', '\\"') + '"'
        # the header: the text is UTF-8 (msginit and the editors of translations take the charset from it)
        out = 'msgid ""\nmsgstr ""\n"Content-Type: text/plain; charset=UTF-8\\n"\n\n'
        for c, m, plural in self.used:
            if plural is None:
                out += f"msgctxt {q(c)}\nmsgid {q(m)}\nmsgstr \"\"\n\n"
            else:
                out += f"msgctxt {q(c)}\nmsgid {q(m)}\nmsgid_plural {q(plural)}\nmsgstr[0] \"\"\nmsgstr[1] \"\"\n\n"
        return out


def read_po(path):
    """
    A gettext .po file: {(msgctxt, msgid): msgstr} of the entries translated; a string of a number (msgid_plural):
    the list of its forms (msgstr[0], [1], ...); the header (msgid ""): under ("", ""). Its text in NFC (a letter and
    its accent as one character, as fonts have them), a BOM at its start skipped.
    """
    entries, entry, field = {}, {}, None

    def unq(s):
        return re.sub(r"\\(.)", lambda m: {"n": "\n", "t": "\t"}.get(m.group(1), m.group(1)), s.strip()[1:-1])

    def done():
        if "msgid" not in entry:
            return
        key = (entry.get("msgctxt", ""), entry["msgid"])
        forms = sorted((int(k[7:-1]), v) for k, v in entry.items() if k.startswith("msgstr["))
        if forms and any(v for _, v in forms):
            entries[key] = [v for _, v in forms]
        elif entry.get("msgstr") and (entry["msgid"] or "msgctxt" not in entry):
            entries[key] = entry["msgstr"]

    with open(path, encoding="utf-8-sig") as f:
        lines = unicodedata.normalize("NFC", f.read()).split("\n")
    for raw in lines:
        line = raw.strip()
        if not line or line.startswith("#"):
            if not line and entry:
                done()
                entry, field = {}, None
            continue
        m = re.match(r"(msgctxt|msgid_plural|msgid|msgstr\[\d+\]|msgstr)\s+(\".*\")$", line)
        if m:
            if m.group(1) == "msgctxt" or (m.group(1) == "msgid" and "msgctxt" not in entry and entry):
                if entry and ("msgstr" in entry or any(k.startswith("msgstr[") for k in entry)):
                    done()
                    entry = {}
            field = m.group(1)
            entry[field] = unq(m.group(2))
        elif line.startswith('"') and field:
            entry[field] += unq(line)
    done()
    return entries
