"""
The translator of animations of DGX-GE from their language (.anim, tools/dgx_ge_anim.py) into Tcl of DGX: a kind
becomes a class of owners, its scripts the exported methods of the class, its labels unexported ones, its params the
variables of the class, its rules declarations beside the class. The commands the methods call are described in
src/tcl/dgx_ge_actor.tcmd (and dgx_ge_music.tcmd, dgx_ge_timer.tcmd).

    python3 tools/dgx_ge_anim_tcl.py kid.anim -o kid.tcl [--class kid] [--names names.tcmd]

The text is taken as the assembler takes it; what the assembler refuses is not looked for here, so a text is assembled
first (or comes from a pack that assembles). --names writes the names of the pack the text uses (pictures, masks,
points, kinds, musics, dialogs, timers, constants of the game, variables of the game), each with a number made up, as
a description file: what dgx_tclc needs to check the translation alone; the packer writes the true one.

How the language goes over:

    event hit, jump              enum event hit jump  (with every event the text sends, declared or not)
    game distance sees           enum game distance sees;  game.sees: [game sees]
    define g 3 * tick            const g [expr {3 * $tick}];  a division in floats, as anim counts
    table chance 75 100          const chance {75 100};  chance[i]: [lindex $chance $i]
    param hp 3                   variable hp, and constructor {} {set hp 3}
    pockets 6, stack 10          pockets 6, stack 10
    script stand / label tick    method stand {} {...} / method tick {} {...} with unexport tick
    (the end of a block)         tailcall my <the next block>: running on, as anim does, no transition
    goto L, goto L if c          goto L, if {c} {goto L}
    frame P 83ms at 2, -1        frame P 83 -at {2 -1};  frame (E) T: frame [expr {E}] T
    set p e, add p e             set p ..., incr p ...  (rounded, as anim rounds into a param)
    set game_var.v e             set ::game(v) ...
    path x: E1, y: E2            path <m>_x<k> <m>_y<k> and two methods of t
    hit 2 on 1 damage 3          hit 2 -damage 3 1  (a line each; those of one step go together)
    contact 1 below on e off f   contact watch 1 below -on e -off f;  contact 1 off: contact unwatch 1
    draw, stow, count(K)         pocket draw, pocket stow, [pocket count K]
    keep                         world keep
    tell cell c, e, v            cell tell c e v;  press, clear: cell press, cell clear
    appear K, e, x, y, left with p = v      appear K e x y -left -with [list p v]
    sense K within r where C into d, dx, p = its.q
                                 sense where K r <m>_where<k> <m>_into<k>, a method of the condition and one of
                                 (d dx dy) that writes the params and, found, the copies
    steer wander s, f, w angle p set p [steer wander s f w $p]
    music theme 500ms            music play theme -fade 500;  music volume 30% 500ms: music volume 30 -fade 500
    timer(N), axis(lx), key(a), fresh(a), pressed(a), music, rnd(n)
                                 [timer ms N], [key axis lx], [key held a], [key fresh a], [key pressed a],
                                 [music playing], [rnd n]
    bits(x), smoothstep(s)       bits(x), smoothstep(s): functions of expr in DGX
    group air: jump, fall        group air jump fall
    on hit: air -> knocked now   on hit air knocked now
    take on t: pockets draw hand, event e, talk T     take t pockets -draw hand -event e -talk T
    keys stand, run + lines      keys keys_stand stand run, and method keys_stand {} {...}: a line
                                 "a, b if c" is if {c} {a; b}; stop is return 1, event e is send e, use is
                                 key use; include p is if {[my keys_p]} {return 1}; the method ends with return 0
"""

import argparse
import math
import re
import sys

KEYS_WORDS = ("event", "use", "signal", "stop", "include")
STATEMENTS = ("keys", "script", "label", "on", "group", "event", "param", "define", "table", "game", "pockets", "stack",
              "take")
FIELDS = {"x": "float", "y": "float", "vx": "float", "vy": "float", "now": "float", "image": "int", "amount": "int",
          "rotation": "int"}
FUNCS = {"min": 2, "max": 2, "abs": 1, "sin": 1, "cos": 1, "sqrt": 1, "exp": 1, "rnd": 1, "smoothstep": 1,
         "xor": 2, "bits": 1, "bit": 1, "field": 3}
KEY_HOW = {"key": "held", "fresh": "fresh", "pressed": "pressed"}
ITS_TYPES = {"vx": "float", "vy": "float"}
STEER = {"seek": (2, "to", 2), "flee": (2, "from", 2), "arrive": (3, "to", 2), "pursue": (2, "to", 4),
         "evade": (2, "from", 4), "wander": (3, "angle", 1)}
TCL_WORDS = {"set", "incr", "if", "for", "foreach", "while", "proc", "return", "expr", "list", "my", "next", "self",
             "variable", "method", "constructor", "destructor", "unexport", "export", "superclass", "tailcall"}

# the precedence of the operators of expr of Tcl, the higher the tighter
PREC = {"?": 1, "||": 2, "&&": 3, "|": 4, "^": 5, "&": 6, "==": 7, "!=": 7, "<": 8, ">": 8, "<=": 8, ">=": 8,
        "<<": 9, ">>": 9, "+": 10, "-": 10, "*": 11, "/": 11, "%": 11, "unary": 12, "atom": 13}


class TclError(Exception):
    pass


def split_top(text, sep=","):
    parts, depth, start = [], 0, 0
    for i, c in enumerate(text):
        if c in "([":
            depth += 1
        elif c in ")]":
            depth -= 1
        elif c == sep and depth == 0:
            parts.append(text[start:i])
            start = i + 1
    parts.append(text[start:])
    return [p.strip() for p in parts]


def without_ms(text):
    text = text.strip()
    m = re.search(r"([A-Za-z0-9_]*)ms$", text)
    return text[:-2].rstrip() if m and (not m.group(1) or m.group(1)[0].isdigit()) else text


def is_number(text):
    return re.fullmatch(r"-?(0[xX][0-9a-fA-F]+|\d+\.?\d*|\.\d+)", text) is not None


class V:
    """A translated expression: its text in expr, the precedence of its top, its type (int, float, num: not known)."""

    def __init__(self, text, prec, kind, literal=None):
        self.text, self.prec, self.kind, self.literal = text, prec, kind, literal

    def at(self, prec):
        return self.text if self.prec >= prec else f"({self.text})"


class Translator:
    def __init__(self, text, cls, where_name="anim"):
        self.text = text
        self.cls = cls
        self.src = where_name
        self.events = []          # every event the file names, the declared first
        self.games = []
        self.params = []          # (name, value text, note)
        self.param_names = set()
        self.defines = {}         # name -> type
        self.tables = {}          # name -> values
        self.top = []             # lines before the class: enums, consts
        self.blocks = []          # [name, is_label, [lines], script it is in]
        self.extra = []           # methods made for path and sense: (name, args, body lines)
        self.decls = []           # declarations after the class
        self.groups = {}
        self.keys = []            # (names, lines)
        self.reads = set()        # fields the methods read
        self.names = {k: set() for k in ("image", "mask", "point", "kind", "music", "talk", "timer", "exit", "const", "var")}
        self.counter = {}
        self.const_ctx = False
        self.its = None
        self.pending = []         # comments on lines of their own, for the statement after them

    # --- expressions ---------------------------------------------------------------------------------------------

    def expr(self, text, where, t=False, its=None):
        self.tokens = re.findall(r"0[xX][0-9a-fA-F]+|\d+\.?\d*|\.\d+|[A-Za-z_]\w*|<=|>=|==|!=|[-+*/%&|(),<>?:\[\]]|\S",
                                 text)
        self.i, self.where, self.allow_t, self.its = 0, where, t, its
        if not self.tokens:
            raise TclError(f"{where}: an expression is missing")
        v = self.choice()
        if self.i != len(self.tokens):
            raise TclError(f"{where}: '{self.tokens[self.i]}' does not belong in '{text}'")
        return v

    def peek(self):
        return self.tokens[self.i] if self.i < len(self.tokens) else None

    def take(self, want=None):
        tok = self.peek()
        if tok is None or (want and tok != want):
            raise TclError(f"{self.where}: expected {want or 'more'} in the expression")
        self.i += 1
        return tok

    @staticmethod
    def join(a, b):
        if a == b:
            return a
        return "float" if "float" in (a, b) and "num" not in (a, b) else "num"

    def binary(self, op, a, b, kind):
        p = PREC[op]
        return V(f"{a.at(p)} {op} {b.at(p + 1)}", p, kind)

    def whole(self, v):
        """A whole number of it, as anim takes one for % & | and the bits: cut toward zero."""
        if v.kind == "int":
            return v
        if v.literal is not None:
            return V(str(int(float(v.literal))), PREC["atom"], "int", str(int(float(v.literal))))
        return V(f"int({v.text})", PREC["atom"], "int")

    def choice(self):
        node = self.logic()
        if self.peek() == "?":
            self.take()
            yes = self.choice()
            self.take(":")
            no = self.choice()
            node = V(f"{node.at(2)} ? {yes.at(1)} : {no.at(1)}", 1, self.join(yes.kind, no.kind))
        return node

    def logic(self):
        node = self.both()
        while self.peek() == "or":
            self.take()
            node = self.binary("||", node, self.both(), "int")
        return node

    def both(self):
        node = self.negation()
        while self.peek() == "and":
            self.take()
            node = self.binary("&&", node, self.negation(), "int")
        return node

    def negation(self):
        if self.peek() == "not":
            self.take()
            inner = self.negation()
            return V(f"!{inner.at(PREC['unary'])}", PREC["unary"], "int")
        node = self.bits()
        if self.peek() in ("<", "<=", ">", ">=", "==", "!="):
            op = self.take()
            node = self.binary(op, node, self.bits(), "int")
        return node

    def bits(self):
        node = self.sum()
        while self.peek() in ("&", "|"):
            op = self.take()
            node = self.binary(op, self.whole(node), self.whole(self.sum()), "int")
        return node

    def sum(self):
        node = self.product()
        while self.peek() in ("+", "-"):
            op = self.take()
            other = self.product()
            node = self.binary(op, node, other, "int" if node.kind == other.kind == "int" else self.join(node.kind, other.kind))
        return node

    def product(self):
        node = self.unary()
        while self.peek() in ("*", "/", "%"):
            op = self.take()
            other = self.unary()
            if op == "%":
                node = self.binary("%", self.whole(node), self.whole(other), "int")
            elif op == "/":
                # anim divides in floats: a whole number over a whole number made a float first
                if "float" not in (node.kind, other.kind):
                    node = self.floated(node)
                node = self.binary("/", node, other, "float")
            else:
                node = self.binary("*", node, other, "int" if node.kind == other.kind == "int" else self.join(node.kind, other.kind))
        return node

    def floated(self, v):
        if v.literal is not None and re.fullmatch(r"-?\d+", v.literal):
            return V(v.literal + ".0", PREC["atom"] if not v.literal.startswith("-") else PREC["unary"], "float", v.literal + ".0")
        if self.const_ctx:
            # const folds no function: a float by a product
            return V(f"{v.at(PREC['*'])} * 1.0", PREC["*"], "float")
        return V(f"double({v.text})", PREC["atom"], "float")

    def unary(self):
        if self.peek() == "-":
            self.take()
            inner = self.unary()
            if inner.literal is not None and not inner.literal.startswith("-"):
                return V("-" + inner.literal, PREC["unary"], inner.kind, "-" + inner.literal)
            return V(f"-{inner.at(PREC['unary'])}", PREC["unary"], inner.kind)
        if self.peek() == "+":
            self.take()
            return self.unary()
        return self.atom()

    def call(self, text, kind):
        return V(f"[{text}]", PREC["atom"], kind)

    def word_of(self, v, want="num"):
        """An operand of a command from an expression: a number or a variable as it is, else [expr {...}]."""
        if want == "int" and v.kind != "int":
            if v.literal is not None:
                return str(half_away(float(v.literal)))
            return f"[expr {{round({v.text})}}]"
        if v.literal is not None or re.fullmatch(r"\$[\w:()]+|\[[^\[\]]*\]", v.text):
            return v.text
        return f"[expr {{{v.text}}}]"

    def inner_word(self, where, *args):
        """A word for a command in brackets inside an expression: what is between the parentheses of a function."""
        start = self.i
        depth = 0
        while self.i < len(self.tokens):
            tok = self.tokens[self.i]
            if tok == "(":
                depth += 1
            elif tok == ")":
                if depth == 0:
                    break
                depth -= 1
            self.i += 1
        text = " ".join(self.tokens[start:self.i])
        return text

    def atom(self):
        tok = self.take()
        if tok == "(":
            node = self.choice()
            self.take(")")
            return V(node.text, node.prec, node.kind, node.literal)
        if re.fullmatch(r"0[xX][0-9a-fA-F]+", tok):
            return V(tok, PREC["atom"], "int", tok)
        if re.fullmatch(r"\d+", tok):
            return V(tok, PREC["atom"], "int", tok)
        if re.fullmatch(r"\d+\.?\d*|\.\d+", tok):
            text = ("0" + tok if tok.startswith(".") else tok + ("0" if tok.endswith(".") else ""))
            return V(text, PREC["atom"], "float", text)
        if self.peek() == "(" and tok in ("count", "timer", "axis") + tuple(KEY_HOW) and not self.is_name(tok):
            self.take("(")
            name = self.take()
            self.take(")")
            if tok == "count":
                if not name.isdigit():
                    self.names["kind"].add(name)
                return self.call(f"pocket count {name}", "int")
            if tok == "timer":
                self.names["timer"].add(name)
                return self.call(f"timer ms {name}", "int")
            if tok == "axis":
                return self.call(f"key axis {name}", "float")
            return self.call(f"key {KEY_HOW[tok]} {name}", "int")
        if tok == "in" and self.peek() == "(":
            self.take("(")
            name = self.take()
            self.take(",")
            value = self.whole(self.choice())
            self.take(")")
            return V(f"{value.at(PREC['==']+1)} in ${name}", PREC["=="], "int")
        if tok == "its" and self.peek() == ".":
            self.take(".")
            name = self.take()
            return self.call(f"its {name}", ITS_TYPES.get(name, "int"))
        if tok == "game" and self.peek() == ".":
            self.take(".")
            name = self.take()
            return self.call(f"game {name}", "num")
        if tok == "game_var" and self.peek() == ".":
            self.take(".")
            name = self.take()
            self.names["var"].add(name)
            return V(f"$::game({name})", PREC["atom"], "int")
        if tok in self.tables and self.peek() == "[":
            self.take("[")
            index = self.choice()
            self.take("]")
            if index.literal is not None:
                k = int(float(index.literal))
                values = self.tables[tok]
                value = values[k] if 0 <= k < len(values) else "0"
                return V(value, PREC["atom"], "int", value)
            index = self.whole(index)
            iw = index.text if re.fullmatch(r"\$\w+|\d+", index.text) else f"[expr {{{index.text}}}]"
            return self.call(f"lindex ${tok} {iw}", "int")
        if tok in FUNCS and self.peek() == "(" and not self.is_name(tok):
            self.take("(")
            args = [self.choice()]
            while self.peek() == ",":
                self.take()
                args.append(self.choice())
            self.take(")")
            if len(args) != FUNCS[tok]:
                raise TclError(f"{self.where}: {tok} takes {FUNCS[tok]}")
            if tok == "rnd":
                return self.call(f"rnd {self.word_of(args[0], 'int')}", "int")
            if tok == "xor":
                return self.binary("^", self.whole(args[0]), self.whole(args[1]), "int")
            if tok == "bit":
                n = self.whole(args[0])
                return V(f"1 << {n.at(PREC['<<'] + 1)}", PREC["<<"], "int")
            if tok == "field":
                x, first, count = (self.whole(a) for a in args)
                return V(f"({x.at(PREC['>>'])} >> {first.at(PREC['>>'] + 1)}) & ((1 << {count.at(PREC['<<'] + 1)}) - 1)",
                         PREC["&"], "int")
            if tok == "bits":
                return V(f"bits({self.whole(args[0]).text})", PREC["atom"], "int")
            kind = "float" if tok in ("sin", "cos", "sqrt", "exp", "smoothstep") else (
                args[0].kind if tok == "abs" else self.join(args[0].kind, args[1].kind) if tok in ("min", "max") else "num")
            if tok in ("min", "max") and args[0].kind == args[1].kind == "int":
                kind = "int"
            return V(f"{tok}({', '.join(a.text for a in args)})", PREC["atom"], kind)
        if tok == "music" and not self.is_name(tok):
            return self.call("music playing", "int")
        if tok == "t" and self.allow_t:
            return V("$t", PREC["atom"], "float")
        if tok in self.defines:
            return V(f"${tok}", PREC["atom"], self.defines[tok])
        if tok in self.param_names:
            return V(f"${tok}", PREC["atom"], "int")
        if tok in FIELDS:
            self.reads.add(tok)
            return V(f"${tok}", PREC["atom"], FIELDS[tok])
        if tok in self.tables:
            raise TclError(f"{self.where}: table {tok} is read by index, {tok}[i]")
        # a name of the pack: a constant of the game (TICK_MS) or a picture in a frame's expression
        self.names["const"].add(tok)
        return V(f"${tok}", PREC["atom"], "int")

    def is_name(self, tok):
        return tok in self.defines or tok in self.param_names

    def word(self, text, where, want="num"):
        return self.word_of(self.expr(text, where), want)

    # --- a text ----------------------------------------------------------------------------------------------------

    def uniq(self, base):
        n = self.counter.get(base, 0) + 1
        self.counter[base] = n
        return f"{base}{n}"

    def event(self, name):
        if name not in self.events:
            self.events.append(name)
        return name

    def mask(self, name):
        if not is_number(name):
            self.names["mask"].add(name)
        return name

    def picture(self, name):
        if name != "none" and not is_number(name):
            self.names["image"].add(name)
        return name

    def point(self, name):
        self.names["point"].add(name)
        return name

    def kind(self, name):
        if not is_number(name):
            self.names["kind"].add(name)
        return name

    def run(self):
        current = None      # the block steps go into
        in_keys = None
        hit_open = False
        for number, raw in enumerate(self.text.splitlines(), 1):
            where = f"{self.src}:{number}"
            line, _, note = raw.partition("#")
            line = line.strip()
            note = note.strip()
            if not line:
                if note:
                    self.pending.append(note)
                continue
            word, _, rest = line.partition(" ")
            rest = rest.strip()
            if word != "hit":
                hit_open = False
            if in_keys is not None and word in KEYS_WORDS:
                in_keys += [(None, c) for c in self.flush()]
                in_keys.append((self.keys_line(line, where), note))
                continue
            if word in STATEMENTS:
                in_keys = None
            if word == "keys":
                in_keys = []
                self.keys.append(([n.strip() for n in rest.split(",")], in_keys, self.flush() + ([note] if note else [])))
                current = None
                continue
            if word in ("event", "define", "table", "game"):
                self.top += [f"# {c}" for c in self.flush()]
            elif word in ("pockets", "stack", "group", "take", "on"):
                self.decls += [f"# {c}" for c in self.flush()]
            if word == "event":
                for e in (x.strip() for x in rest.split(",")):
                    self.event(e)
            elif word == "define":
                m = re.fullmatch(r"(\w+)\s+(.+)", rest)
                self.const_ctx = True
                v = self.expr(m.group(2), where)
                self.const_ctx = False
                value = v.literal if v.literal is not None else f"[expr {{{v.text}}}]"
                self.defines[m.group(1)] = v.kind
                self.top.append(f"const {m.group(1)} {value}" + (f"  ;# {note}" if note else ""))
            elif word == "table":
                m = re.fullmatch(r"(\w+)\s+(.+)", rest)
                values = split_top(m.group(2)) if "," in m.group(2) else m.group(2).split()
                values = [self.constant_word(v, where) for v in values]
                self.tables[m.group(1)] = values
                self.top.append(f"const {m.group(1)} {{{' '.join(values)}}}" + (f"  ;# {note}" if note else ""))
            elif word == "game":
                self.games += rest.split()
            elif word == "param":
                m = re.fullmatch(r"(\w+)\s+(.+)", rest)
                self.params.append((m.group(1), self.constant_word(m.group(2), where), self.flush() + ([note] if note else [])))
                self.param_names.add(m.group(1))
            elif word in ("pockets", "stack"):
                self.decls.append(f"{word} {self.constant_word(rest, where)}")
            elif word == "group":
                name, _, members = rest.partition(":")
                self.groups[name.strip()] = [m.strip() for m in members.split(",") if m.strip()]
            elif word == "take":
                self.take_rule(rest, where)
            elif word == "on":
                m = re.fullmatch(r"(\w+)\s*:\s*(\w+)\s*->\s*(\w+)\s+(now|branch|end)", rest)
                if not m:
                    raise TclError(f"{where}: on <event>: <script or group> -> <script> now|branch|end")
                self.decls.append(("on", self.event(m.group(1)), m.group(2), m.group(3), m.group(4)))
            elif word in ("script", "label"):
                current = [rest, word == "label", [], self.flush() + ([note] if note else [])]
                self.blocks.append(current)
            else:
                if current is None:
                    raise TclError(f"{where}: '{word}' outside a script")
                current[2] += [f"# {c}" for c in self.flush()]
                out = self.step(word, rest, where, current, hit_open)
                hit_open = word == "hit"
                for k, o in enumerate(out):
                    current[2].append(o + (f"  ;# {note}" if note and k == len(out) - 1 else ""))
        self.decls += [f"# {c}" for c in self.flush()]
        return self.write()

    def flush(self):
        out, self.pending = self.pending, []
        return out

    def constant_word(self, text, where):
        v = self.expr(text.strip(), where)
        return self.word_of(v)

    def take_rule(self, rest, where):
        m = re.fullmatch(r"on\s+(\w+)\s*:\s*(.+)", rest)
        parts = split_top(m.group(2))
        words = parts[0].split()
        out = ["take", self.event(m.group(1)), words[0]]
        if words[0] == "pockets" and len(words) == 3:
            out += ["-draw", self.point(words[2])]
        elif words[0] == "hand":
            out.append(self.point(words[1]))
        for part in parts[1:]:
            what, _, name = part.partition(" ")
            name = name.strip()
            if what == "event":
                out += ["-event", self.event(name)]
            else:
                if not name.isdigit():
                    self.names["talk"].add(name)
                out += ["-talk", name]
        self.decls.append(" ".join(out))

    # --- steps -----------------------------------------------------------------------------------------------------

    def step(self, word, rest, where, current, hit_open):
        args = rest.replace(",", " ").split()
        w = lambda text, want="num": self.word(text, where, want)  # noqa: E731
        if word == "frame":
            if rest.startswith("("):
                depth = 0
                for k, c in enumerate(rest):
                    depth += c == "("
                    depth -= c == ")"
                    if depth == 0:
                        end = k
                        break
                pic = self.expr(rest[1:end], where)
                return [f"frame {self.word_of(pic, 'int')} {self.time(rest[end + 1:], where)}"]
            m = re.fullmatch(r"(\w+)\s+(.+?)(?:\s+at\s+(.+))?", rest)
            out = f"frame {self.picture(m.group(1))} {self.time(m.group(2), where)}"
            if m.group(3):
                at = [w(a, "int") for a in split_top(m.group(3))]
                out += f" -at {{{' '.join(at)}}}" if all(is_number(a) for a in at) else f" -at [list {' '.join(at)}]"
            return [out]
        if word in ("dx", "dy", "signal", "sound"):
            return [f"{word} {w(rest, 'int')}"]
        if word in ("flip", "branch", "hold", "vanish"):
            return [word]
        if word == "keep":
            return ["world keep"]
        if word == "timer":
            action, name = rest.split()
            self.names["timer"].add(name)
            return [f"timer {action} {name}"]
        if word == "tint":
            layer, rgb, amount = split_top(rest)
            return [f"tint {w(layer, 'int')} {w(rgb, 'int')} {w(amount, 'int')}"]
        if word == "rotate":
            m = re.fullmatch(r"(to\s+)?(.+)", rest)
            return [f"rotate {w(m.group(2))}" + (" -to" if m.group(1) else "")]
        if word in ("set", "add") and rest.startswith("game_var."):
            m = re.fullmatch(r"game_var\.(\w+)\s+(.+)", rest)
            self.names["var"].add(m.group(1))
            return [f"{'set' if word == 'set' else 'incr'} ::game({m.group(1)}) {w(m.group(2), 'int')}"]
        if word in ("set", "add"):
            m = re.fullmatch(r"(\w+)\s+(.+)", rest)
            return [f"{'set' if word == 'set' else 'incr'} {m.group(1)} {w(m.group(2), 'int')}"]
        if word == "music":
            words = rest.split()

            def ms(text):
                m = re.fullmatch(r"(\d+)(ms|s)", text)
                return str(int(m.group(1)) * (1000 if m.group(2) == "s" else 1))
            if words[0] == "volume":
                out = f"music volume {words[1].rstrip('%')}"
                return [out + (f" -fade {ms(words[2])}" if len(words) == 3 else "")]
            if words[0] == "stop":
                return ["music stop" + (f" -fade {ms(words[1])}" if len(words) == 2 else "")]
            self.names["music"].add(words[0])
            return [f"music play {words[0]}" + (f" -fade {ms(words[1])}" if len(words) == 2 else "")]
        if word in ("velocity", "accel"):
            xy = split_top(rest) if "," in rest else rest.split()
            return [f"{word} {w(xy[0])} {w(xy[1])}"]
        if word == "contact" and rest.split()[0] not in ("on", "off"):
            words = rest.split()
            mask = self.mask(words[0])
            if words[1:] == ["off"]:
                return [f"contact unwatch {mask}"]
            out = f"contact watch {mask} {words[1]}"
            i = 2
            if words[i] == "within":
                out += f" -within {w(words[i + 1], 'int')}"
                i += 2
            first = None
            if len(words) >= i + 3 and words[-3:-1] == ["first", "within"]:
                first = w(words[-1], "int")
                words = words[:-3]
            while i < len(words):
                out += f" -{words[i]} {self.event(words[i + 1])}"
                i += 2
            if first is not None:
                out += f" -first {first}"
            return [out]
        if word == "contact":
            words = rest.split()
            return ["contact " + " ".join([words[0]] + [self.event(e) for e in words[1:]])]
        if word == "path":
            m = re.fullmatch(r"x\s*:\s*(.+)", rest)
            xy = split_top(m.group(1))
            ex = self.expr(xy[0], where, t=True)
            ey = self.expr(re.sub(r"^y\s*:\s*", "", xy[1]), where, t=True)
            name = self.uniq(f"{current[0]}_path")
            self.extra.append((f"{name}x", "t", [f"expr {{{ex.text}}}"]))
            self.extra.append((f"{name}y", "t", [f"expr {{{ey.text}}}"]))
            return [f"path {name}x {name}y"]
        if word == "hit":
            words = rest.split()
            mask, i, on = self.mask(words[0]), 2, []
            while i < len(words) and words[i] not in ("damage", "event", "recoil"):
                on.append(self.mask(words[i]))
                i += 1
            opts = []
            while i < len(words):
                if words[i] == "damage":
                    opts.append(f"-damage {w(words[i + 1], 'int')}")
                else:
                    opts.append(f"-{words[i]} {self.event(words[i + 1])}")
                i += 2
            return [" ".join(["hit", mask] + opts + on)]
        if word == "carry":
            return [f"carry {self.point(args[0])} {self.picture(args[1])}"]
        if word == "release":
            parts = rest.split(None, 1)
            xy = (split_top(parts[1]) if "," in parts[1] else parts[1].split()) if len(parts) > 1 else []
            return [" ".join(["release", self.point(parts[0])] + [w(v) for v in xy])]
        if word == "shoot":
            m = re.fullmatch(r"(\w+)\s+(\w+)\s*(.*)", rest)
            tail = m.group(3).strip()
            xy = (split_top(tail) if "," in tail else tail.split()) if tail else []
            return [" ".join(["shoot", self.point(m.group(1)), self.kind(m.group(2))] + [w(v) for v in xy])]
        if word == "stow":
            return [f"pocket stow {self.point(args[0])}"]
        if word == "draw":
            return [f"pocket draw {self.point(args[0])} {self.kind(args[1])}"]
        if word == "tell" and rest.split()[0] == "cell":
            xs = split_top(rest[4:].strip())
            out = f"cell tell {w(xs[0], 'int')} {self.event(xs[1])}"
            return [out + (f" {w(xs[2], 'int')}" if len(xs) == 3 else "")]
        if word == "tell":
            return [f"tell holder {self.event(rest.split()[1])}"]
        if word in ("press", "clear"):
            return [f"cell {word} {w(rest, 'int')}"]
        if word == "appear":
            body, split, given = re.sub(r"\s+with\s+", "\0", rest, count=1).partition("\0")
            xs = split_top(body)
            out = f"appear {self.kind(xs[0])} {self.event(xs[1])} {w(xs[2])} {w(xs[3])}"
            if len(xs) == 5:
                out += " -left"
            if split:
                pairs = []
                for item in split_top(given):
                    name, _, value = item.partition("=")
                    pairs += [name.strip(), w(value.strip(), "int")]
                out += f" -with {{{' '.join(pairs)}}}" if all(is_number(p) for p in pairs[1::2]) else f" -with [list {' '.join(pairs)}]"
            return [out]
        if word == "sense":
            return self.sense(rest, where, current)
        if word == "steer":
            way, _, tail = rest.partition(" ")
            before, link, after = STEER[way]
            m = re.fullmatch(rf"(.+?)\s+{link}\s+(.+)", tail.strip())
            first, second = split_top(m.group(1)), split_top(m.group(2))
            if way == "wander":
                return [f"set {second[0]} [steer wander {' '.join(w(v) for v in first)} ${second[0]}]"]
            return [f"steer {way} {' '.join(w(v) for v in first + second)}"]
        if word == "masks":
            return ["masks " + " ".join(self.mask(a) for a in args)]
        if word == "goto" and re.search(r"\sif\s", rest):
            m = re.fullmatch(r"(\w+)\s+if\s+(.+)", rest)
            return [f"if {{{self.expr(m.group(2), where).text}}} {{goto {m.group(1)}}}"]
        if word == "goto":
            return [f"goto {rest}"]
        if word == "go":
            # the rules of a map (dgx_ge_graph.py): out by an exit of the graph
            self.names["exit"].add(rest)
            return [f"go {rest}"]
        raise TclError(f"{where}: no such statement '{word}'")

    def time(self, text, where):
        v = self.expr(without_ms(text), where)
        return self.word_of(v, "int")

    def sense(self, rest, where, current):
        m = re.fullmatch(r"(\w+)\s+within\s+(.+?)(\s+seen)?(?:\s+where\s+(.+?))?\s+into\s+(.+)", rest)
        target = m.group(1)
        if target not in ("any", "cell"):
            self.kind(target)
        base = self.uniq(f"{current[0]}_sense")
        radius = self.word(m.group(2), where)
        outs, copies = [], []
        for item in split_top(m.group(5)):
            name, eq, value = item.partition("=")
            name = name.strip()
            if eq:
                copies.append(f"set {name} {self.word_of(self.expr(value.strip(), where), 'int')}")
            else:
                outs.append(name)
        body = [f"set {n} ${a}" for n, a in zip(outs, ("found_d", "found_dx", "found_dy")) if n != "_"]
        if copies:
            body.append("if {$found_d >= 0} {" + "; ".join(copies) + "}")
        self.extra.append((f"{base}_into", "found_d found_dx found_dy", body or ["return"]))
        seen = " -seen" if m.group(3) else ""
        if m.group(4):
            cond = self.expr(m.group(4), where)
            self.extra.append((f"{base}_where", "", [f"expr {{{cond.text}}}"]))
            return [f"sense where {target} {radius} {base}_where {base}_into{seen}"]
        return [f"sense find {target} {radius} {base}_into{seen}"]

    # --- keys rules ------------------------------------------------------------------------------------------------

    def keys_line(self, line, where):
        word, _, rest = line.partition(" ")
        if word == "include":
            return f"if {{[my keys_{rest.strip()}]}} {{return 1}}"
        m = re.fullmatch(r"(.*?)\s+if\s+(.+)", line)
        actions, condition = (m.group(1), m.group(2)) if m else (line, None)
        done = []
        for part in split_top(actions):
            what, _, operand = part.partition(" ")
            operand = operand.strip()
            if what == "stop":
                done.append("return 1")
            elif what == "event":
                done.append(f"send {self.event(operand)}")
            elif what == "signal":
                done.append(f"signal {self.word(operand, where, 'int')}")
            elif what == "use":
                done.append("key use " + " ".join(operand.replace(",", " ").split()))
        body = "; ".join(done)
        if condition is None:
            return body
        return f"if {{{self.expr(condition, where).text}}} {{{body}}}"

    # --- the file --------------------------------------------------------------------------------------------------

    def write(self):
        out = []
        out.append(f"# {self.cls}: translated from {self.src} by tools/dgx_ge_anim_tcl.py")
        if self.events:
            out.append(f"enum event {' '.join(self.events)}")
        if self.games:
            out.append(f"enum game {' '.join(self.games)}")
        out += self.top
        out.append("")
        out.append(f"oo::class create {self.cls} {{")
        variables = [p[0] for p in self.params] + sorted(r for r in self.reads if r not in self.param_names)
        if variables:
            out.append(f"    variable {' '.join(variables)}")
        for name, value, notes in self.params:
            out += [f"    # {name}: {c}" for c in notes]
        inits = [f"set {name} {value}" for name, value, _ in self.params if value not in ("0", "-0")]
        if inits:
            out.append(f"    constructor {{}} {{{'; '.join(inits)}}}")
        unexported = []
        for k, (name, label, lines, header) in enumerate(self.blocks):
            body = [l for l in lines]
            code = [l for l in body if not l.startswith("#")]
            last = code[-1].split()[0] if code else None
            if last not in ("goto", "hold") and k + 1 < len(self.blocks):
                body.append(f"tailcall my {self.blocks[k + 1][0]}")
            out.append("")
            out += [f"    # {c}" for c in header]
            out.append(f"    method {name} {{}} {{")
            out += [f"        {l}" for l in body]
            out.append("    }")
            if label and name[:1].islower():
                unexported.append(name)
            if not label and not name[:1].islower():
                out.append(f"    export {name}")
        for names, lines, notes in self.keys:
            method = f"keys_{names[0]}"
            out.append("")
            out += [f"    # {c}" for c in notes]
            out.append(f"    method {method} {{}} {{")
            for text, comment in lines:
                if text is None:
                    out.append(f"        # {comment}")
                else:
                    out.append(f"        {text}" + (f"  ;# {comment}" if comment else ""))
            out.append("        return 0")
            out.append("    }")
        for name, params, body in self.extra:
            out.append(f"    method {name} {{{params}}} {{{'; '.join(body)}}}")
            unexported.append(name)
        if unexported:
            out.append("")
            out.append(f"    unexport {' '.join(unexported)}")
        out.append("}")
        out.append("")
        scripts = [b[0] for b in self.blocks if not b[1]]
        for name, members in self.groups.items():
            out.append(f"group {name} {' '.join(members)}")
        for d in self.decls:
            if isinstance(d, tuple):
                out.append(f"on {d[1]} {d[2]} {d[3]} {d[4]}")
            else:
                out.append(d)
        pieces = {names[0] for names, _, _ in self.keys if len(names) == 1 and names[0] not in scripts and names[0] not in self.groups}
        for names, _, _ in self.keys:
            if names[0] in pieces:
                continue
            out.append(f"keys keys_{names[0]} {' '.join(names)}")
        return "\n".join(out) + "\n"

    def names_tcmd(self):
        """The names of the pack the text uses, each with a number made up: for dgx_tclc alone."""
        out = [f"# the names of the pack {self.src} uses, numbers made up: for dgx_tclc to check the translation alone"]
        for enum in ("image", "mask", "point", "kind", "music", "talk", "timer", "exit"):
            members = sorted(self.names[enum] - {"none"})
            if enum == "image":
                members.append("none")
            if not members:
                continue
            out.append(f"enum {enum} " + " ".join(f"{{{m} {-1 if m == 'none' else k}}}" for k, m in enumerate(members)))
        for k, name in enumerate(sorted(self.names["const"] - self.names["image"])):
            out.append(f"const {name} {k + 1}")
        if self.names["var"]:
            out.append("struct game dgx_ge_game_vars_t " + " ".join(f"{{{v} int32}}" for v in sorted(self.names["var"])))
        return "\n".join(out) + "\n"


def half_away(value):
    return int(math.floor(abs(value) + 0.5)) * (1 if value >= 0 else -1)


def main():
    ap = argparse.ArgumentParser(description="An animation of DGX-GE (.anim) translated into Tcl of DGX")
    ap.add_argument("anim")
    ap.add_argument("-o", "--output")
    ap.add_argument("--class", dest="cls", help="the name of the class: the kind as the pack names it (the file's name without .anim, in capitals)")
    ap.add_argument("--names", help="write the names of the pack the text uses as a description file")
    a = ap.parse_args()
    name = a.cls or re.sub(r"\W", "_", a.anim.rsplit("/", 1)[-1].rsplit(".", 1)[0]).upper()
    with open(a.anim, encoding="utf-8") as f:
        t = Translator(f.read(), name, a.anim.rsplit("/", 1)[-1])
    try:
        text = t.run()
    except TclError as e:
        sys.exit(str(e))
    if a.output:
        with open(a.output, "w", encoding="utf-8") as f:
            f.write(text)
    else:
        sys.stdout.write(text)
    if a.names:
        with open(a.names, "w", encoding="utf-8") as f:
            f.write(t.names_tcmd())


if __name__ == "__main__":
    main()
