"""
Dialogs of .dlg, the language of them up to 0.8, and expressions of pieces of tiles translated into Tcl, for dgx_ge_anim_tcl.py,
which is the program: a dialog becomes a class of its name (src/tcl/dgx_ge_actor.tcmd tells of its commands), its labels
the methods of the class. The strings and their context stay, so a .po made for the dialog stays right.

    python3 tools/dgx_ge_anim_tcl.py guard_post.dlg -o guard_post.tcl
    python3 tools/dgx_ge_anim_tcl.py game.json -o game.json         a document: the expressions of its sets of tiles

How the language goes over:

    roles guard GUARD "Guard" face G    enum role game guard;  cast guard GUARD -name "Guard" -face G
    game SETTINGS                       cast game SETTINGS
    pause                               pause, after the class
    label friend                        method Friend {} {...};  into the next label: goto it
    say! guard "a" "b" 2s               say guard "a" "b" -ms 2000 -important
    choose kid 8s -> silent             the answers, silence 8000 Silent, choose kid
        "a" if count(WINE) > 0 -> b     if {[role count kid WINE] > 0} {answer "a" B}
        "a" control SWITCH game_var.v   setting "a" SWITCH v
        "a" field name                  field "a" name
    tell guard calm                     role tell guard calm
    give kid WINE 1 to guard            role give kid WINE 1 guard
    end                                 the method ends

In a condition a name in capitals is taken for a constant of the pack ($BOARD_PAD), any other for a param of the one who
chooses ([role param kid hp]). What Tcl does otherwise has a comment "TODO: ..." before it and a line on stderr: an answer
with a control or a field that led on to a label (in Tcl it only changes), and a control of a param (in Tcl a setting
changes a variable of the game).

The language, a statement a line, '#' to the end of a line is a comment:

    dialog guard_post               its name: the context of its strings (msgctxt)
    roles guard GUARD "Guard", kid KID "Prince"   who takes part: a role, the kind (an animation of
                                    the pack) of the one who plays it (its params and pockets are what
                                    conditions read), the name it is shown by (a msgid; none: no
                                    name) and its portrait (face <picture>, a picture of the pack;
                                    none: no portrait). The role game is always there: the game itself
    game SETTINGS                   the kind of the game's actor, where the game gives one: its params are
                                    what the game's lines, conditions and controls name without game_var.
                                    (the game's own numbers are rather its variables, Pack.add_variable)
    style talk                      how its lines look from here on (a style of the pack, by name)
    pause                           the game stands while the dialog is open (a page of settings): its
                                    world does not go on; the dialog's own lines, times and controls do

    label start                     a place to go to; the dialog begins at its first statement
        say guard "Halt! Who goes there?"     a line: a msgid, the language chosen at packing
        say! guard "Read this."     an important line: shown whole (scrolled), never cut
        say game "Found!" 3s        a line that goes on by itself so long after it is seen whole
                                    (3s, 500ms); none: it waits for a button
        say game "{left} minute left" "{left} minutes left" 2s   a line of a number: {left}, a param of
                                    the one saying it, is shown as its number ({game_var.left}: a variable
                                    of the game; a line shows the one or the other); two strings: msgid and
                                    msgid_plural, the form the language gives that number (its .po).
                                    Up to four {names} in a line: a translation shows the same names,
                                    in any order (the form goes by the msgid's first)
        choose kid 10s -> silent    no answer in so long: on from that label (none: it waits)
        choose kid                  the answers of a role (the player's), one a line below,
            "A friend." -> friend   the msgid and where it leads;
            "Have a drink." if count(WINE) > 0 -> drink   shown only where the expression is not 0,
                                    of the params and pockets of the one playing the role, the game's
                                    variables (game_var.volume > 2) and its constants (Pack.add_constants:
                                    game_var.board & BOARD_PAD)
        choose game                 a page of settings: answers with controls
            "Sound" control SWITCH game_var.sound   a control (a kind: its first param is its value) of a
                                    variable of the game (or of a param of the one choosing: control
                                    SWITCH sound); activate, more, less go to it (the pack's events of
                                    those names); without -> the choice stays
            "Name" field name -> back      a field of the game (Pack.add_field): its text shown at the
                                    right of the line; activate edits it (typed, a keyboard on the
                                    display or of wires); with -> on from there when it is done
        tell guard calm             an event for the one playing a role (the pack's events)
        give kid WINE 1 to guard    so many of a kind from the pockets of one into the other's
        goto start                  on from a label
        end                         the dialog is over

A line of a choice is told by its indent: two spaces more than choose. A string is in double quotes; \\" and \\\\ inside.
"""

import re

from dgx_ge_anim import AnimError
from dgx_ge_anim_tcl import INF, Formula, Formulas, Translator, V
from dgx_ge_dialog import SHOWN, DialogError

ANSWER = r"\s*(?:if\s+(.+?))?\s*(?:control\s+(\w+)\s+((?:game_var\.)?\w+)|field\s+(\w+))?\s*(?:->\s*(\w+))?\s*"


def _string(text, where):
    """A string in double quotes at the start of text: (the string, the rest)."""
    m = re.match(r'\s*"((?:[^"\\]|\\.)*)"(.*)$', text)
    if not m:
        raise DialogError(f'{where}: a string in double quotes, please')
    return re.sub(r"\\(.)", r"\1", m.group(1)), m.group(2)


def _ms(text, where):
    """A time: 3s, 500ms; 1..65535 ms."""
    m = re.fullmatch(r"(\d+)(ms|s)", text.strip())
    if not m:
        raise DialogError(f"{where}: a time, 3s or 500ms")
    ms = int(m.group(1)) * (1000 if m.group(2) == "s" else 1)
    if not 1 <= ms <= 65535:
        raise DialogError(f"{where}: a time of 1 ms .. 65 s")
    return ms


class TalkFormula(Formula):
    """A condition of an answer: its names are of the one who chooses, translator.chooser."""

    def atom(self):
        tok, after = self.peek(), self.tokens[self.i + 1] if self.i + 1 < len(self.tokens) else None
        role = self.translator.chooser
        if tok == "count" and after == "(":
            self.take()
            kind = self.name_in_brackets()
            return self.asked(f"count({kind})", f"[role count {role} {kind}]", "int", 0, INF)
        if tok in ("its", "game") and after == ".":
            raise AnimError(f"{self.where}: {tok}.<name> in a dialog")
        if re.fullmatch(r"[A-Za-z_]\w*", tok or "") and tok not in ("music", "game_var") and after not in ("(", "[") and tok != tok.upper():
            self.take()
            return self.asked(tok, f"[role param {role} {tok}]", "int")
        return super().atom()


class CellFormula(Formula):
    """An expression of a piece of a tile: its names are the bits of the cell, translator.cell: {name: (word, first, bits)}."""

    def atom(self):
        tok = self.peek()
        after = self.tokens[self.i + 1] if self.i + 1 < len(self.tokens) else None
        if re.fullmatch(r"[A-Za-z_]\w*", tok or "") and after != "(":
            if tok not in self.translator.cell:
                raise AnimError(f"{self.where}: '{tok}' is no field of the cell")
            self.take()
            return ("text", V(f"${tok}", "atom", "int", 0, (1 << self.translator.cell[tok][2]) - 1))
        if tok in ("rnd", "count", "timer", "axis", "key", "fresh", "pressed", "in"):
            raise AnimError(f"{self.where}: {tok}(...) in an expression of a tile")
        return super().atom()


class Method:
    def __init__(self, name, comments=()):
        self.name, self.comments, self.lines = name, list(comments), []
        self.acts = False  # has it done more than ask: no page of settings may follow in it
        self.done = False  # what follows is never reached


class TalkTranslator(Translator):
    def __init__(self, text, source):
        super().__init__(text, None, source)
        self.chooser = None
        self.roles = ["game"]
        self.cast, self.pause = [], []  # their lines, with their comments
        self.game_kind = None

    def bare(self, line):
        """A line without its comment, and the comment, None none: # begins one outside a string."""
        m = re.match(r'((?:[^#"]|"(?:[^"\\]|\\.)*"?)*)(?:#(.*))?', line)
        return m[1].rstrip(), None if m[2] is None else m[2].strip()

    @staticmethod
    def quoted(text):
        """A text as a word of Tcl in quotes; a brace without its pair, which would break the file, as one that is no brace."""
        depth, pairs = [], set()
        for i, c in enumerate(text):
            if c == "{":
                depth.append(i)
            elif c == "}" and depth:
                pairs |= {depth.pop(), i}
        return '"' + "".join(f"\\{c}" if c in '\\"$[' or c in "{}" and i not in pairs else c for i, c in enumerate(text)) + '"'

    def role(self, name, where, game=True):
        if name not in self.roles or name == "game" and not game:
            raise AnimError(f"{where}: no role '{name}'")
        return name

    def string(self, text, where):
        try:
            return _string(text, where)
        except DialogError as e:
            raise AnimError(str(e)) from None

    def ms(self, text, where):
        try:
            return _ms(text, where)
        except DialogError as e:
            raise AnimError(str(e)) from None

    # --- the statements --------------------------------------------------------------------------------------------

    def statements(self):
        """Every statement of the text: (where, the comment lines before it, its word, the rest, the comment beside, its answers)."""
        out, choosing = [], None
        for number, raw in enumerate(self.text.splitlines(), 1):
            where = self.where = f"{self.source}:{number}"
            line, beside = self.bare(raw)
            if not line.strip():
                self.comments.append(beside)
                continue
            indent, body = len(line) - len(line.lstrip(" ")), line.strip()
            if choosing is not None and indent > choosing and body.startswith('"'):
                out[-1][5].append((where, self.flush(), body, beside))
                continue
            word, _, rest = body.partition(" ")
            choosing = indent if word == "choose" else None
            out.append((where, self.flush(), word, rest.strip(), beside, []))
        return out

    def header(self, statements):
        """What stands for the whole dialog, wherever it does; gives the rest."""
        rest = []
        for s in statements:
            where, comments, word, text, beside, _ = s
            if (word == "dialog") == (self.cls is not None):
                raise AnimError(f"{where}: dialog <name>, once" if self.cls else f"{where}: dialog <name> first")
            comments += self.beside(beside) if word in ("dialog", "roles", "game", "pause") else []
            if word == "dialog":
                if not re.fullmatch(r"\w+", text):
                    raise AnimError(f"{where}: dialog <name>, once, first")
                self.cls, self.title = text, comments
            elif word == "roles":
                self.cast += comments
                for part in (p.strip() for p in re.findall(r'(?:[^,"]|"(?:[^"\\]|\\.)*")+', text)):
                    m = re.fullmatch(r'(\w+)\s+(\w+)(\s+"(?:[^"\\]|\\.)*")?(?:\s+face\s+(\w+))?', part)
                    if not m or m[1] in self.roles:
                        raise AnimError(f'{where}: roles <role> <kind> ["<name>"] [face <picture>], ...: a new name, not game')
                    self.roles.append(m[1])
                    self.cast.append(f"cast {m[1]} {m[2]}" + (f" -name {self.quoted(self.string(m[3], where)[0])}" if m[3] else "")
                                     + (f" -face {m[4]}" if m[4] else ""))
            elif word == "game":
                if not re.fullmatch(r"\w+", text) or self.game_kind:
                    raise AnimError(f"{where}: game <kind>, once: a kind of the pack")
                self.game_kind = text
                self.cast += comments + [f"cast game {text}"]
            elif word == "pause":
                self.pause = comments + ["pause"]
            else:
                rest.append(s)
        if self.cls is None:
            raise AnimError(f"{self.source}: no dialog")
        return rest

    def label(self, name, where):
        if name not in self.names:
            raise AnimError(f"{where}: no label '{name}'")
        return self.names[name]

    def answer(self, one):
        """An answer of a choice as lines, whether it is always shown, whether it is a setting or a field."""
        where, comments, body, beside = one
        self.where = where
        msgid, rest = self.string(body, where)
        m = re.fullmatch(ANSWER, rest)
        if not m or not (m[2] or m[4] or m[5]):
            raise AnimError(f'{where}: "<msgid>" [if <expression>] [control <kind> <param> | field <name>] [-> <label>]: '
                            "a control, a field or a label at least")
        condition, kind, param, field, label = m.groups()
        for shown in re.findall(SHOWN, msgid):
            self.todo(f"{{{shown}}} was shown as it is written: an answer in Tcl shows no numbers", where)
        to = self.label(label, where) if label else None
        if label and (kind or field):
            self.todo(f"it led on to {label} once changed: in Tcl a setting and a field do not, an answer beside it does", where)
        if kind and not param.startswith("game_var."):
            of = self.game_kind if self.chooser == "game" else next((c.split()[2] for c in self.cast if c.startswith(f"cast {self.chooser} ")), None)
            self.todo(f"{param} was a param of {of or 'the one choosing'}: in Tcl a setting changes a variable of the game, {param} is to be one", where)
        text = self.quoted(msgid)
        line = (f"setting {text} {kind} {param.removeprefix('game_var.')}" if kind else f"field {text} {field}" if field else f"answer {text} {to}")
        if condition:
            line = f"if {{{Formulas(self, where).of(TalkFormula(condition, self, where).tree).text}}} {{{line}}}"
        return comments + self.flush_todos() + [line + self.after(beside or "")], not condition, bool(kind or field)

    def say(self, word, rest, where):
        m = re.fullmatch(r"(\w+)\s+(.+)", rest)
        if not m:
            raise AnimError(f'{where}: say <role> "<msgid>"')
        text, tail = self.string(m[2], where)
        line = f"say {self.role(m[1], where)} {self.quoted(text)}"
        if tail.strip().startswith('"'):
            text, tail = self.string(tail, where)
            line += f" {self.quoted(text)}"
        if tail.strip():
            line += f" -ms {self.ms(tail, where)}"
        return line + (" -important" if word == "say!" else "")

    def shaped(self, pattern, text, where, shape):
        m = re.fullmatch(pattern, text)
        if not m:
            raise AnimError(f"{where}: {shape}")
        return m.groups()

    def flow(self, statements):
        """The statements that go one after another, as methods."""
        labels = [(s[3], s[0]) for s in statements if s[2] == "label"]
        first = next((i for i, s in enumerate(statements) if s[2] == "label"), None)
        # a dialog that begins with a label begins with its method; a style before it too, when no other changes it
        whole = first is not None and all(s[2] == "style" for s in statements[:first]) and (
            not first or all(s[2] != "style" for s in statements[first:]))
        self.taken = {"start"}
        for i, (name, where) in enumerate(labels):
            if not re.fullmatch(r"\w+", name) or name in self.names:
                raise AnimError(f"{where}: bad or repeated label '{name}'")
            made = name[0].upper() + name[1:]
            self.names[name] = "start" if whole and not i else self.new_name(made + "_" if name == "start" else made if made[0].isalpha() else "L" + made)
        methods = [Method("start")]
        for where, comments, word, rest, beside, answers in statements:
            self.where, now, beside = where, methods[-1], beside or ""
            if word == "label":
                name = self.names[rest]
                if name == "start":
                    now.lines += comments + self.beside(beside)
                    continue
                if not now.done:
                    now.lines.append(f"goto {name}")
                methods.append(Method(name, comments + self.beside(beside)))
                continue
            if now.done:
                if word != "end":
                    self.note("never reached: left out", where)
                now.lines += comments
                continue
            if word == "choose":
                role, ms, silent = self.shaped(r"(\w+)(?:\s+(\S+)\s*->\s*(\w+))?", rest, where, "choose <role> [<time> -> <label>]")
                self.chooser = self.role(role, where)
                made = [self.answer(a) for a in answers]
                if now.acts and any(page for _, _, page in made):
                    # the method of a page of settings is run again as one changes: it asks and answers, nothing more
                    methods.append(Method(self.new_name("Page")))
                    now.lines.append(f"goto {methods[-1].name}")
                    now = methods[-1]
                now.lines += comments + [line for lines, _, _ in made for line in lines]
                now.lines += [f"silence {self.ms(ms, where)} {self.label(silent, where)}"] if ms else []
                now.lines.append(f"choose {role}" + self.after(beside))
                now.acts, now.done = True, any(always for _, always, _ in made)
                continue
            if word == "end":
                now.lines += comments + self.beside(beside)
                now.done = True
                continue
            now.acts = now.acts or word != "style"
            if word == "style":
                line = f"style {self.shaped(r'(\w+)', rest, where, 'style <name>')[0]}"
            elif word in ("say", "say!"):
                line = self.say(word, rest, where)
            elif word == "tell":
                role, event = self.shaped(r"(\w+)\s+(\w+)", rest, where, "tell <role> <event>")
                line = f"role tell {self.role(role, where, False)} {self.event(event)}"
            elif word == "give":
                one, kind, n, other = self.shaped(r"(\w+)\s+(\w+)\s+(\d+)\s+to\s+(\w+)", rest, where, "give <role> <kind> <count> to <role>")
                line = f"role give {self.role(one, where, False)} {kind} {int(n)} {self.role(other, where, False)}"
            elif word == "goto":
                line = f"goto {self.label(self.shaped(r'(\w+)', rest, where, 'goto <label>')[0], where)}"
                now.done = True
            else:
                raise AnimError(f"{where}: no such statement '{word}'")
            now.lines += comments + [line + self.after(beside)]
        return methods

    def written(self, methods):
        while self.title and not self.title[-1]:
            self.title.pop()
        out = [f"# {self.cls}: translated from {self.source} by tools/dgx_ge_anim_tcl.py", ""] + self.title + [""]
        out += self.wrapped(["enum", "role"] + self.roles) + (self.wrapped(["enum", "event"] + self.events) if self.events else [])
        out += ["", f"oo::class create {self.cls} {{"]
        for m in methods:
            head = f"method {m.name} {{}} {{"
            body = [*m.comments, *([head] + [f"    {line}" if line else "" for line in m.lines] + ["}"] if m.lines else [head + "}"]), ""]
            out += [f"    {line}" if line else "" for line in body]
        while not out[-1]:
            out.pop()
        out += ["}", ""] + self.cast + [""] + self.pause + [""] + self.flush()
        text = re.sub(r"\{\n\n+", "{\n", "\n".join(line.rstrip() for line in out))
        return re.sub(r"\n{3,}", "\n\n", text).strip("\n") + "\n"

    def translated(self):
        try:
            statements = self.header(self.statements())
            last, self.comments = self.comments, []
            methods = self.flow(statements)
            self.comments = last
            return self.written(methods)
        except AnimError:
            raise
        except Exception as e:
            raise RuntimeError(f"{self.where}: an error of the translator, not of the text: {type(e).__name__}: {e}") from e


def translate_dialog(text, source):
    """The text of a dialog in Tcl, and what a person must know of it, a line each; source: its file, for both."""
    t = TalkTranslator(text, source)
    return t.translated(), t.notes


def translate_tile_expr(text, fields, where, notes=None):
    """
    An expression of a piece of a tile in Tcl. fields: those of its set, {name: (word, first bit, bits)}; where: what its
    errors begin with; notes: a list that what a person must know of it is added to.
    """
    from dgx_ge_tcl import CELL_BITS, _names_read, _runs

    t = Translator(text, None, where)
    t.cell = {"mod": ("mod", 0, 8), "variant": ("variant", 0, 32), **fields}
    made = Formulas(t, where).of(CellFormula(text, t, where).tree).text
    words = {"mod": 0, "variant": 1}
    numbered = {n: (words[word], first, bits) for n, (word, first, bits) in t.cell.items()}
    read = _names_read(made, numbered, where)
    count = sum(bits for _, _, bits in _runs(read, numbered))
    if count > CELL_BITS:
        wide = max(read, key=lambda n: numbered[n][2])
        t.note(f"'{text}' reads {count} bits of its cell, {CELL_BITS} at most in Tcl: name the bits of {wide} it is about as a field", where)
    if notes is not None:
        notes += [n for n in t.notes if n not in notes]
    return made


def translate_tiles(doc, source):
    """The expressions of the sets of tiles of a document (its JSON read), in their places; gives what a person must know."""
    notes = []
    for ts in doc.get("tilesets", []):
        fields = {n: tuple(f) for n, f in ts.get("fields", {}).items()}
        for tile in ts.get("tiles", []):
            where = f"{source}: tileset {ts['name']}: tile {tile['name']}"

            def made(value):
                old = isinstance(value, str) and "$" not in value and value.strip()
                return translate_tile_expr(value, fields, where, notes) if old else value

            for one in tile.get("pieces", []) + (tile.get("bodies") or []) + ([tile["opening"]] if tile.get("opening") else []):
                for key in ("dx", "dy", "w", "h", "when", "pick", "color"):
                    if isinstance(one.get(key), list):
                        one[key] = [one[key][0], made(one[key][1])]
                    elif key in one:
                        one[key] = made(one[key])
    return notes
