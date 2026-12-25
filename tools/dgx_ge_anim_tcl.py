"""
The translator of animations of DGX-GE from their language (.anim, tools/dgx_ge_anim.py) into scripts in Tcl, for a
person to go on with by hand: a kind becomes a class of its name, its scripts the exported methods of the class. The
commands the methods call are described in src/tcl/dgx_ge_actor.tcmd (and dgx_ge_music.tcmd, dgx_ge_timer.tcmd).

    python3 tools/dgx_ge_anim_tcl.py KID.anim -o KID.tcl [--class KID]

It takes a dialog (.dlg) and a document (.json, the expressions of its tiles) as well: dgx_ge_dialog_tcl.py.

The packer builds the translation (Pack.add_kinds, or a <KIND>.tcl beside the pictures of a document), and gives it the
numbers of all it names: pictures, masks, points, kinds, talks, timers, tunes, constants and variables of the game. A text
is taken as the assembler takes it: what the assembler refuses is not looked for here, so translate one that assembles.

How the language goes over:

    event hit, jump              enum event hit jump  (with every event the text sends, declared or not)
    game distance sees           enum game distance sees;  game.sees: [game sees]
    define g 3 * tick            const g [expr {3 * $tick}]
    table chance 75 100          const chance {75 100};  chance[i]: [lindex $chance $i], 0 outside the table
    param hp 3                   variable hp, and set hp 3 in the constructor
    script stand                 method stand {} {...};  its end is the end of the script, which begins again: goto stand
                                 is not written there
    label tick                   method Tick {} {...}: a capital, so the class does not export it;  goto tick: goto Tick
    (into the next block)        tailcall my <the next one>: the script the actor is in stays, as in .anim
    goto L if c                  if {c} {goto L}
    frame P 83ms at 2, -1        frame P 83 -at {2 -1};  frame (E) T: frame [expr {E}] T
    set p e, add p e             set p ..., incr p ...  (rounded, as .anim rounds into a param)
    set game_var.v e             set ::game(v) ...
    path x: E1, y: E2            path stand_x stand_y, two methods of t
    hit 2 on 1 damage 3          hit 2 -damage 3 1
    contact 1 below on e off f   contact watch 1 below -on e -off f;  contact 1 off: contact unwatch 1
    draw, stow, count(K)         pocket draw, pocket stow, [pocket count K]
    keep                         world keep
    go next (the rules of a map) go next
    tell cell c, e, v            cell tell c e v;  press, clear: cell press, cell clear
    appear K, e, x, y, left with p = v      appear K e x y -left -with [list p v]
    sense K within r where C into d, dx, p = its.q
                                 sense where K r stand_fits stand_found: a method of the condition and one that writes
                                 the params and, when there is one found, the copies
    steer wander s, f, w angle p set p [steer wander s f w $p]
    music theme 500ms            music play theme -fade 500;  music volume 30% 500ms: music volume 30 -fade 500
    timer(N), axis(lx), key(a), fresh(a), pressed(a), music, rnd(n)
                                 [timer ms N], [key axis lx], [key held a], [key fresh a], [key pressed a],
                                 [music playing], [rnd n]
    a / b                        with a point (5.0 / 2, double($a) / $b): Tcl divides whole numbers whole
    group air: jump, fall        group air jump fall
    on hit: air -> knocked now   on hit air knocked now
    take on t: pockets draw hand, event e, talk T     take t pockets -draw hand -event e -talk T
    keys stand, run              keys keys_stand stand run, and method keys_stand {} {...}: a line "a, b if c" is
                                 if {c} {a; b}; event e is send e, use is key use, stop is return
    keys alive (a piece)         method Keys_alive {} {...} that answers 1 when a stop of its ends the rules;
                                 include alive: if {[my Keys_alive]} {return}

Comments stay beside what they told about. A name that cannot stay is changed, and a line on stderr says so: a script
named as a command of Tcl (set, next) and a param named as a field of the actor (image, amount, rotation) get an
underscore. What Tcl would do otherwise than .anim did has a comment "TODO: ..." before it and a line on stderr; what
cannot be said in Tcl at all ends the translation with its line.

The translator sees the text alone, not the pack:

    a constant of the pack       is taken for a number above 0 where the text divides by it, and a line on stderr says so;
                                 what is worked out of such constants is asked first whether it is 0, as params are
    frame (WALK + n)             a picture named n would come before the param or the define n in .anim: a line on stderr
                                 where one stands there, and where a define stands for a mask
    masks NAME                   a name the text does not define is a mask of the pack; if it is a constant of the pack, the
                                 packer refuses it: write $NAME

And two things are not looked for: a number past 32 bits, which stops at the end of them in .anim, is an error in Tcl; and
a loop with no frame in it, which .anim cuts short in the middle, goes on in Tcl up to its own limit of steps.
"""

import argparse
import json
import math
import os
import re
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from dgx_ge_anim import COMPARE, FUNCS, KEY_HOW, KEYS_WORDS, STEER, TIMER_ACTIONS, TOUCH_SIDES, AnimError, Expr, half_away, split_top, without_ms  # noqa: E402

INF = math.inf
WIDTH = 120  # of a line of a list of names: longer ones go on in the next
HITS_MAX = 4  # DGX_GE_ANIM_HITS, unless a game says another
DECLARATIONS = ("keys", "script", "label", "on", "group", "event", "param", "define", "table", "game", "pockets", "stack", "take")
# what an actor has besides its params: the type and the least and the most of it
FIELDS = {"x": ("int", -INF, INF), "y": ("int", -INF, INF), "vx": ("float", -INF, INF), "vy": ("float", -INF, INF), "now": ("float", 0, INF),
          "image": ("int", -1, 65534), "amount": ("int", 0, INF), "rotation": ("int", 0, 270)}
HIDDEN = ("image", "amount", "rotation")  # the fields .anim lets a param be named as
# the scripts that would read as commands of Tcl in a line of their own
TCL_WORDS = {"set", "incr", "if", "for", "foreach", "while", "proc", "return", "expr", "list", "my", "next", "self", "variable", "method",
             "constructor", "destructor", "destroy", "create", "new", "unexport", "export", "superclass", "tailcall"}

# what follows the word of a statement, as the assembler takes it; what is worked out in it is read later
MASK_WORD, MS = r"(?!(?:damage|event|recoil)(?:\s|$))\S+", r"\s+\d+(?:ms|s)"
SHAPES = {
    **dict.fromkeys(("define", "table", "param"), r"[A-Za-z_]\w*\s+\S.*"),
    **dict.fromkeys(("script", "label"), r"\w+"),
    **dict.fromkeys(("event", "keys"), r"\w+(\s*,\s*\w+)*"),
    **dict.fromkeys(("pockets", "stack", "dx", "dy", "signal", "sound", "press", "clear", "rotate", "tint", "velocity", "accel", "appear"), r"\S.*"),
    **dict.fromkeys(("set", "add"), r"(game_var\.)?\w+\s+\S.*"),
    **dict.fromkeys(("carry", "draw"), r"\w+[\s,]+\w+"),
    "on": r"(\w+)\s*:\s*(\w+)\s*->\s*(\w+)\s+(now|branch|end)",
    "take": r"on\s+(\w+)\s*:\s*((?:pockets(?:\s+draw\s+\w+)?|hand\s+\w+|search)(?:\s*,\s*(?:event|talk)\s+[^\s,]+)*)",
    "frame": r"\(.+\)\s*\S.*|\w+\s+\S.*",
    "goto": r"(\w+)(?:\s+if\s+(.+))?",
    "path": r"x\s*:\s*(.+,\s*y\s*:.+)",
    "steer": rf"({'|'.join(STEER)})\s+(\S.*)",
    "contact": rf"(on(\s+\w+)?|off)|\S+\s+off|\S+\s+({'|'.join(TOUCH_SIDES)})(\s+within\s+\S+)?(\s+(on|off)\s+\w+){{1,2}}(\s+first\s+within\s+\S+)?",
    "hit": rf"(\S+)\s+on((?:\s+{MASK_WORD})+)((?:\s+(?:damage|event|recoil)\s+\S+)*)",
    "release": r"\w+(\s+\S.*)?",
    "shoot": r"\w+\s+\w+(\s+\S.*)?",
    **dict.fromkeys(("stow", "go"), r"\w+"),
    "timer": rf"({'|'.join(TIMER_ACTIONS)})\s+\w+",
    "music": rf"volume\s+\d+%({MS})?|(?!volume(?:\s|$))\w+({MS})?",
    "tell": r"holder\s+\w+|cell\s+\S.*",
    "sense": r"(\w+)\s+within\s+(.+?)(\s+seen)?(?:\s+where\s+(.+?))?\s+into\s+(.+)",
}
KEYS_ACTION = r"stop|event\s+\w+|(signal|use)\s+\S.*"

# the precedence of the operators of expr of Tcl, the higher the tighter
PREC = {"?": 1, "||": 2, "&&": 3, "|": 4, "^": 5, "&": 6, "==": 7, "!=": 7, "in": 7, "<": 8, ">": 8, "<=": 8, ">=": 8,
        "<<": 9, ">>": 9, ">>>": 9, "+": 10, "-": 10, "*": 11, "/": 11, "%": 11, "unary": 12, "atom": 13}


class V:
    """
    An expression in Tcl: its text, the precedence of its top, its type (int, float, num: not known), the least and the
    most it can be, its value when it is known here, whether it is the same worked out twice (no dice in it), and
    whether a constant may be made of it (no functions).
    """

    def __init__(self, text, prec, kind, low=-INF, high=INF, value=None, pure=True, folds=False):
        self.text, self.prec, self.kind, self.low, self.high = text, PREC[prec], kind, low, high
        self.value, self.pure, self.folds = value, pure, folds
        self.bare = False  # a constant of the pack by its name: its value is not known here
        if value is not None:
            self.low = self.high = value

    def at(self, prec):
        return self.text if self.prec >= prec else f"({self.text})"

    def is_number(self):
        return re.fullmatch(r"-?(0[xX][0-9a-fA-F]+|\d+(\.\d+)?(e[-+]?\d+)?)", self.text) is not None

    def is_word(self):
        return self.is_number() or self.prec == PREC["atom"] and self.text[0] in "$["


def number(value):
    """A number worked out here as a text."""
    whole = float(value).is_integer() and abs(value) < 2 ** 31
    text = str(int(value)) if whole else f"{value:.9g}" if "." in f"{value:.9g}" or "e" in f"{value:.9g}" else f"{value:.1f}"
    return V(text, "atom" if value >= 0 else "unary", "int" if whole else "float", value=value, folds=True)


class Formula(Expr):
    """An expression of .anim, by the grammar of the assembler, whose tree keeps the names it was written with."""

    def __init__(self, text, translator, where, path=False):
        self.translator = translator
        self.named = {}  # the defines and the params it names -> what each is
        super().__init__(text, {}, {}, path, where)

    def name_in_brackets(self):
        self.take("(")
        name = self.take()
        self.take(")")
        return name

    def member(self):
        self.take(".")
        return self.take()

    def asked(self, what, text, kind, low=-INF, high=INF, pure=True):
        """What a command answers: not in a path, whose place Tcl works out by t, the params and the constants alone."""
        if self.allow_t:
            raise AnimError(f"{self.where}: {what} in a path: a path in Tcl reads t, params and constants, keep it in a param before")
        return ("text", V(text, "atom", kind, low, high, pure=pure))

    def atom(self):
        t, tok = self.translator, self.take()
        if tok == "(":
            node = self.choice()
            self.take(")")
            return node
        if re.fullmatch(r"0[xX][0-9a-fA-F]+", tok) and int(tok, 16) < 2 ** 31:
            return ("text", V(tok, "atom", "int", value=int(tok, 16), folds=True))
        if re.match(r"\.?\d", tok):
            value = int(tok, 16) if tok[:2] in ("0x", "0X") else float(tok)
            if tok.isdigit() and value < 2 ** 31:
                return ("text", V(str(int(value)), "atom", "int", value=int(value), folds=True))
            text = "0" + tok if tok.startswith(".") else tok + "0" if tok.endswith(".") else tok if "." in tok else f"{int(value)}.0"
            return ("text", V(text, "atom", "float", value=value, folds=True))
        after = self.peek()
        if tok == "in" and after == "(":
            self.take("(")
            name = self.take()
            self.take(",")
            value = self.choice()
            self.take(")")
            return ("in", name, value)
        if tok == "its" and after == ".":
            name = t.its_name(self.member(), self.where)
            return self.asked(f"its.{name}", f"[its {name}]", "float" if name in ("vx", "vy") else "int")
        if tok == "game" and after == ".":
            name = self.member()
            return self.asked(f"game.{name}", f"[game {name}]", "num")
        if tok == "game_var" and after == ".":
            name = self.member()
            return self.asked(f"game_var.{name}", f"$::game({name})", "int")
        if tok in t.tables and after == "[":
            self.take("[")
            index = self.choice()
            self.take("]")
            return ("table", tok, index)
        if tok in FUNCS and after == "(":
            self.take("(")
            args = [self.choice()]
            while self.peek() == ",":
                self.take()
                args.append(self.choice())
            self.take(")")
            if len(args) != FUNCS[tok]:
                raise AnimError(f"{self.where}: {tok} takes {FUNCS[tok]}")
            if tok == "rnd" and self.allow_t:
                self.asked("rnd", "", "int")
            return ("op", tok, args)
        if tok in t.consts:
            self.named[tok] = "define"
            return ("text", t.consts[tok])
        if tok in t.params:
            self.named[tok] = "param"
            return ("text", V(f"${t.params[tok]}", "atom", "int"))
        if after == "(" and tok in ("count", "timer", "axis", *KEY_HOW):
            name = self.name_in_brackets()
            asked = f"{tok}({name})"
            if tok == "count":
                return self.asked(asked, f"[pocket count {name}]", "int", 0, INF)
            if tok == "timer":
                return self.asked(asked, f"[timer ms {name}]", "int", -1, INF)
            if tok == "axis":
                return self.asked(asked, f"[key axis {name}]", "float", -1, 1)
            how = {"key": "held"}.get(tok, tok)
            return self.asked(asked, f"[key {how} {name}]", "int", 0, 1)
        if tok == "music":
            return self.asked(tok, "[music playing]", "int", -1, 255)
        if tok == "t" and self.allow_t:
            return ("text", V("$t", "atom", "float", 0, INF))
        if tok in FIELDS:
            node = self.asked(tok, f"${tok}", *FIELDS[tok])
            t.reads.add(tok)
            return node
        if tok in t.tables or not re.fullmatch(r"[A-Za-z_]\w*", tok):
            raise AnimError(f"{self.where}: '{tok}' is no number, define, param or function")
        # a constant of the pack, or a picture where a frame works one out
        v = V(f"${tok}", "atom", "int", folds=True)
        v.bare = True
        return ("text", v)


class Formulas:
    """The trees of Formula as texts of expr."""

    def __init__(self, translator, where, constant=False):
        self.translator, self.where, self.constant = translator, where, constant

    def todo(self, text):
        self.translator.todo(text, self.where)

    def of(self, node):
        if node[0] == "text":
            return node[1]
        if node[0] == "in":
            value = self.of(node[2])
            worked = node[2][0] == "op" and node[2][1] != "?"  # ?: gives one of two numbers as it is written
            if value.value is not None:
                found = value.value in self.translator.tables[node[1]]
                named = value.prec == PREC["atom"] and value.text[0] == "$" and value.text not in self.translator.hexes
                if value.kind != "int" or not (worked or named):  # 16, not 0x10
                    value = number(value.value)
                return V(f"{value.at(PREC['in'] + 1)} in ${node[1]}", "in", "int", value=int(found))
            text, pure = value.at(PREC["in"] + 1), value.pure
            if value.kind != "int":
                self.todo(f"in looks for {value.text} as it is written: 2.0 is not found where 2 is")
            elif not worked and ("0x" in value.text.lower() or any(name in value.text for name in self.translator.hexes)):
                text = f"{value.at(PREC['+'])} + 0"  # a sum is 16, not 0x10
            return V(f"{text} in ${node[1]}", "in", "int", 0, 1, pure=pure)
        if node[0] == "table":
            index = self.whole(self.of(node[2]))
            out = self.element(node[1], index)
            out.pure = index.pure
            return out
        op, args = node[1], [self.of(a) for a in node[2]]
        out = self.operator(op, args)
        if op != "rnd" and all(a.value is not None for a in args):
            value = self.worked_out(op, [a.value for a in args])
            out.value = out.low = out.high = int(value) if out.kind == "int" else value
        out.pure = out.pure and all(a.pure for a in args)
        out.folds = out.folds and all(a.folds for a in args)
        return out

    @staticmethod
    def worked_out(op, values):
        return Expr._calc({"field": "bitfield"}.get(op, op), values)

    # --- types and places ------------------------------------------------------------------------------------------

    @staticmethod
    def join(a, b):
        """The type of one of the two."""
        return a.kind if a.kind == b.kind else "num"

    @staticmethod
    def of_both(a, b):
        """The type of what is worked out of both."""
        return "int" if a.kind == b.kind == "int" else "float" if "float" in (a.kind, b.kind) else "num"

    @staticmethod
    def binary(op, a, b, kind, low=-INF, high=INF):
        return V(f"{a.at(PREC[op])} {op} {b.at(PREC[op] + 1)}", op, kind, low, high, folds=True)

    def whole(self, v):
        """A whole number of it, as .anim takes one for %, &, |, the bits and an index: cut toward zero."""
        if v.kind == "int":
            return v
        if v.is_number():
            return number(int(v.value))
        cut = [b if abs(b) == INF else int(b) for b in (v.low, v.high)]
        return V(f"int({v.text})", "atom", "int", *cut, value=None if v.value is None else int(v.value), pure=v.pure)

    def floated(self, v):
        """The same number with a point."""
        if re.fullmatch(r"-?\d+", v.text):
            return V(v.text + ".0", "atom" if v.text[0] != "-" else "unary", "float", value=v.value, folds=True)
        if self.constant:  # a constant folds no function
            return V(f"{v.at(PREC['*'])} * 1.0", "*", "float", v.low, v.high, v.value, v.pure, v.folds)
        return V(f"double({v.text})", "atom", "float", v.low, v.high, v.value, v.pure)

    def uncast(self, v, what, when=""):
        """A person is told when v, which .anim works out and Tcl does not, has dice in it."""
        if not v.pure:
            self.todo(f"{what}: .anim still cast the dice in it{when}, here they are not cast then, and every later cast is another")

    def unless_zero(self, v, a, b, what):
        """v, which is a divided by b, or 0 when b is 0, as in .anim: in Tcl that is an error."""
        if b.value == 0:
            self.uncast(a, f"{what} of {a.text} by 0")
            return number(0)
        if b.low > 0 or b.high < 0:
            return v
        if b.bare:
            self.translator.note(f"{b.text[1:]} is taken for a number above 0: in Tcl one that is not divides otherwise", self.where)
            return v
        if not b.pure:
            self.todo(f"{what} by {b.text}, dice in it: by 0 it was 0, in Tcl it is an error")
            return v
        self.uncast(a, f"{what} of {a.text} by {b.text}", " when that is 0")
        return V(f"{b.at(PREC['!='] + 1)} != 0 ? {v.at(PREC['?'])} : {'0' if v.kind == 'int' else '0.0'}", "?", v.kind, min(v.low, 0), max(v.high, 0), folds=v.folds)

    # --- the operators ---------------------------------------------------------------------------------------------

    def operator(self, op, args):
        if op in COMPARE or op in ("and", "or"):
            return self.binary({"and": "&&", "or": "||"}.get(op, op), *args, "int", 0, 1)
        if op in ("sin", "cos", "exp", "smoothstep"):
            low, high = {"sin": (-1, 1), "cos": (-1, 1), "exp": (0, INF), "smoothstep": (0, 1)}[op]
            return V(f"{op}({args[0].text})", "atom", "float", low, high)
        return {"+": self.plus, "-": self.minus, "*": self.times, "/": self.divided, "%": self.rest, "&": self.both_bits, "|": self.any_bits,
                "xor": self.other_bits, "neg": self.negative, "not": self.opposite, "?": self.choice, "min": self.least, "max": self.most,
                "abs": self.size, "sqrt": self.root, "rnd": self.dice, "bits": self.ones, "bit": self.one_bit, "field": self.field}[op](*args)

    def plus(self, a, b):
        return self.binary("+", a, b, self.of_both(a, b), a.low + b.low, a.high + b.high)

    def minus(self, a, b):
        return self.binary("-", a, b, self.of_both(a, b), a.low - b.high, a.high - b.low)

    def times(self, a, b):
        ends = [0 if 0 in (x, y) else x * y for x in (a.low, a.high) for y in (b.low, b.high)]  # 0 of an endless one is 0
        return self.binary("*", a, b, self.of_both(a, b), min(ends), max(ends))

    def divided(self, a, b):
        if "float" not in (a.kind, b.kind):
            if b.is_number():
                b = self.floated(b)
            else:
                a = self.floated(a)
        low = 0 if a.low >= 0 and b.low >= 0 else -INF
        return self.unless_zero(self.binary("/", a, b, "float", low), a, b, "division")

    def rest(self, a, b):
        a, b = self.whole(a), self.whole(b)
        above = b.low >= 0 or b.bare
        most = max(abs(b.low), abs(b.high)) - 1
        if a.low >= 0 and above:
            v = self.binary("%", a, b, "int", 0, min(a.high, most))
        else:  # of a number below 0 the rest is below 0 too in .anim, % of Tcl has the sign of the divisor
            v = V(f"int(fmod({a.text}, {b.text}))", "atom", "int", 0 if a.low >= 0 else -most, most)
        return self.unless_zero(v, a, b, "the rest of a division")

    @staticmethod
    def of_bits(op, a, b, low=-INF, high=INF):
        """An operator of bits, what it is of in parentheses: few remember that + goes before & and == too."""
        return V(f"{a.at(PREC['unary'])} {op} {b.at(PREC['unary'])}", op, "int", low, high, folds=True)

    def both_bits(self, a, b):
        a, b = self.whole(a), self.whole(b)
        tops = [v.high for v in (a, b) if v.low >= 0]
        return self.of_bits("&", a, b, *((0, min(tops)) if tops else ()))

    def any_bits(self, a, b, op="|"):
        a, b = self.whole(a), self.whole(b)
        top = INF if INF in (a.high, b.high) else (1 << max(int(a.high), int(b.high), 0).bit_length()) - 1
        return self.of_bits(op, a, b, *((0, top) if min(a.low, b.low) >= 0 else ()))

    def other_bits(self, a, b):
        return self.any_bits(a, b, "^")

    def negative(self, a):
        return V(f"-{a.at(PREC['unary'] + 1)}", "unary", a.kind, -a.high, -a.low, folds=True)

    def opposite(self, a):
        return V(f"!{a.at(PREC['unary'])}", "unary", "int", 0, 1, folds=True)

    def choice(self, c, a, b):
        return V(f"{c.at(PREC['?'] + 1)} ? {a.at(PREC['?'])} : {b.at(PREC['?'])}", "?", self.join(a, b), min(a.low, b.low), max(a.high, b.high), folds=True)

    def least(self, a, b):
        return V(f"min({a.text}, {b.text})", "atom", self.join(a, b), min(a.low, b.low), min(a.high, b.high))

    def most(self, a, b):
        return V(f"max({a.text}, {b.text})", "atom", self.join(a, b), max(a.low, b.low), max(a.high, b.high))

    def size(self, a):
        return V(f"abs({a.text})", "atom", a.kind, 0 if a.low <= 0 <= a.high else min(abs(a.low), abs(a.high)), max(abs(a.low), abs(a.high)))

    def root(self, a):
        """0 of a number below 0, as in .anim: in Tcl that is an error."""
        return V(f"sqrt({a.text})" if a.low >= 0 else f"sqrt(max(0, {a.text}))", "atom", "float", 0, INF)

    def dice(self, a):
        a = self.whole(a)
        return V(f"[rnd {self.word(a)}]", "atom", "int", 0, max(a.high, 0), pure=False)

    def ones(self, a):
        return V(f"bits({self.whole(a).text})", "atom", "int", 0, 32)

    def one_bit(self, n):
        n = self.whole(n)
        return self.within(n, 30, V(f"1 << {n.at(PREC['<<'] + 1)}", "<<", "int", 0, 1 << 30), "bit")

    def field(self, x, first, count):
        x, first, count = self.whole(x), self.whole(first), self.whole(count)
        if first.value is None or count.value is None:
            self.todo("field of places not known here: outside 0..31 it was 0, and so many bits as 31 or more were all there are")
            return V(f"({x.at(PREC['>>>'])} >>> {first.at(PREC['>>>'] + 1)}) & ((1 << {count.at(PREC['<<'] + 1)}) - 1)", "&", "int", 0, INF)
        if not 0 <= first.value <= 31 or count.value <= 0:
            self.uncast(x, f"field of {x.text}")
            return number(0)
        moved = V(f"{x.at(PREC['>>>'])} >>> {first.value}", ">>>", "int", 0, INF) if first.value else x
        if first.value + count.value >= 32:
            if not first.value and x.low < 0:
                self.todo(f"field of all the bits of {x.text}: one below 0 was a number above 2^31, and here is as it is")
            return moved
        mask = (1 << count.value) - 1
        return self.of_bits("&", moved, V(str(mask) if mask < 10 else hex(mask), "atom", "int"), 0, mask)

    def element(self, table, index):
        """A number of a table, 0 outside it."""
        values = self.translator.tables[table]
        v = V(f"[lindex ${table} {self.word(index)}]", "atom", "int", min(values), max(values))
        if index.value is not None:
            return V(v.text, "atom", "int", value=values[index.value]) if 0 <= index.value < len(values) else number(0)
        return self.within(index, len(values) - 1, v, f"{table}[...]")

    def within(self, n, most, v, what):
        """v, which is of the whole number n, when that is 0..most, else 0."""
        tests = [f"{n.at(PREC['<'] + 1)} {test}" for test, needed in ((">= 0", n.low < 0), (f"<= {most}", n.high > most)) if needed]
        if not tests:
            return v
        if not n.pure:
            self.todo(f"{what} of {n.text}, dice in it: outside 0..{most} it was 0, here it is not")
            return v
        return V(f"{' && '.join(tests)} ? {v.at(PREC['?'])} : 0", "?", "int", min(v.low, 0), max(v.high, 0))

    # --- words of commands -----------------------------------------------------------------------------------------

    @staticmethod
    def word(v, whole=False):
        """The word of a command: a number or a variable as it is, else [expr {...}]; whole: rounded, a half away from zero."""
        if whole and v.kind != "int":
            return str(half_away(v.value)) if v.is_number() else f"[expr {{round({v.text})}}]"
        return v.text if v.is_word() else f"[expr {{{v.text}}}]"


class Block:
    """A script or a label of the text: the lines of its method, and where it goes on, for what the whole text says of them."""

    def __init__(self, name, label, comments):
        self.name, self.label, self.comments = name, label, comments
        self.lines = []
        self.steps = []         # in order: ("hit", its line in lines), ("goto", target, always, its line), ("clear",) of the hits before
        self.active = set() if label else {name}   # the scripts an actor may be in as it runs this
        self.hits = False       # hits of the step may be said before it begins

    def last(self):
        """What its last statement does: goto, hold, or None: it runs on into the next."""
        what = self.steps[-1] if self.steps else ("",)
        return what if what[0] == "hold" or what[0] == "goto" and what[2] else None


class Translator:
    def __init__(self, text, cls, source):
        self.text, self.cls, self.source = text, cls, source
        self.notes = []          # what a person must know of the translation, for stderr
        self.todos = []          # the same of the statement being translated, for a comment before it
        self.comments = []       # the comments on lines of their own since the last statement, None a blank line
        self.title = []          # the comments of the whole text
        self.head = []           # the constants, with their comments
        self.events, self.games = [], []
        self.event_comments = []
        self.consts = {}         # name -> V
        self.hexes = set()       # those that may be written 0x10, $ before each: a list has 16
        self.tables = {}         # name -> its numbers
        self.params = {}         # name -> its name in Tcl
        self.initial = []        # the lines of the constructor
        self.reads = set()       # the fields of the actor the text reads
        self.blocks = []
        self.helpers = {}        # (arguments, lines) -> the name of the method made for a path or a sense
        self.declared = []       # the declarations after the class: (what, their lines)
        self.keys = []           # (names, [lines], comments): a line is (comments before it, what keys_line gives, that beside it)
        self.names = {}          # of a script or a label -> its name in Tcl
        self.group_names = {}    # the same of groups
        self.pieces = {}         # the same of the pieces of keys, those an include names
        self.exported = []       # methods a class does not export by itself
        self.taken = set()       # the names of methods and groups
        self.other = None        # the kind the statement being translated is about
        self.where = source      # the line being read

    # --- what a person is told -------------------------------------------------------------------------------------

    def note(self, text, where=None):
        told = f"{where or self.source}: {text}"
        if told not in self.notes:
            self.notes.append(told)

    def todo(self, text, where):
        self.todos.append(text)
        self.note(f"TODO: {text}", where)

    @staticmethod
    def comment(text):
        """
        The text of a comment as it may stand in a method: a brace without its pair or a \\ at the end would break the file.
        A brace after a \\ is no brace to Tcl already.
        """
        depth, parts = 0, re.findall(r"\\.|[^\\]|\\$", text)
        for c in parts:
            depth += (c == "{") - (c == "}")
            if depth < 0:
                break
        return re.sub(r"[\\\s]+$", "", "".join(f"\\{c}" if c in "{}" else c for c in parts) if depth else text)

    def flush(self):
        """The comments since the last statement as lines, a blank one where the text has it."""
        lines = ["" if c is None else f"# {self.comment(c)}" for c in self.comments]
        self.comments = []
        return lines

    def flush_todos(self):
        lines = [f"# TODO: {self.comment(t)}" for t in dict.fromkeys(self.todos)]
        self.todos = []
        return lines

    # --- the parts of a statement ----------------------------------------------------------------------------------

    @staticmethod
    def wrong(where):
        return AnimError(f"{where}: not a statement as the assembler of .anim takes it")

    def groups(self, word, text, where):
        """What follows a word, by its shape."""
        m = re.fullmatch(SHAPES[word], text)
        if not m:
            raise self.wrong(where)
        return m.groups()

    def parts(self, text, counts, where, spaces=False):
        """The parts of a list, as many as one of counts; spaces: with no comma in it, by spaces."""
        made = split_top(text) if "," in text or not spaces else text.split()
        if len(made) not in counts or not all(made):
            raise self.wrong(where)
        return made

    # --- expressions -----------------------------------------------------------------------------------------------

    def value(self, text, where, path=False):
        return Formulas(self, where).of(Formula(text, self, where, path).tree)

    def word(self, text, where, whole=False):
        return Formulas.word(self.value(text, where), whole)

    def words(self, texts, where):
        return " ".join(self.word(t, where) for t in texts)

    def constant(self, text, where):
        """A constant of Tcl, made of numbers, constants and operators alone: else worked out here, and the text it was."""
        v = Formulas(self, where, constant=True).of(Formula(text, self, where).tree)
        if v.folds:
            return v, ""
        if v.value is None:
            raise AnimError(f"{where}: '{text}': a constant in Tcl is made of numbers, constants and operators, with no function: write its value")
        return number(v.value), text

    def whole_constant(self, text, where):
        """A constant that is a whole number, rounded as .anim rounds: its word, and the text when the word does not say it."""
        v, said = self.constant(text, where)
        if v.kind == "int":
            return Formulas.word(v), said
        if v.value is None:
            raise AnimError(f"{where}: '{text}': a constant in Tcl is not rounded: write the whole number")
        return str(half_away(v.value)), "" if v.is_number() else text

    # --- names -----------------------------------------------------------------------------------------------------

    def event(self, name):
        if name not in self.events:
            self.events.append(name)
        return name

    def mask(self, text, where, word):
        """A mask: a number, a name of the pack as it stands, or what is worked out of defines."""
        if re.fullmatch(r"[A-Za-z_]\w*", text):
            if text not in self.consts:
                return text
            self.note(f"{word} takes {text} for the define: a mask of that name came first in .anim", where)
        v = self.value(text, where)
        if not v.folds:
            if v.value is None:
                raise AnimError(f"{where}: '{text}' must be a constant")
            v = number(v.value)
        return Formulas.word(v, True)

    def its_name(self, name, where):
        """
        What its or appear -with names, of the kind self.other. Of a kind of another file amount can be only a param, which
        has another name there once that kind is in Tcl.
        """
        if self.other == self.cls:
            return self.params.get(name, name)
        if name != "amount":
            return name
        self.todo("the param amount of the other kind is amount_ once that kind is in Tcl", where)
        return "amount_"

    def new_name(self, name):
        """The name, or one like it that no method and no group has."""
        made, n = name, 2
        while made in self.taken:
            made, n = f"{name}{n}", n + 1
        self.taken.add(made)
        return made

    def argument(self, name):
        """The name of an argument of a method, none of a param or a constant."""
        while name in self.params.values() or name in self.consts or name in self.tables:
            name += "_"
        return name

    def helper(self, name, arguments, lines):
        """A method a path or a sense is given, exported: the actor calls it. One for all that are the same."""
        key = arguments, tuple(lines)
        if key not in self.helpers:
            self.helpers[key] = self.exports(self.new_name(name))
        return self.helpers[key]

    def exports(self, method):
        if not method[0].islower():
            self.exported.append(method)
        return method

    def find_names(self):
        """The scripts, labels, groups and pieces of keys, before any line names one."""
        scripts, labels, groups, keys = [], [], [], []
        for number_, raw in enumerate(self.text.splitlines(), 1):
            word, _, rest = raw.split("#", 1)[0].strip().partition(" ")
            where = self.where = f"{self.source}:{number_}"
            if word in ("script", "label", "keys"):
                self.groups(word, rest.strip(), where)
            if word == "group":
                groups.append((rest.partition(":")[0].strip(), where))
            elif word == "script":
                scripts.append((rest.strip(), where))
            elif word == "label":
                labels.append((rest.strip(), where))
            elif word == "keys":
                keys.append([n.strip() for n in rest.split(",")])
        for name, where in scripts:
            made = name + "_" if name in TCL_WORDS else name
            self.names[name] = self.exports(self.new_name(made))
            if self.names[name] != name:
                why = f"{name} is a command of Tcl" if made != name else "another has that name"
                self.note(f"the script {name} is {self.names[name]} here, {why}: the names of the header follow", where)
        for name, where in groups:
            if name not in self.group_names:
                self.group_names[name] = self.new_name(name if name not in self.taken else name + "_")
                if self.group_names[name] != name:
                    self.note(f"the group {name} is {self.group_names[name]} here: a script has that name", where)
        for name, _ in labels:
            made = name[0].upper() + name[1:]
            self.names[name] = self.new_name(made if made not in self.taken else made + "_")
        named = set(self.group_names) | {n for n, _ in scripts}
        self.pieces = {names[0]: self.new_name(f"Keys_{names[0]}") for names in keys if len(names) == 1 and names[0] not in named}

    # --- the text --------------------------------------------------------------------------------------------------

    def translated(self):
        try:
            self.find_names()
            self.read()
            self.ends()
            self.hits_together()
            return self.written()
        except AnimError:
            raise
        except Exception as e:
            raise RuntimeError(f"{self.where}: an error of the translator, not of the text: {type(e).__name__}: {e}") from e

    def read(self):
        """Every line of the text, a statement each."""
        block, in_keys, begun = None, None, False
        for number_, raw in enumerate(self.text.splitlines(), 1):
            where = self.where = f"{self.source}:{number_}"
            line, _, beside = raw.partition("#")
            line, beside = line.strip(), beside.strip()
            if not line:
                self.comments.append(beside if "#" in raw else None)
                continue
            if not begun:
                begun = True
                self.first_comments()
            word, _, rest = line.partition(" ")
            rest = rest.strip()
            if in_keys is not None and word in KEYS_WORDS:
                in_keys.append((self.flush(), self.keys_line(line, where), self.comment(beside)))
                continue
            if word in SHAPES:
                self.groups(word, rest, where)
            if word in DECLARATIONS:
                in_keys = None
            if word == "keys":
                in_keys, block = [], None
                self.keys.append(([n.strip() for n in rest.split(",")], in_keys, self.flush() + self.beside(beside)))
            elif word in ("script", "label"):
                if block:
                    self.last_comments(block)
                block = Block(rest, word == "label", self.flush() + self.beside(beside))
                self.blocks.append(block)
            elif word in DECLARATIONS:
                self.declaration(word, rest, beside, where)
            elif block is None:
                raise AnimError(f"{where}: '{word}' outside a script")
            else:
                block.lines += self.flush()
                made = self.step(word, rest, where, block)
                self.enter(block, word, rest)
                block.lines += self.flush_todos() + made[:-1] + [made[-1] + self.after(beside)]

    def beside(self, text):
        return [f"# {self.comment(text)}"] if text else []

    def after(self, *texts):
        said = self.comment("; ".join(t for t in texts if t))
        return f"  ;# {said}" if said else ""

    def first_comments(self):
        """The paragraphs the text begins with, but the one its first statement follows, are of the whole."""
        while None in self.comments:
            at = self.comments.index(None)
            self.title += [f"# {self.comment(c)}" for c in self.comments[:at]] + [""]
            self.comments = self.comments[at + 1:]

    def last_comments(self, block):
        """Comments right after the last statement of a block, with a blank line after them, are of that block."""
        if None in self.comments[1:] and self.comments[0] is not None:
            at = self.comments.index(None)
            rest, self.comments = self.comments[at:], self.comments[:at]
            block.lines += self.flush()
            self.comments = rest

    def declaration(self, word, rest, beside, where):
        if word == "event":
            self.event_comments += self.flush() + self.beside(beside)
            for name in rest.split(","):
                self.event(name.strip())
        elif word == "game":
            self.event_comments += self.flush() + self.beside(beside)
            self.games += rest.split()
        elif word == "define":
            name, text = rest.split(None, 1)
            v, said = self.constant(text, where)
            self.head += self.flush() + self.flush_todos() + [f"const {name} {Formulas.word(v)}" + self.after(said, beside)]
            self.consts[name] = V(f"${name}", "atom", v.kind, v.low, v.high, v.value, folds=True)
            if v.text in self.hexes or not re.fullmatch(r"-?\d+|\$\w+", v.text):
                self.hexes.add(f"${name}")
        elif word == "table":
            name, text = rest.split(None, 1)
            values = [self.constant(v, where)[0].value for v in (split_top(text) if "," in text else text.split())]
            if None in values:
                raise AnimError(f"{where}: table {name}: a list of constants in Tcl is of numbers alone: write the value of the pack's constant")
            self.tables[name] = [half_away(v) for v in values]
            self.head += self.flush() + [f"const {name} {{{' '.join(map(str, self.tables[name]))}}}" + self.after(beside)]
        elif word == "param":
            name, text = rest.split(None, 1)
            made, said = self.whole_constant(text, where)
            self.params[name] = name + "_" if name in HIDDEN else name
            if name in HIDDEN:
                self.note(f"the param {name} is {name}_ here, {name} is of the actor: so must say the kinds that read its.{name} or give it "
                          "(appear ... with), and the names of the header follow", where)
            self.initial += self.flush() + self.flush_todos() + [f"set {self.params[name]} {made}" + self.after(said, beside)]
        else:
            self.declared.append((word, self.flush() + self.wrapped(self.rule(word, rest, where), self.after(beside))))

    def rule(self, word, rest, where):
        """A declaration after the class."""
        if word in ("pockets", "stack"):
            return [word, self.whole_constant(rest, where)[0]]
        if word == "group":
            name, _, members = rest.partition(":")
            members = [m.strip() for m in members.split(",") if m.strip()]
            return ["group", self.group_names[name.strip()]] + [self.names.get(m, m) for m in members]
        if word == "on":
            event, source, target, when = self.groups(word, rest, where)
            return ["on", self.event(event), self.source_of(source), self.names.get(target, target), when]
        event, does = self.groups(word, rest, where)
        how, *more = split_top(does)
        out = ["take", self.event(event)] + how.split()
        if "draw" in out[3:]:
            out[3] = "-draw"
        for part in more:
            what, name = part.split()
            out += [f"-{what}", self.event(name) if what == "event" else name]
        return out

    def source_of(self, name):
        """A group or a script by its name, the group first, as in .anim."""
        return self.group_names.get(name) or self.names.get(name, name)

    @staticmethod
    def wrapped(words, after=""):
        """The words of a declaration as lines."""
        lines = [words[0]]
        for w in words[1:]:
            if len(lines[-1]) + len(w) + 3 > WIDTH:
                lines[-1] += " \\"
                lines.append("   ")
            lines[-1] += " " + w
        # a comment beside a line that goes on would be a part of it
        return lines[:-1] + [lines[-1] + after]

    # --- the steps of a script -------------------------------------------------------------------------------------

    def step(self, word, rest, where, block):
        """A statement of a script as lines of its method."""
        args = rest.replace(",", " ").split()

        def w(text, whole=False):
            return self.word(text, where, whole)

        def given(texts, whole=False):
            """Values of a list: as it is written when they are numbers."""
            made = [w(t, whole) for t in texts]
            return made, all(re.fullmatch(r"-?[\d.]+", m) for m in made)

        def pair(text):
            """The two operands of a statement, by a comma when there is one."""
            return self.parts(text, (2,), where, spaces=True)

        if word in ("branch", "flip", "hold", "vanish"):
            return [word]
        if word == "keep":
            return ["world keep"]
        if word in ("dx", "dy", "signal", "sound"):
            return [f"{word} {w(rest, True)}"]
        if word == "frame":
            return [self.frame(rest, where, given)]
        if word in ("set", "add"):
            name, text = rest.split(None, 1)
            to = f"::game({name[9:]})" if name.startswith("game_var.") else self.params.get(name, name)
            return [f"{'set' if word == 'set' else 'incr'} {to} {w(text, True)}"]
        if word == "goto":
            target, condition = self.groups(word, rest, where)
            went = f"goto {self.names.get(target, target)}"
            return [f"if {{{self.value(condition, where).text}}} {{{went}}}" if condition else went]
        if word in ("velocity", "accel"):
            return [f"{word} {self.words(pair(rest), where)}"]
        if word == "rotate":
            m = re.fullmatch(r"(to\s+)?(.+)", rest)
            return [f"rotate {w(m.group(2))}" + (" -to" if m.group(1) else "")]
        if word == "path":
            x, y = self.parts(self.groups(word, rest, where)[0], (2,), where)
            made = [self.helper(f"{block.name}_{axis}", "t", [f"expr {{{self.value(text, where, path=True).text}}}"])
                    for axis, text in (("x", x), ("y", re.sub(r"^y\s*:\s*", "", y)))]
            return [f"path {' '.join(made)}"]
        if word == "steer":
            way, tail = self.groups(word, rest, where)
            _, before, link, after = STEER[way]
            m = re.fullmatch(rf"(.+?)\s+{link}\s+(.+)", tail)
            if not m:
                raise self.wrong(where)
            numbers = self.words(self.parts(m.group(1), (before,), where), where)
            if way == "wander":
                angle = self.params.get(m.group(2), m.group(2))
                return [f"set {angle} [steer wander {numbers} ${angle}]"]
            return [f"steer {way} {numbers} {self.words(self.parts(m.group(2), (after,), where), where)}"]
        if word == "masks":
            return [" ".join(["masks"] + [self.mask(a, where, word) for a in args])]
        if word == "contact":
            return [self.contact(rest.split(), where)]
        if word == "hit":
            mask, on, options = self.groups(word, rest, where)
            options = options.split()
            said = [f"-{what} {w(value, True) if what == 'damage' else self.event(value)}" for what, value in zip(options[::2], options[1::2])]
            return [" ".join(["hit", self.mask(mask, where, word)] + said + [self.mask(a, where, word) for a in on.split()])]
        if word == "carry":
            return [f"carry {args[0]} {args[1]}"]
        if word in ("release", "shoot"):
            named = 1 if word == "release" else 2
            parts = rest.split(None, named)
            numbers = [w(v) for v in pair(parts[named])] if len(parts) > named else []
            return [" ".join([word] + parts[:named] + numbers)]
        if word in ("draw", "stow"):
            return [f"pocket {word} {' '.join(args)}"]
        if word == "timer":
            return [f"timer {rest}"]
        if word == "music":
            return [self.music(args)]
        if word == "tint":
            return [f"tint {' '.join(w(v, True) for v in self.parts(rest, (3,), where))}"]
        if word == "tell" and args[0] == "cell":
            cell, event, *value = self.parts(rest[4:].strip(), (2, 3), where)
            return [" ".join(["cell tell", w(cell, True), self.event(event)] + [w(v, True) for v in value])]
        if word == "tell":
            return [f"tell holder {self.event(args[1])}"]
        if word == "go":
            return [f"go {rest}"]
        if word in ("press", "clear"):
            return [f"cell {word} {w(rest, True)}"]
        if word == "appear":
            return [self.appear(rest, where, given)]
        if word == "sense":
            return [self.sense(rest, where, block)]
        raise AnimError(f"{where}: no such statement '{word}'")

    def frame(self, rest, where, given):
        if rest.startswith("("):
            depth = 0
            for end, c in enumerate(rest):
                depth += (c == "(") - (c == ")")
                if depth == 0:
                    break
            if depth:
                raise self.wrong(where)
            formula = Formula(rest[1:end], self, where)
            for name, what in formula.named.items():
                self.note(f"frame takes {name} for the {what}: a picture of that name came first in .anim", where)
            return f"frame {Formulas.word(Formulas(self, where).of(formula.tree), True)} {self.word(without_ms(rest[end + 1:]), where, True)}"
        m = re.fullmatch(r"(\w+)\s+(.+?)(?:\s+at\s+(.+))?", rest)
        out = f"frame {m.group(1)} {self.word(without_ms(m.group(2)), where, True)}"
        if m.group(3):
            at, numbers = given(self.parts(m.group(3), (2,), where), True)
            out += f" -at {{{' '.join(at)}}}" if numbers else f" -at [list {' '.join(at)}]"
        return out

    def contact(self, words, where):
        if words[0] in ("on", "off"):
            return " ".join(["contact", words[0]] + [self.event(e) for e in words[1:]])
        if words[1] == "off":
            return f"contact unwatch {self.mask(words[0], where, 'contact')}"
        out = ["contact watch", self.mask(words[0], where, "contact"), words[1]]
        first = words[-1] if words[-3:-1] == ["first", "within"] else None
        for what, value in zip(words[2::2], words[3::2]):
            if what in ("on", "off"):
                out.append(f"-{what} {self.event(value)}")
            elif what == "within":
                out.append(f"-within {self.word(value, where, True)}")
            else:
                break
        return " ".join(out + ([f"-first {self.word(first, where, True)}"] if first else []))

    @staticmethod
    def music(words):
        def ms(text):
            return text[:-2] if text.endswith("ms") else str(1000 * int(text[:-1]))
        named = 2 if words[0] == "volume" else 1
        out = " ".join(["music"] + ([] if words[0] in ("stop", "volume") else ["play"]) + [n.rstrip("%") for n in words[:named]])
        return out + (f" -fade {ms(words[named])}" if len(words) > named else "")

    def appear(self, rest, where, given):
        body, *pairs = re.split(r"\s+with\s+", rest, maxsplit=1)
        kind, event, x, y, *left = self.parts(body, (4, 5), where)
        if left not in ([], ["left"]):
            raise self.wrong(where)
        out = f"appear {kind} {self.event(event)} {self.word(x, where)} {self.word(y, where)}" + (" -left" if left else "")
        if not pairs:
            return out
        given_to = [re.split(r"\s*=\s*", item, maxsplit=1) for item in split_top(pairs[0])]
        if not all(len(pair) == 2 and all(pair) for pair in given_to):
            raise self.wrong(where)
        names, values = zip(*given_to)
        self.other = kind
        names = [self.its_name(n, where) for n in names]
        values, numbers = given(values, True)
        listed = " ".join(f"{n} {v}" for n, v in zip(names, values))
        return out + (f" -with {{{listed}}}" if numbers else f" -with [list {listed}]")

    def sense(self, rest, where, block):
        kind, radius, seen, condition, into = self.groups("sense", rest, where)
        self.other = kind
        arguments = [self.argument(a) for a in ("found", "dx", "dy")]
        outs, copies = [], []
        for item in split_top(into):
            name, is_copy, text = (t.strip() for t in item.partition("="))
            to = self.params.get(name, name)
            if not name or is_copy and (name == "_" or not text) or not is_copy and (copies or len(outs) == 3):
                raise self.wrong(where)
            if is_copy:
                copies.append(f"    set {to} {self.word(text, where, True)}")
            elif name != "_":
                outs.append(f"set {to} ${arguments[len(outs)]}")
            else:
                outs.append(None)
        lines = [o for o in outs if o] + ([f"if {{${arguments[0]} >= 0}} {{"] + copies + ["}"] if copies else [])
        out = ["sense", "where" if condition else "find", kind, self.word(radius, where)]
        if condition:
            out.append(self.helper(f"{block.name}_fits", "", [f"expr {{{self.value(condition, where).text}}}"]))
        out.append(self.helper(f"{block.name}_found", " ".join(arguments), lines))
        return " ".join(out + ["-seen"] * bool(seen))

    # --- the rules of keys -----------------------------------------------------------------------------------------

    def keys_line(self, line, where):
        """(actions, condition, what a person must look at) of a line, or (piece,) of an include; an action None is a stop."""
        word, _, rest = line.partition(" ")
        if word == "include":
            if rest.strip() not in self.pieces:
                raise AnimError(f"{where}: include {rest.strip()}: no piece of the rules of keys has that name")
            return (rest.strip(),)
        m = re.fullmatch(r"(.*?)\s+if\s+(.+)", line)
        done = []
        for part in split_top(m.group(1) if m else line):
            if not re.fullmatch(KEYS_ACTION, part):
                raise self.wrong(where)
            what, _, operand = part.partition(" ")
            done.append(None if what == "stop" else f"send {self.event(operand.strip())}" if what == "event"
                        else f"signal {self.word(operand, where, True)}" if what == "signal" else "key use " + " ".join(operand.replace(",", " ").split()))
        condition = self.value(m.group(2), where).text if m else None
        return done, condition, self.flush_todos()

    def stops(self, piece):
        """Whether a piece may end the rules."""
        lines = next(lines for names, lines, _ in self.keys if names == [piece])
        return any(self.stops(line[0]) if len(line) == 1 else None in line[0] for _, line, _ in lines)

    def keys_method(self, names, lines, comments):
        piece = names[0] in self.pieces and len(names) == 1
        stop, body = "return 1" if piece else "return", []
        for before, line, beside in lines:
            body += before
            if len(line) == 1:
                called = f"my {self.pieces[line[0]]}"
                made = [f"if {{[{called}]}} {{{stop}}}" if self.stops(line[0]) else called]
            else:
                actions, condition, todos = line
                body += todos
                actions = [stop if a is None else a for a in actions]
                made = [f"if {{{condition}}} {{{'; '.join(actions)}}}"] if condition else ["; ".join(actions)]
                if condition and len(made[0]) + 8 > WIDTH:
                    made = [f"if {{{condition}}} {{"] + [f"    {a}" for a in actions] + ["}"]
            body += made[:-1] + [made[-1] + self.after(beside)]
        if piece and self.stops(names[0]):
            body.append("return 0")
        return comments, self.pieces[names[0]] if piece else self.new_name(f"keys_{names[0]}"), body

    # --- what is of the whole text ---------------------------------------------------------------------------------

    def enter(self, block, word, rest):
        """What a statement does to where the script goes on and to the hits of the step."""
        at = len(block.lines)
        if word == "goto":
            block.steps.append(("goto", rest.split()[0], len(rest.split()) == 1, at))
        elif word == "hold":
            block.steps.append(("hold",))
        elif word == "hit":
            block.steps.append(("hit", at))
        else:
            block.steps.append(("clear",) if word in ("frame", "masks") else ("step",))

    def flows(self):
        """Every way from a block into another that keeps the script the actor is in: (block, the count of its steps till then, block)."""
        by_name = {b.name: b for b in self.blocks}
        for k, b in enumerate(self.blocks):
            for i, s in enumerate(b.steps):
                if s[0] == "goto" and s[1] in by_name and by_name[s[1]].label:
                    yield b, i, by_name[s[1]]
            if not b.last() and k + 1 < len(self.blocks):
                yield b, len(b.steps), self.blocks[k + 1]

    def ends(self):
        """The end of every method: a script begins again there by itself, so a goto to it is not written."""
        flows, more = list(self.flows()), True
        while more:
            more = False
            for b, _, to in flows:
                if not b.active <= to.active:
                    to.active |= b.active
                    more = True
        for k, b in enumerate(self.blocks):
            last = b.last()
            if last and last[0] == "goto" and b.active == {last[1]} and len(b.steps) > 1:
                at = last[3]
                b.lines[at:at + 1] = [f"# {c}" for c in b.lines[at].split("  ;# ")[1:]]
            elif not last and k + 1 < len(self.blocks):
                b.lines.append(f"tailcall my {self.names[self.blocks[k + 1].name]}")
            elif not last:
                # past the end of its code an actor of .anim runs into the code of keys and take, or stands there and takes no
                # transition that waits for an end
                self.note(f"TODO: the script {b.name}, the last, ends with no goto and no hold: see where it is to go")
                b.lines += ["# TODO: the script ended with no goto and no hold: see where it is to go", "hold"]

    def hits_together(self):
        """Hits said apart in one step: in .anim the later took the place of the earlier, in Tcl all of a step go together."""
        flows, more = list(self.flows()), True

        def after(b, count):
            said = b.hits
            for s in b.steps[:count]:
                said = s[0] == "hit" or said and s[0] != "clear"
            return said

        while more:
            more = False
            for b, count, to in flows:
                if after(b, count) and not to.hits:
                    to.hits = more = True
        for b in self.blocks:
            told, i = [], 0
            while i < len(b.steps):
                end = i
                while end < len(b.steps) and b.steps[end][0] == "hit":
                    end += 1
                if end > i:
                    if after(b, i):
                        told.append((b.steps[i][1], "the hits said before in this step were over with these in .anim: here they stay, and go together"))
                    if end - i > HITS_MAX:
                        told.append((b.steps[i][1], f"{end - i} hits at once: an actor has {HITS_MAX}, unless the game's build gives it more"))
                i = max(end, i + 1)
            for at, text in reversed(told):
                b.lines.insert(at, f"# TODO: {text}")
                self.note(f"TODO: {text} ({b.name})")

    # --- the file --------------------------------------------------------------------------------------------------

    @staticmethod
    def method(name, arguments, lines, comments=()):
        line = f"method {name} {{{arguments}}} {{{''.join(lines)}}}"
        if not lines or lines[0].startswith("expr ") and len(line) + 4 <= WIDTH:
            return [line]
        return ["", *comments] + [f"method {name} {{{arguments}}} {{"] + [f"    {line}" if line else "" for line in lines] + ["}"]

    def written(self):
        body = []
        if self.params:
            body += self.wrapped(["variable"] + list(self.params.values()))
        if self.reads:
            body += self.wrapped(["variable"] + sorted(self.reads))
        if self.params:
            body += ["constructor {} {"] + [f"    {line}" if line else "" for line in self.initial] + ["}"]
        for b in self.blocks:
            body += self.method(self.names[b.name], "", b.lines, b.comments)
        for (arguments, lines), name in self.helpers.items():
            made = self.method(name, arguments, lines)
            body += made if made[0] == "" or body[-1].startswith(f"method {name.rpartition('_')[0]}_") else [""] + made
        rows = []
        for names, lines, comments in self.keys:
            comments, name, made = self.keys_method(names, lines, comments)
            body += self.method(name, "", made, comments)
            if name not in self.pieces.values():
                rows += self.wrapped(["keys", name] + [self.source_of(n) for n in names])
        if self.exported:
            body += [""] + self.wrapped(["export"] + self.exported)
        out = [f"# {self.cls}: translated from {self.source} by tools/dgx_ge_anim_tcl.py", ""] + self.first_lines()
        out += ["", f"oo::class create {self.cls} {{"] + [f"    {line}" if line else "" for line in body] + ["}", ""]
        # Tcl takes a group before the rules that name it, .anim wherever it stands
        out += [line for groups in (True, False) for what, lines in self.declared if (what == "group") == groups for line in lines]
        out += self.flush() + rows
        text = "\n".join(line.rstrip() for line in out) + "\n"
        return re.sub(r"\n{3,}", "\n\n", re.sub(r"\{\n\n+", "{\n", text)).rstrip("\n") + "\n"

    def first_lines(self):
        """What stands before the class: the comments of the whole, the events, the questions, the constants."""
        out = self.title + self.event_comments
        for what, names in (("event", self.events), ("game", self.games)):
            if names:
                out += self.wrapped(["enum", what] + names)
        return out + self.head


def translate(text, cls, source):
    """The text of a kind in Tcl, the class cls, and what a person must know of it, a line each; source: its file, for both."""
    t = Translator(text, cls, source)
    return t.translated(), t.notes


def main():
    from dgx_ge_dialog_tcl import translate_dialog, translate_tiles

    ap = argparse.ArgumentParser(description="An animation of DGX-GE (.anim), a dialog (.dlg) or the expressions of the tiles of a document (.json) "
                                 "translated into Tcl")
    ap.add_argument("anim", metavar="file", help="an animation, or <name>.dlg, or <document>.json")
    ap.add_argument("-o", "--output", help="the file to write (none: to the standard output)")
    ap.add_argument("--class", dest="cls", help="the name of the class of an animation, which is the kind's in the pack (none: the file's, in capitals)")
    a = ap.parse_args()
    source = os.path.basename(a.anim)
    with open(a.anim, encoding="utf-8") as f:
        text = f.read()
    try:
        if source.endswith(".dlg"):
            made, notes = translate_dialog(text, source)
        elif source.endswith(".json"):
            doc = json.loads(text)
            notes = translate_tiles(doc, source)
            spaces = re.search(r"\n( +)", text)
            made = json.dumps(doc, ensure_ascii=False, indent=len(spaces[1]) if spaces else None) + "\n" * text.endswith("\n")
        else:
            made, notes = translate(text, a.cls or re.sub(r"\W", "_", source.rsplit(".", 1)[0]).upper(), source)
    except (AnimError, RuntimeError, json.JSONDecodeError) as e:
        sys.exit(str(e))
    for note in notes:
        print(note, file=sys.stderr)
    if a.output:
        with open(a.output, "w", encoding="utf-8") as f:
            f.write(made)
    else:
        sys.stdout.write(made)


if __name__ == "__main__":
    main()
