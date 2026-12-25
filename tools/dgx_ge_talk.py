"""
Dialogs in Tcl for the packer of DGX-GE (Pack.add_dialogs of dgx_ge_pack.py): a dialog is a class of the module of the
scripts (dgx_ge_tcl.py), and gets a blob of its own, DGDL 8 (include/dgx_ge_dialog.h): who takes part, what each phrase
of its scripts is among the strings of the pack and which numbers it shows, and the class itself as a kind, DGAN 14. The
commands of dialogs are described in src/tcl/dgx_ge_actor.tcmd.
"""

import re
import struct
import unicodedata

from dgx_ge_dialog import SHOWN, TALK_NUMBERS, UI_EVENTS, DialogError, _numbers_by_name
from dgx_ge_tcl import _declarations, kind_blob, names_of, scripts_of

MAGIC = 0x4C444744  # "DGDL"
VERSION = 8
PAUSE = 1  # the flags of a dialog (DGX_GE_DIALOG_PAUSE): the game stands while it is open
GAME_KIND = 2  # (DGX_GE_DIALOG_GAME_KIND): what the role game says has the params of the actor of the game, not the dialog's own variables
ROLES_MAX = 8
NONE = 0xFFFF  # no string, no picture, no text for many
NO_NUMBER = 0xFF


def _classes(dialog, module):
    """A dialog and the classes it is made of, the nearest first."""
    found = []
    while dialog in module.procs.classes:
        found.append(dialog)
        dialog = module.procs.classes[dialog].base
    return found


def styles_in(texts):
    """The styles that scripts name, in order: the pack numbers them, as they come."""
    return list(dict.fromkeys(n for text in texts for n in re.findall(r"(?:^|[;{])[ \t]*style[ \t]+(\w+)", text, flags=re.M)))


def misplaced(kinds, dialogs, module):
    """An error for a line of a dialog where there is none: in the class of an actor, in a procedure, after another class."""
    speaking = {cls for dialog in dialogs for cls in _classes(dialog, module)}
    acting = {cls for kind in kinds for cls in _classes(kind, module)} - speaking
    for cls, text, where in module.phrases:
        if not cls:
            raise ValueError(f"{where}: '{text}' is said in a procedure: a line of a dialog stands in a method of its class")
        if cls in acting:
            raise ValueError(f"{where}: '{text}' is said by {cls}, an actor: only a dialog has lines (Pack.add_dialogs)")
    for cls in acting | (speaking - set(dialogs)):
        for word, _, where in _declarations(cls, module):
            if word in ("cast", "pause"):
                raise ValueError(f"{where}: {word}: this line stands after the class of a dialog, and {cls} is none"
                                 + ("" if cls in acting else ": a class does not take it over from its superclass"))


class _Talk:
    """What a blob of a dialog is made of."""

    def __init__(self, dialog, module, pack, made):
        self.dialog, self.module, self.pack, self.made = dialog, module, pack, made
        self.file = module.homes[dialog]
        self.classes = set(_classes(dialog, module))
        self.roles = names_of(dialog, module, "role")
        if self.roles[:1] != ["game"]:
            raise ValueError(f"{self.file}: the file of a dialog begins with who takes part: enum role game ?role ...?")
        if len(self.roles) > ROLES_MAX + 1:
            raise ValueError(f"{self.file}: {len(self.roles) - 1} roles, {ROLES_MAX} at most besides game")
        numbers = {n: i for i, (n, _) in enumerate(pack.blobs)}
        self.kinds = {numbers[name]: (name, params) for name, _, _, params in pack.anims}
        self.variables = [n for n, _ in pack.variables]
        self.flags, self.cast, self.settings = 0, {}, False
        self.numbers, self.texts = [], {}  # the rows of numbers, each once; (phrase, the text for many) -> string, forms, its rows

    def lines(self):
        """The lines after the class: cast and pause."""
        images = {im[0]: i for i, im in enumerate(self.pack.images)}
        for word, words, where in _declarations(self.dialog, self.module):
            if word == "pause":
                self.flags |= PAUSE
            elif word != "cast":
                raise ValueError(f"{where}: {word}: a line of an actor's kind, not of a dialog, which has cast and pause")
            else:
                role, options = int(words[0]), dict(zip(words[2::2], words[3::2]))
                name = self.roles[role]
                if role in self.cast:
                    raise ValueError(f"{where}: cast {name} is given already")
                allowed = {"-name", "-face"} if role else set()
                if len(words) != 2 + 2 * len(options) or set(options) - allowed:
                    raise ValueError(f"{where}: should be cast role kind" + (" ?-name text? ?-face picture?" if role else ": the game has no name and no face"))
                if int(words[1]) not in self.kinds:
                    raise ValueError(f"{where}: cast {name}: one kind of actors, not any")
                if options.get("-face", "none") != "none" and options["-face"] not in images:
                    raise ValueError(f"{where}: cast {name}: no picture {options['-face']} in the pack")
                self.cast[role] = (int(words[1]), self.string(self.dialog, options["-name"], None, None, where) if options.get("-name") else NONE,
                                   images.get(options.get("-face"), NONE))
        missing = [self.roles[r] for r in range(1, len(self.roles)) if r not in self.cast]
        if missing:
            raise ValueError(f"{self.file}: no line cast {missing[0]} <kind> after the class {self.dialog}: of what kind the one who plays it is")
        if 0 in self.cast:
            self.flags |= GAME_KIND

    def string(self, context, text, more, shape, where):
        """The number of a string of the pack; of a text for one and for many, (the first of its forms, how many there are)."""
        text, more = (unicodedata.normalize("NFC", t) if t is not None else None for t in (text, more))
        try:
            if more is None:
                return self.pack.strings.id(context, text, shape)
            if (context, text, more) not in self.made:  # its forms are added anew each time it is asked
                self.made[context, text, more] = self.pack.strings.id_plural(context, text, more, shape)
            return self.made[context, text, more]
        except (DialogError, ValueError) as e:
            raise ValueError(f"{where}: {e}") from None

    def params(self, role):
        """The names of the numbers a role shows in its lines, and whose they are, for an error."""
        if role in self.cast:
            kind, params = self.kinds[self.cast[role][0]]
            return params, f"{self.roles[role]}, a {kind}"
        return [n for n, _ in self.module.procs.classes[self.dialog].variables], f"the dialog {self.dialog}"

    def number(self, name, role, where):
        """The row of a number of a line: which variable of the game it is, or which param of each role. role: None, known as the line is said."""
        if name.startswith("game_var."):
            if name[9:] not in self.variables:
                raise ValueError(f"{where}: {{{name}}}: no such variable of the game (Pack.add_variable)")
            row = [self.variables.index(name[9:])] + [NO_NUMBER] * len(self.roles)
        else:
            owns = [self.params(r)[0] for r in range(len(self.roles))]
            row = [NO_NUMBER] + [own.index(name) if name in own else NO_NUMBER for own in owns]
            if all(n == NO_NUMBER for n in (row[1:] if role is None else row[1 + role:2 + role])):
                raise ValueError(f"{where}: {{{name}}}: no such param of {'any role' if role is None else self.params(role)[1]}")
        if row not in self.numbers:
            self.numbers.append(row)
        if len(self.numbers) > 255:
            raise ValueError(f"{where}: 255 different numbers in the lines of a dialog at most")
        return self.numbers.index(row)

    def line(self, context, key, text, more, role, where):
        """A line said: its strings and the numbers it shows."""
        order = re.findall(SHOWN, text)
        both = order + (re.findall(SHOWN, more) if more is not None else [])
        if len({n.startswith("game_var.") for n in both}) > 1:
            raise ValueError(f"{where}: a line shows params of the one who says it or variables of the game, not both")
        if len(order) > TALK_NUMBERS:
            raise ValueError(f"{where}: a line shows {TALK_NUMBERS} numbers at most")
        if more is not None:
            if not both:
                raise ValueError(f"{where}: a text for one and a text for many, and no number in them: {{name}}")
            if len(order) > 1 and both != 2 * order:
                raise ValueError(f"{where}: the texts for one and for many show the same numbers in the same order")
            if len(order) < 2 and len(set(both)) > 1:
                raise ValueError(f"{where}: the texts for one and for many show the same number")
        order = order or both[:1]
        rows = [self.number(n, role, where) for n in order]
        string = self.string(context, text, more, _numbers_by_name(order, where) if order else None, where)
        self.texts[key] = (*(string if more is not None else (string, 1)), rows)

    def phrases(self):
        """What the calls that have a text say of it: each is a string, with its numbers."""
        for cls, command, where, texts, words in self.module.calls:
            if cls not in self.classes:
                continue
            text, more = (self.module.phrases[n][1] if n >= 0 else None for n in (texts["text"], texts.get("more", -1)))
            if text is None:
                raise ValueError(f"{where}: {command}: a text, please, not an empty one")
            if not 1 <= int(words.get("ms", 1)) <= 65535:
                raise ValueError(f"{where}: {command}: -ms {words['ms']}: 1..65535")
            key = (texts["text"], texts["more"] if more is not None else NONE)
            if command == "say":
                self.line(cls, key, text, more, int(words["r"]) if "r" in words else None, where)
                continue
            shown = re.search(SHOWN, text)
            if shown:
                raise ValueError(f"{where}: {command}: {shown[0]}: only a line said shows numbers")
            if command == "setting":
                self.settings = True
                if "k" in words and int(words["k"]) not in self.kinds:
                    raise ValueError(f"{where}: setting: one kind of actors, not any")
            self.texts[key] = (self.string(cls, text, None, None, where), 1, [])

    def blob(self, talks, points):
        scripts = [n for n, _ in scripts_of(self.dialog, self.module)]
        if "start" not in scripts:
            raise ValueError(f"{self.file}: no method start in {self.dialog}: a dialog begins with it")
        events = self.pack.events
        if self.settings:  # what a page of settings tells its controls
            events += [e for e in UI_EVENTS if e not in events]
            if max(map(events.index, UI_EVENTS)) > 254:
                raise ValueError(f"{self.file}: 255 events of the pack at most")
        ui = bytes(map(events.index, UI_EVENTS)) if self.settings else b"\xff" * 3
        roles = [self.cast[r] for r in range(1, len(self.roles))]
        body = b"".join(struct.pack("<H", role[part]) for part in range(3) for role in roles)
        for (phrase, more), (string, forms, rows) in sorted(self.texts.items()):
            body += struct.pack("<HHHBB", phrase, more, string, forms, len(rows)) + bytes(rows)
        body += b"".join(bytes(row) for row in self.numbers)
        body += bytes(-len(body) % 4)
        kind = kind_blob(self.dialog, self.module, events, talks, points)
        return struct.pack("<IHBBHH3sBII", MAGIC, VERSION, len(roles), self.flags, len(self.texts), len(self.numbers), ui, scripts.index("start"),
                           24 + len(body), len(kind)) + body + kind


def talk_blob(dialog, module, pack, talks, points, made):
    """
    The blob of a dialog: the class of its name in the module, among the kinds, pictures, variables and events of the pack
    as they are now; its strings are added to those of the pack. talks, points: as kind_blob takes them. made: a dict kept
    for the pack: the forms of its strings of numbers that are there already. Also the names of its roles but game.
    """
    talk = _Talk(dialog, module, pack, made)
    talk.lines()
    talk.phrases()
    return talk.blob(talks, points), talk.roles[1:]
