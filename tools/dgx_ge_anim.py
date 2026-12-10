"""
The assembler of animations of DGX-GE: scripts of frames and the rules of
passing between them, from text into the blob dgx_ge_anim.c runs (see
include/dgx_ge_anim.h).

The language, a statement a line, '#' to the end of a line is a comment:

    event hit, jump, stop           the events, in this order; more lines add more
    param hp 3                      a number every actor keeps for itself, and what it starts with
    pockets 6                       places for things a character has (dgx_ge_pockets.h)
    stack 10                        how many things of this kind go into one place (none: 1)
    table chance 75 100 75 50       constant numbers, read by index in expressions: chance[skill]
                                    (0 outside the table); declared before they are read
    game distance sees              questions to the game, by number in this order: game.distance in expressions,
                                    the game's answer at the moment of the step (dgx_ge_expr_ask)
    (the game's variables are the pack's, Pack.add_variable: game_var.score in expressions, the engine's store of
    them as it is at the moment of the step, dgx_ge_game_vars; none is declared here)

    script stand                    an entry point: a row of the matrix
        set action 0                a param of the actor given a value
        add hp -1                   a param changed by so much (it stops at the ends of 16 bits)
        set game_var.volume 3       a variable of the game (Pack.add_variable) given a value, worked out now;
        add game_var.score 10       changed by so much (both stop at the ends of 32 bits, as params): the game
                                    is told (DGX_GE_ANIM_VAR); goto best if game_var.score > 1000 reads one
        frame KID_415 83ms          a picture for a time: a name of the pack, or a number the game draws by
        frame KID_416 83ms at 2,-1  the picture moved from the actor: forward, down
        frame none 100ms            nothing shown for a time (the actor's picture -1: hidden)
        frame (DAGGERS_1 + amount - 1) 1000ms   the picture worked out now, an expression in
                                    parentheses (pictures of the pack are names in it); amount:
                                    how many the actor is, a stack lying
        frame none (speed)ms        the time an expression too, worked out as the frame begins (a step of
                                    the speed it has then): below 1 it is 1 ms, above 65535 it is 65535;
                                    of constants it is a number, as always (frame KID_415 TICK_MS)
        dx 3                        move forward (back when negative), pixels
        dy -2                       move down (up when negative)
        flip                        turn round (mirrored: facing the other way than its pictures)
        rotate 90                   turned by so many degrees clockwise (anticlockwise when negative), an expression:
                                    to the nearest multiple of 90 (a half away from zero: 45 is 90, -45 is -90), round
                                    the circle (-90 is 270); rotate to 180: into that turn (rotate to (dir * 90), rotate
                                    to game_var.facing). The picture is drawn so, and everything said in the actor's
                                    axes turns with it: x forward, y down of its pictures (dx, dy, velocity, accel, a
                                    path, frame ... at, points, masks, front and back, sense); the scene does not.
                                    rotation: the turn now, 0, 90, 180 or 270 (goto up if rotation == 270)
        velocity 40 0               pixels a second, x forward
        accel 0 300                 pixels a second a second
        signal 3                    tell the game, 0..255
        sound 1                     a sound, 0..255
        music theme                 a music of the pack for the game to play (Pack.add_music; the same one
                                    playing goes on); music stop: none; music theme 500ms: the one playing
                                    fades out over 500 ms, then theme comes in as long (music stop 1s too)
        music volume 30% 500ms      the music's level by design, of its volume (the player's), reached over
                                    the time (none: at once); music volume 100% 500ms: back
        tint 1, 0xFF40C0, 70        a tint of the game's frame, for the game (dgx_ge_frame_said): a layer 0..2
                                    (the layers mix one over another; the last, 3, is the transitions'), the
                                    color 0xRRGGBB and how much of it 0..255, expressions; tint 1, 0, 0: none
        goto waiting if music >= 0  music: the music playing now, its number, -1 none (the game gives
                                    its output of sounds, dgx_ge_expr_sound): wait for one to end
        masks 0 2                   the masks of collisions active from now, 0..15; a mask, here as in contact
                                    and hit, may be named as the pack names it (masks BODY TIP, as in its meets)
        carry hand SWORD_3          what is held at a point of the pictures from now (none: nothing):
                                    a frame of what is in the hand, as the hand moves
        contact on landed           look for contacts with the terrain (off: not); an event named is sent
                                    to the actor at the moment of one, put where it touched
        contact 1 below on landed off fell   a mask watched: whether it touches anything solid on that side (inside,
                                    below, above, left, right, beside (either side), front, back by the way it
                                    faces, any), within so
                                    many points (within 2; 1 unless said; 0: only inside): the first event at the moment it
                                    touches, the other at the moment it lets go (either alone will do: on landed,
                                    or off fell); contact 1 off: watched no more; ... off fell first within 8:
                                    begun with nothing within 8 points on that side, the off event at once (a
                                    frame that needs a floor begun over nothing: a fall)
        tell holder drank_wine      an event for the one holding this actor (a pot drunk), sent on by the game
        tell cell 451, loosened, 3  the world of the map, the game's to do (rules of a map, mostly): a cell of
                                    it (as dgx_ge_cells counts them) told an event, its own param given the value
        press 720                   a button in a cell of the map pressed as if trodden on (its links fire)
        clear 421                   what lies in a cell of the map gone
        appear KID, mouse_go, 200, 55, left   an actor of a kind (an animation of the pack) comes at x, y, facing left or
                                    not, told an event (its matrix: its script); where it lives is the game's (PoP:
                                    the room of the player; a crowd, dgx_ge_crowd.h: the crowd)
        vanish                      the actor is gone from the game (the game takes it away)
        goto turn if x < 166        x, y: where the actor is now, points of the scene (not forward, unlike vx)
        shoot hand ARROW 300 0      a shot of a kind (an animation of the pack) from a point, pixels a second,
                                    x forward: the game is told (dgx_ge_shots.h fires it); one with pockets
                                    shoots one of the kind out of them, none there: none shot
        draw hand SWORD             one thing of a kind out of the pockets into the hand at a point
        stow hand                   what is held at a point into the pockets
        keep                        the world keeps the actor as it is in this script (a sword lying; not
                                    the shards of a pot): newer things do not take its place
        goto noknife if count(DAGGER) == 0   go there only when the expression is not 0;
                                    count(KIND): how many of a kind are in the pockets
        set drunk now + 10          now: the moment of the step, seconds of the clock of the game
        goto lost if timer(clock) >= 3600000   timer(NAME): milliseconds from the start of a timer of the game
                                    (dgx_ge_timers.h; -1 when it is not going)
        velocity axis(lx) * 120, 0  axis(NAME): an axis of the player's pad (dgx_ge_input.h) at the moment of
                                    the step: lx ly rx ry -1..1, the triggers lt rt 0..1; not in a path
        goto leap if key(fwd) and pressed(a)   a button of the same input, 1 or 0: key() held, fresh() held and not
                                    used by a move (use, below), pressed() went down since the last look; the names
                                    of a pad (left right up down a action b x y start select home lb rb lt rt l3 r3)
                                    and fwd, back: the arrow the actor faces, the one behind it; tap: the pointer, a
                                    finger on the display (pressed(tap): it touched since); not in a path
        goto lies if in(down_pictures, image)   image: the picture the actor shows now (-1 none);
                                    in(TABLE, value): 1 when the value is one of the table's numbers
        timer start bomb            a timer of the pack (pack.add_timer) started, its owner the one whose script
                                    this is (an actor, a life of a cell, the rules): its event comes back to it;
                                    timer stop, hold (its time stands), go (on from where it stood)
        release hand 120 -60        let go what is held at the point, at this velocity (pixels a second,
                                    x forward; none given: 0 0): the game is told (a release) and
                                    makes of it what it is, from where the point is
        hit 2 on 1 damage 3 event hurt   what mask 2 does when it meets mask 1 (or several:
                                    on 1 3) of another: the damage the game takes off, an
                                    event for the one met, recoil <event> for this one;
                                    lines of hit one after another go together; they hold
                                    until the next masks or hit, or another script
        branch                      a transition waiting for a branch point is taken here
        hold                        stay on the last frame
        goto runcycle               go on there: a label, or a script (then the actor is in it)
    label runcycle                  a place to go to, inside the script above it

    group air: jump, fall           a name for scripts, for the rules below

    on hit: air -> knocked now      for every script of the group: at once
    on stop: run -> stopping branch at the next branch point (or the end)
    on jump: stand -> leap end      where the script would go on to another or hold

    take on taken: pockets draw hand, event pickup_sword, talk FOUND_SWORD
                                    what is done with one of this kind taken by that event (its taker's hit
                                    sent it): pockets (into the taker's, as many of a stack as go; draw <point>:
                                    one into its hand there), hand <point> (held there), search (what it holds
                                    shown by the game); event: told to the taker; talk: a dialog of the pack added
                                    to the pack (before, or after: the pack numbers it then), the game starts it
                                    (dgx_ge_take)
    keys alive                      a piece of keys rules (one name, no script or group): put in by include
        stop if dead
    keys stand, run                 the keys rules of these scripts (or groups), looked at once a tick by
        include alive               dgx_ge_actor_control, line by line: what a line does by commas, if a
        signal 7 if pressed(select) condition (none: always); event <name> (at once, by the matrix), use
        event jump, use up fwd, stop if fresh(fwd) and fresh(up)    <buttons> (of those held: not fresh until
                                    let go; arrows: the four), signal <n>, stop (no line after it); a line
                                    without stop goes on to the next. A line is of the rules while its word
                                    is one of theirs (event too: the events are declared before the rules)

The rules fill a matrix, script by event, and nothing else: no rule is above
another and their order means nothing. A cell two rules give different
answers is an error, so is a script named twice in one rule. There is no
"every script" and no "all but": a script reacts to an event only where it is
named, by itself or in a group, so one forgotten does nothing, which can be
seen, instead of doing the wrong thing, which cannot.

A script that comes to its last line goes on into the next script: end it with
goto or hold.

Params are the state of an actor the game keeps in the actor: lives, what it
is doing. The engine only keeps them and lets scripts set them; what they mean
is the game's. A param holds a whole number of 32 bits; the value it starts
with is -32768..32767, so is a constant of set or add kept in its step; one
beyond, up to 2^24 (exact as a float), is kept as an expression.
"""

import math
import re
import struct
from collections import namedtuple

MAGIC = 0x4E414744  # "DGAN"
VERSION = 13
WHEN_GROUP = 0x80  # a rule of the blob whose source is a group (its number among those kept), not a script
PARAMS_MAX = 255  # the blob; the runtime keeps DGX_GE_ANIM_PARAMS of them an actor

OP = {
    "FRAME": 1, "FRAME_AT": 2, "DX": 3, "DY": 4, "FLIP": 5, "SET": 6, "VELOCITY": 7, "ACCEL": 8,
    "GOTO": 9, "SCRIPT": 10, "BRANCH": 11, "HOLD": 12, "SIGNAL": 13, "SOUND": 14, "MASKS": 15, "ADD": 16,
    "PATH": 17, "VELOCITY_X": 18, "ACCEL_X": 19, "SET_X": 20, "ADD_X": 21, "CONTACT": 22, "HITS": 23, "CARRY": 24, "RELEASE": 25, "TELL": 26, "SHOOT": 27,
    "STOW": 28, "DRAW": 29, "GOTO_IF": 30, "KEEP": 31, "FRAME_X": 32, "TIMER": 33, "CELL": 34, "PRESS": 35, "CLEAR": 36,
    "APPEAR": 37, "VANISH": 38, "CONTACT_MASK": 39, "SENSE": 40, "STEER": 41, "APPEAR_WITH": 42, "CONTACT_FIRST": 43,
    "FRAME_MS": 44,
    "MUSIC": 45, "MUSIC_LEVEL": 46, "SET_VAR": 47, "ADD_VAR": 48, "ROTATE": 49, "ROTATE_X": 50,
    "TINT": 51,
}
ROTATE_TO = 4  # the bit of ROTATE and ROTATE_X: into the turn, not by it
TINT_LAYERS = 4  # of the frame (DGX_GE_TINT_LAYERS): tint takes the first ones, the last is the transitions'
MUSIC_STOP = 255  # music stop: the number of no music
# the ways of steer: its number, how many numbers before to/from (speed, force[, radius or spread]), the word, how many after it
STEER = {"seek": (0, 2, "to", 2), "flee": (1, 2, "from", 2), "arrive": (2, 3, "to", 2), "pursue": (3, 2, "to", 4),
         "evade": (4, 2, "from", 4), "wander": (5, 3, "angle", 1)}
TOUCH_SIDES = {"inside": 1, "below": 2, "above": 4, "left": 8, "right": 16, "front": 32, "back": 64, "beside": 24, "any": 31}
TIMER_ACTIONS = ("start", "stop", "hold", "go")

# an expression in the blob: its length, then its steps for a stack, numbers as float32
EXPR = {"num": 1, "param": 2, "t": 3, "+": 4, "-": 5, "*": 6, "/": 7, "neg": 8,
        "min": 9, "max": 10, "abs": 11, "sin": 12, "cos": 13, "sqrt": 14, "exp": 15, "vx": 16, "vy": 17, "field": 18,
        "<": 19, "<=": 20, ">": 21, ">=": 22, "==": 23, "!=": 24, "and": 25, "or": 26, "not": 27, "now": 28, "count": 29, "amount": 30,
        "%": 31, "&": 32, "|": 33, "rnd": 34, "timer": 35, "?": 36, "x": 37, "y": 38, "smoothstep": 39,
        "xor": 40, "bits": 41, "bit": 42, "bitfield": 43, "table": 44, "its": 45, "game": 46,
        "and_then": 47, "or_else": 48, "truth": 49, "if_not": 50, "jump": 51, "axis": 52, "music": 53, "game_var": 54,
        "rotation": 55, "key": 56, "image": 57, "in": 58}
COMPARE = ("<", "<=", ">", ">=", "==", "!=")
VELOCITY_NAMES = ("vx", "vy")  # the velocity of the actor now, points a second, x forward
POSITION_NAMES = ("x", "y")    # where the actor is now, points of the scene (x not forward: as it stands in the scene)
FUNCS = {"min": 2, "max": 2, "abs": 1, "sin": 1, "cos": 1, "sqrt": 1, "exp": 1, "rnd": 1, "smoothstep": 1,
         "xor": 2, "bits": 1, "bit": 1, "field": 3}
FUNC_OPS = {"field": "bitfield"}  # a name of the language whose step is named otherwise ("field" is the step of a word's field)
UNFOLDED = ("rnd",)  # never worked out at assembly: the dice of the game, cast anew every time
AXES = ("lx", "ly", "rx", "ry", "lt", "rt")  # axis(NAME): the axes of a pad in the order of DGX_GE_AXIS_* (dgx_ge_input.h)
# the buttons of a pad by their names and the numbers of their bits (DGX_GE_KEY_*, as dgx_ge_key_named names them, but
# for back: here the arrow back, by the way the actor faces, as fwd is the arrow forward; the button BACK is select)
KEYS = {"left": 0, "right": 1, "up": 2, "down": 3, "action": 4, "a": 4, "start": 5, "select": 6, "b": 7, "x": 8, "y": 9,
        "home": 10, "lb": 11, "rb": 12, "lt": 13, "rt": 14, "l3": 15, "r3": 16, "tap": 29, "fwd": 30, "back": 31}
# tap: the pointer, a finger on the display (key, fresh: down; pressed: went down); no button: use takes it not
KEY_HOW = {"key": 0, "fresh": 1, "pressed": 2}  # key(): held; fresh(): held and not used by a move; pressed(): went down this tick
ARROWS = (0, 1, 2, 3)
WORDS = ("and", "or", "not", "its", "game", "game_var")  # of the language: no name may be one
# what its. names beyond the params of the one a sense found, by what it is: a body (an actor) or a cell
ITS_BODY = {"vx": 0xF0, "vy": 0xF1, "image": 0xF2, "script": 0xF3, "flip": 0xF4, "rotation": 0xF8}
ITS_CELL = {"tile": 0xF5, "mod": 0xF6, "cell": 0xF7}
STACK_MAX = 16  # the runtime's stack of an expression

# talks: the talks of take named by a blob not known when the text was made (a dialog the pack adds later): (where in the
# blob the u16 of its number lies, its name), for the pack to write the number in once it knows it (Pack.add_dialog)
Assembled = namedtuple("Assembled", "blob scripts events params games talks", defaults=((), ()))
WHEN = {"now": 0, "branch": 1, "end": 2}


class AnimError(Exception):
    pass


def _int(text, low, high, where):
    try:
        v = int(text, 0)
    except ValueError:
        raise AnimError(f"{where}: not a number: {text}")
    if not low <= v <= high:
        raise AnimError(f"{where}: {v} is not within {low}..{high}")
    return v


def split_top(text, sep=","):
    """Split at the separators outside parentheses."""
    parts, depth, start = [], 0, 0
    for i, c in enumerate(text):
        if c == "(":
            depth += 1
        elif c == ")":
            depth -= 1
        elif c == sep and depth == 0:
            parts.append(text[start:i])
            start = i + 1
    parts.append(text[start:])
    return [p.strip() for p in parts]


class Expr:
    """
    An expression of numbers, defines, params of the actor and, in a path, t
    (seconds from its start): + - * / ( ) and min, max, abs, sin, cos, sqrt,
    exp; comparisons < <= > >= == != and and, or, not, which give 1 or 0;
    % & | of whole numbers; c ? a : b (a where c is not 0, else b; below all
    the rest). and, or and ?: are lazy, as in C: the part not needed is not
    worked out (rnd in it casts no dice). Bits of whole numbers: xor(a, b), bits(x) (how many ones),
    bit(n) (2^n), field(x, first, count). A constant table: name[index].
    One of constants alone is worked out here.
    """

    def __init__(self, text, defines, params, allow_t, where, fields=None, actor=True, kinds=None, timers=None, tables=None, its=None, games=None,
                 game_vars=None):
        """
        kinds: names of kinds (animations of the pack) to their numbers, for count(KIND).
        timers: the names of the pack's timers, for timer(NAME): known names keep their numbers, new ones are added.
        fields: names of bits of the words the caller gives (a cell of tiles: 0 its modifier, 1 its variant): (word, first, bits).
        tables: the constant tables of the animation by name: (their offset after the code, their values).
        its: in a sense, what its.<name> may be: {name: number} (the params of the kind looked for, and ITS_BODY or ITS_CELL).
        games: the questions to the game the animation declares (game.<name>), in order: their numbers.
        game_vars: the game's variables (Pack.add_variable: game_var.<name>), in order: their numbers; None where they are
        not read (a piece of a tile).
        actor: False where there is no actor (a piece of a tile): its velocity and the moment of its step are no names there.
        """
        self.where = where
        self.actor = actor
        self.fields = fields or {}
        self.kinds = kinds or {}
        self.timers = timers if timers is not None else []
        self.tables = tables or {}
        self.its = its
        self.games = games or []
        self.game_vars = game_vars
        self.animation = games is not None  # an expression of an animation's own (games given): not of a tile, a dialog, the pack
        self.tokens = re.findall(r"0[xX][0-9a-fA-F]+|\d+\.?\d*|\.\d+|[A-Za-z_]\w*|<=|>=|==|!=|[-+*/%&|(),<>]|\S", text)
        self.i = 0
        self.defines, self.params, self.allow_t = defines, params, allow_t
        if not self.tokens:
            raise AnimError(f"{where}: an expression is missing")
        self.tree = self.choice()
        if self.i != len(self.tokens):
            raise AnimError(f"{where}: '{self.tokens[self.i]}' does not belong in '{text}'")

    def peek(self):
        return self.tokens[self.i] if self.i < len(self.tokens) else None

    def take(self, want=None):
        tok = self.peek()
        if tok is None or (want and tok != want):
            raise AnimError(f"{self.where}: expected {want or 'more'} in the expression")
        self.i += 1
        return tok

    def choice(self):
        """c ? a : b, below all the rest, right to left: a ? b : c ? d : e is a ? b : (c ? d : e)."""
        node = self.logic()
        if self.peek() == "?":
            self.take()
            yes = self.choice()
            self.take(":")
            node = ("op", "?", [node, yes, self.choice()])
        return node

    def logic(self):
        node = self.both()
        while self.peek() == "or":
            self.take()
            node = ("op", "or", [node, self.both()])
        return node

    def both(self):
        node = self.negation()
        while self.peek() == "and":
            self.take()
            node = ("op", "and", [node, self.negation()])
        return node

    def negation(self):
        if self.peek() == "not":
            self.take()
            return ("op", "not", [self.negation()])
        node = self.bits()
        if self.peek() in COMPARE:
            op = self.take()
            node = ("op", op, [node, self.bits()])
            if self.peek() in COMPARE:
                raise AnimError(f"{self.where}: comparisons do not chain: use and")
        return node

    def bits(self):
        """& and | of whole numbers, below + and -, above the comparisons: mod & 0x7F == 2 is (mod & 0x7F) == 2."""
        node = self.sum()
        while self.peek() in ("&", "|"):
            op = self.take()
            node = ("op", op, [node, self.sum()])
        return node

    def sum(self):
        node = self.product()
        while self.peek() in ("+", "-"):
            op = self.take()
            node = ("op", op, [node, self.product()])
        return node

    def product(self):
        node = self.unary()
        while self.peek() in ("*", "/", "%"):
            op = self.take()
            node = ("op", op, [node, self.unary()])
        return node

    def unary(self):
        if self.peek() == "-":
            self.take()
            return ("op", "neg", [self.unary()])
        if self.peek() == "+":
            self.take()
            return self.unary()
        return self.atom()

    def atom(self):
        tok = self.take()
        if tok == "(":
            node = self.choice()
            self.take(")")
            return node
        if re.fullmatch(r"0[xX][0-9a-fA-F]+", tok):
            return ("num", float(int(tok, 16)))
        if re.fullmatch(r"\d+\.?\d*|\.\d+", tok):
            return ("num", float(tok))
        if tok == "count" and tok not in self.defines and tok not in self.fields and not (self.params and tok in self.params):
            if not self.actor or self.params is None:
                raise AnimError(f"{self.where}: count is of the pockets of an actor, there is none here")
            if self.allow_t:
                raise AnimError(f"{self.where}: count is not for a path")
            self.take("(")
            name = self.take()
            self.take(")")
            if name.isdigit():
                return ("count", _int(name, 0, 65534, self.where))
            if name not in self.kinds:
                raise AnimError(f"{self.where}: no kind '{name}'")
            return ("count", self.kinds[name])
        if tok == "timer" and tok not in self.defines and tok not in self.fields and not (self.params and tok in self.params):
            if not self.actor or self.params is None:
                raise AnimError(f"{self.where}: timer is read by a script, there is none here")
            if self.allow_t:
                raise AnimError(f"{self.where}: timer is not for a path: its formula gives the place by t alone")
            self.take("(")
            name = self.take()
            self.take(")")
            if not re.fullmatch(r"[A-Za-z_]\w*", name):
                raise AnimError(f"{self.where}: timer(<name>), not timer({name})")
            if name not in self.timers:
                self.timers.append(name)
            if self.timers.index(name) > 254:
                raise AnimError(f"{self.where}: 255 timers at most")
            return ("timer", self.timers.index(name))
        if tok == "axis" and self.peek() == "(" and tok not in self.defines and tok not in self.fields and not (self.params and tok in self.params):
            if not self.actor or self.params is None or not self.animation:
                # a tile is laid again only when its cell changes, a dialog's condition is looked at when shown: a stick in
                # them would be seen as it was then, stale
                raise AnimError(f"{self.where}: axis is read by a script of an animation, there is none here")
            if self.allow_t:
                # a path works out the place by t alone: the stick changes as the player moves it
                raise AnimError(f"{self.where}: axis is not for a path: its formula gives the place by t alone")
            self.take("(")
            name = self.take()
            self.take(")")
            if name not in AXES:
                raise AnimError(f"{self.where}: axis({name}): no such axis ({', '.join(AXES)})")
            return ("axis", AXES.index(name))
        if tok in KEY_HOW and self.peek() == "(" and tok not in self.defines and tok not in self.fields and not (self.params and tok in self.params):
            if not self.actor or self.params is None or not self.animation:
                # a tile is laid again only when its cell changes, a dialog's condition is looked at when shown: a button in
                # them would be seen as it was then
                raise AnimError(f"{self.where}: {tok} is read by a script of an animation, there is none here")
            if self.allow_t:
                raise AnimError(f"{self.where}: {tok} is not for a path: its formula gives the place by t alone")
            self.take("(")
            name = self.take()
            self.take(")")
            if name not in KEYS:
                raise AnimError(f"{self.where}: {tok}({name}): no such button ({', '.join(KEYS)})")
            return ("key", KEY_HOW[tok] << 5 | KEYS[name])
        if tok == "in" and self.peek() == "(":
            self.take("(")
            name = self.take()
            if name not in self.tables:
                raise AnimError(f"{self.where}: in(<table>, <value>): no table '{name}' (declared before it is read)")
            self.take(",")
            value = self.choice()
            self.take(")")
            return ("in", name, value)
        if tok == "image" and tok not in self.defines and tok not in self.fields and not (self.params and tok in self.params):
            # the picture the actor shows now
            if not self.actor or self.params is None:
                raise AnimError(f"{self.where}: image is the picture of an actor, there is none here")
            if self.allow_t:
                raise AnimError(f"{self.where}: image is not for a path: its formula gives the place by t alone")
            return ("image",)
        if tok == "its" and self.peek() == ".":
            self.take(".")
            name = self.take()
            if self.its is None:
                raise AnimError(f"{self.where}: its. is the one a sense found: only in a sense")
            if name not in self.its:
                raise AnimError(f"{self.where}: its.{name} is no param of the kind looked for (its. needs the kind named)")
            return ("its", self.its[name])
        if tok == "game" and self.peek() == ".":
            self.take(".")
            name = self.take()
            if name not in self.games:
                raise AnimError(f"{self.where}: game.{name} is not declared (game {name} in the animation)")
            if self.allow_t:
                # a path works out the place by t alone: what the game says changes as it plays
                raise AnimError(f"{self.where}: game. is not for a path: its formula gives the place by t alone")
            return ("game", self.games.index(name))
        if tok == "game_var" and self.peek() == ".":
            self.take(".")
            name = self.take()
            if self.game_vars is None:
                # a tile is laid again only when its cell changes: a variable in it would be seen as it was then, stale
                raise AnimError(f"{self.where}: game_var.{name}: the game's variables are read by scripts and dialogs, not here")
            if name not in self.game_vars:
                raise AnimError(f"{self.where}: game_var.{name}: no such variable of the game (Pack.add_variable)")
            if self.allow_t:
                # a path works out the place by t alone: a variable changes as the game plays
                raise AnimError(f"{self.where}: game_var. is not for a path: its formula gives the place by t alone")
            return ("game_var", self.game_vars.index(name))
        if tok in self.tables and self.peek() == "[":
            self.take("[")
            index = self.choice()
            self.take("]")
            return ("table", tok, index)
        if tok in FUNCS and self.peek() == "(":
            self.take("(")
            args = [self.choice()]
            while self.peek() == ",":
                self.take()
                args.append(self.choice())
            self.take(")")
            if len(args) != FUNCS[tok]:
                raise AnimError(f"{self.where}: {tok} takes {FUNCS[tok]}")
            return ("op", FUNC_OPS.get(tok, tok), args)
        if tok == "music" and tok not in self.defines and tok not in self.fields and not (self.params and tok in self.params):
            if self.allow_t:
                # a path works out the place by t alone: the music changes as the game plays
                raise AnimError(f"{self.where}: music is not for a path: its formula gives the place by t alone")
            return ("music",)
        if tok == "rotation" and tok not in self.defines and tok not in self.fields and not (self.params and tok in self.params):
            # the actor's turn, degrees clockwise: 0, 90, 180, 270
            if not self.actor or self.params is None:
                raise AnimError(f"{self.where}: rotation is the turn of an actor, there is none here")
            if self.allow_t:
                # a path is of the axes it began in: it works out the place by t alone
                raise AnimError(f"{self.where}: rotation is not for a path: its formula gives the place by t alone")
            return ("rotation",)
        if tok == "amount" and tok not in self.defines and not (self.params and tok in self.params):
            if not self.actor or self.params is None:
                raise AnimError(f"{self.where}: amount is how many an actor is, there is none here")
            if self.allow_t:
                raise AnimError(f"{self.where}: amount is not for a path")
            return ("amount",)
        if (tok in VELOCITY_NAMES + POSITION_NAMES or tok == "now") and not self.actor and tok not in self.fields:
            raise AnimError(f"{self.where}: {tok} is of an actor, there is none here")
        if tok in POSITION_NAMES and tok not in self.fields and not (self.params and tok in self.params):
            if self.params is None:
                raise AnimError(f"{self.where}: {tok} is where the actor is, not for a constant")
            if self.allow_t:
                raise AnimError(f"{self.where}: {tok} is not for a path: its formula gives the place")
            return (tok,)
        if tok in VELOCITY_NAMES:
            if self.params is None:
                raise AnimError(f"{self.where}: {tok} is the velocity of the actor, not for a constant")
            if self.allow_t:
                # a path makes the velocity itself: it would read its own past, and the place would depend on the frames
                raise AnimError(f"{self.where}: {tok} is not for a path: its formula gives the velocity")
            return (tok,)
        if tok == "now":
            if self.params is None:
                raise AnimError(f"{self.where}: now is the moment of the step, not for a constant")
            return ("now",)
        if tok == "t":
            if not self.allow_t:
                raise AnimError(f"{self.where}: t is the time of a path, only there")
            return ("t",)
        if tok in self.defines:
            return ("num", self.defines[tok])
        if tok in self.fields:
            return ("field",) + tuple(self.fields[tok])
        if self.params and tok in self.params:
            return ("param", self.params[tok][0])
        raise AnimError(f"{self.where}: '{tok}' is no number, define, param or function")

    @staticmethod
    def _calc(op, a):
        if op == "+": return a[0] + a[1]
        if op == "-": return a[0] - a[1]
        if op == "*": return a[0] * a[1]
        if op == "/": return a[0] / a[1] if a[1] else 0.0
        if op == "%": return math.fmod(int(a[0]), int(a[1])) if int(a[1]) else 0.0  # as C: the sign of the dividend
        if op == "&": return float(int(a[0]) & int(a[1]))
        if op == "|": return float(int(a[0]) | int(a[1]))
        if op == "neg": return -a[0]
        if op == "min": return min(a)
        if op == "max": return max(a)
        if op == "abs": return abs(a[0])
        if op in COMPARE:
            return float({"<": a[0] < a[1], "<=": a[0] <= a[1], ">": a[0] > a[1], ">=": a[0] >= a[1], "==": a[0] == a[1],
                          "!=": a[0] != a[1]}[op])
        if op == "and": return float(a[0] != 0 and a[1] != 0)
        if op == "or": return float(a[0] != 0 or a[1] != 0)
        if op == "not": return float(a[0] == 0)
        if op == "?": return a[1] if a[0] != 0 else a[2]
        if op == "sqrt": return math.sqrt(a[0]) if a[0] > 0 else 0.0
        if op == "smoothstep":
            s = min(max(a[0], 0.0), 1.0)
            return s * s * (3 - 2 * s)
        if op == "xor": return float(int(a[0]) ^ int(a[1]))
        if op == "bits": return float(bin(int(a[0]) & 0xFFFFFFFF).count("1"))  # a negative one in two's complement
        if op == "bit": return float(1 << int(a[0])) if 0 <= int(a[0]) <= 30 else 0.0
        if op == "bitfield":
            v, first, count = int(a[0]) & 0xFFFFFFFF, int(a[1]), int(a[2])
            if first < 0 or first > 31 or count <= 0:
                return 0.0
            return float(v >> first if count >= 32 else (v >> first) & ((1 << count) - 1))
        return getattr(math, op)(a[0])

    def fold(self, node=None):
        """The tree with every part of constants worked out."""
        node = self.tree if node is None else node
        if node[0] == "table":
            index = self.fold(node[2])
            if index[0] == "num":
                values, k = self.tables[node[1]][1], int(index[1])
                return ("num", float(values[k]) if 0 <= k < len(values) else 0.0)
            return ("table", node[1], index)
        if node[0] == "in":
            value = self.fold(node[2])
            if value[0] == "num":
                return ("num", float(value[1] in [float(v) for v in self.tables[node[1]][1]]))
            return ("in", node[1], value)
        if node[0] == "truth":
            inner = self.fold(node[1])
            return ("num", float(inner[1] != 0)) if inner[0] == "num" else ("truth", inner)
        if node[0] != "op":
            return node
        if node[1] in ("and", "or", "?"):
            # lazy: a part of constants decides which of the others is worked out, or that none is
            first = self.fold(node[2][0])
            if first[0] == "num":
                if node[1] == "?":
                    return self.fold(node[2][1] if first[1] != 0 else node[2][2])
                if (first[1] != 0) == (node[1] == "or"):
                    return ("num", 1.0 if node[1] == "or" else 0.0)
                return self.fold(("truth", node[2][1]))
            rest = [self.fold(a) for a in node[2][1:]]
            return ("op", node[1], [first] + rest)
        args = [self.fold(a) for a in node[2]]
        if all(a[0] == "num" for a in args) and node[1] not in UNFOLDED:
            return ("num", self._calc(node[1], [a[1] for a in args]))
        return ("op", node[1], args)

    def constant(self):
        """Its value, or None when it changes with the actor or the time."""
        node = self.fold()
        return node[1] if node[0] == "num" else None

    def code(self):
        """The steps for the stack of the runtime, with its length before them."""
        out, depth, high = bytearray(), 0, 0

        def skip(at):
            # the byte before at: how far its jump goes, to here
            if len(out) - at > 255:
                raise AnimError(f"{self.where}: the expression is too large")
            out[at - 1] = len(out) - at

        def emit(node):
            nonlocal depth, high
            if node[0] == "num":
                out.extend(struct.pack("<Bf", EXPR["num"], node[1]))
                depth += 1
            elif node[0] == "param":
                out.extend(struct.pack("<BB", EXPR["param"], node[1]))
                depth += 1
            elif node[0] in ("t", "vx", "vy", "now", "amount", "x", "y", "music", "rotation", "image"):
                out.append(EXPR[node[0]])
                depth += 1
            elif node[0] == "count":
                out.extend(struct.pack("<BH", EXPR["count"], node[1]))
                depth += 1
            elif node[0] == "timer":
                out.extend(struct.pack("<BB", EXPR["timer"], node[1]))
                depth += 1
            elif node[0] == "axis":
                out.extend(struct.pack("<BB", EXPR["axis"], node[1]))
                depth += 1
            elif node[0] == "key":
                out.extend(struct.pack("<BB", EXPR["key"], node[1]))
                depth += 1
            elif node[0] == "in":
                emit(node[2])
                out.extend(struct.pack("<BH", EXPR["in"], self.tables[node[1]][0]))
            elif node[0] == "field":
                out.extend(struct.pack("<BBBB", EXPR["field"], node[1], node[2], node[3]))
                depth += 1
            elif node[0] in ("its", "game", "game_var"):
                out.extend(struct.pack("<BB", EXPR[node[0]], node[1]))
                depth += 1
            elif node[0] == "table":
                emit(node[2])
                out.extend(struct.pack("<BH", EXPR["table"], self.tables[node[1]][0]))
            elif node[0] == "truth":
                emit(node[1])
                out.append(EXPR["truth"])
            elif node[0] == "op" and node[1] in ("and", "or"):
                # a, AND_THEN or OR_ELSE over b and TRUTH: b worked out only when a does not say already
                emit(node[2][0])
                out.extend([EXPR["and_then" if node[1] == "and" else "or_else"], 0])
                at = len(out)
                depth -= 1
                emit(node[2][1])
                out.append(EXPR["truth"])
                skip(at)
            elif node[0] == "op" and node[1] == "?":
                # c, IF_NOT over a and JUMP, a, JUMP over b, b: one of them worked out
                emit(node[2][0])
                out.extend([EXPR["if_not"], 0])
                at = len(out)
                depth -= 1
                emit(node[2][1])
                out.extend([EXPR["jump"], 0])
                skip(at)
                at = len(out)
                depth -= 1
                emit(node[2][2])
                skip(at)
            else:
                for a in node[2]:
                    emit(a)
                out.append(EXPR[node[1]])
                depth -= len(node[2]) - 1
            high = max(high, depth)

        emit(self.fold())
        if high > STACK_MAX or len(out) > 255:
            raise AnimError(f"{self.where}: the expression is too large")
        return bytes([len(out)]) + bytes(out)


def groups_of(blob):
    """How many groups a blob of version 13 keeps after its rules: one more than the highest a rule names."""
    scripts, _, params, _, rules = struct.unpack_from("<HHHHH", blob, 6)
    at = 20 + 2 * scripts + 2 * params
    return max((blob[at + 4 * i + 1] + 1 for i in range(rules) if blob[at + 4 * i + 3] & WHEN_GROUP), default=0)


def code_of(blob):
    """The code of a blob of animation, past its header, scripts, params and matrix (of version 13, or 12 and 11 as before)."""
    version, scripts, events, params = struct.unpack_from("<HHHH", blob, 4)
    if version >= 12:
        size, rules = struct.unpack_from("<HH", blob, 12)
        at = 20 + 2 * scripts + 2 * params + 4 * rules
        if version >= 13:
            at += groups_of(blob) * ((scripts + 7) // 8)
    else:
        size = struct.unpack_from("<I", blob, 12)[0]
        at = 20 + 2 * scripts + 2 * params + 2 * scripts * events
    return blob[at:at + size]


def half_away(value):
    """Rounded as the engine rounds (lroundf): a half away from zero."""
    return int(math.floor(abs(value) + 0.5)) * (1 if value >= 0 else -1)


def without_ms(text):
    """The time of a frame without its unit: 83ms, (speed)ms, TICK ms; fall_ms is a name, not fall_ and ms."""
    text = text.strip()
    m = re.search(r"([A-Za-z0-9_]*)ms$", text)
    return text[:-2].rstrip() if m and (not m.group(1) or m.group(1)[0].isdigit()) else text


def number_code(value):
    """An expression of one number, as Expr.code gives it."""
    return bytes([5]) + struct.pack("<Bf", EXPR["num"], value)


def whole(value, low, high, where):
    v = half_away(value)
    if not low <= v <= high:
        raise AnimError(f"{where}: {value:g} is not within {low}..{high}")
    return v


KEYS_WORDS = ("event", "use", "signal", "stop", "include")  # what a line of keys rules does
USE_FWD, USE_BACK = 1 << 30, 1 << 31
TAKE = {"pockets": 1, "hand": 2, "search": 3}  # DGX_GE_TAKE_*  # use: the arrow forward, back (as the actor faces when the line does it)
K = {"end": 0, "line": 1, "event": 2, "use": 3, "signal": 4, "stop": 5}


def keys_line(line, where):
    """A line of keys rules: ("include", name, where), or ([(what, operand)], condition text or None, where)."""
    word, _, rest = line.partition(" ")
    if word == "include":
        if not re.fullmatch(r"\w+", rest.strip()):
            raise AnimError(f"{where}: include <keys piece>, alone on its line")
        return ("include", rest.strip(), where)
    m = re.fullmatch(r"(.*?)\s+if\s+(.+)", line)
    actions, condition = (m.group(1), m.group(2)) if m else (line, None)
    done = []
    for part in split_top(actions):
        what, _, operand = part.partition(" ")
        operand = operand.strip()
        if what == "stop" and not operand:
            done.append(("stop", None))
        elif what == "event" and re.fullmatch(r"\w+", operand):
            done.append(("event", operand))
        elif what == "signal" and operand:
            done.append(("signal", operand))
        elif what == "use" and operand:
            bits = 0
            for name in operand.replace(",", " ").split():
                if name == "arrows":
                    bits |= sum(1 << k for k in ARROWS)
                elif name in KEYS and name != "tap":
                    bits |= USE_FWD if name == "fwd" else USE_BACK if name == "back" else 1 << KEYS[name]
                else:
                    raise AnimError(f"{where}: use {name}: no such button ({', '.join(k for k in KEYS if k != 'tap')}, arrows)")
            done.append(("use", bits))
        else:
            raise AnimError(f"{where}: '{part}': a line of keys rules is event <name>, use <buttons>, signal <n>, stop, "
                            "by commas, then if <condition> (events are declared before the keys rules)")
    return (done, condition, where)


def keys_code(code, blocks, index, groups, declared, events, defines, params, kinds, timers, tables, games, game_vars):
    """
    The keys rules into the code, after the scripts: a block for each that names scripts (its includes put in), then
    the table of them, a u16 a script (where its block begins + 1, 0 none). Where the table begins.
    """
    pieces, rows = {}, []
    for names, lines, where in blocks:
        if len(names) == 1 and names[0] not in index and names[0] not in groups:
            if names[0] in pieces:
                raise AnimError(f"{where}: keys {names[0]}: a piece of that name is already at {pieces[names[0]][1]}")
            pieces[names[0]] = (lines, where)
        else:
            rows.append((names, lines, where))
    included = set()

    def flat(lines, chain):
        out = []
        for line in lines:
            if line[0] == "include":
                name, where = line[1], line[2]
                if name not in pieces:
                    raise AnimError(f"{where}: include {name}: no keys piece of that name (keys {name}, not a script or group)")
                if name in chain:
                    raise AnimError(f"{where}: include {name}: it includes itself")
                included.add(name)
                out += flat(pieces[name][0], chain + (name,))
            else:
                out.append(line)
        return out

    given = {}  # script -> where its rules are
    table = [0] * len(index)
    for names, lines, where in rows:
        members = []
        for n in names:
            if n in groups:
                members += groups[n]
            elif n in index:
                members.append(n)
            else:
                raise AnimError(f"{where}: keys {', '.join(names)}: no script or group '{n}'")
        block = bytearray()
        for actions, condition, at in flat(lines, ()):
            body = bytearray()
            for what, operand in actions:
                if what == "stop":
                    body.append(K["stop"])
                elif what == "event":
                    if operand not in declared:
                        raise AnimError(f"{at}: event {operand}: no such event of this animation")
                    body += struct.pack("<BB", K["event"], events.index(operand))
                elif what == "signal":
                    e = Expr(operand, defines, None, False, at, tables=tables, games=games, game_vars=game_vars)
                    if e.constant() is None:
                        raise AnimError(f"{at}: signal {operand}: must be a constant")
                    body += struct.pack("<BB", K["signal"], whole(e.constant(), 0, 255, at))
                else:
                    body += struct.pack("<BI", K["use"], operand)
            cond = b"\x00"
            if condition is not None:
                e = Expr(condition, defines, params, False, at, kinds=kinds, timers=timers, tables=tables, games=games, game_vars=game_vars)
                if e.constant() is not None and e.constant() == 0:
                    continue  # never: nothing to keep
                cond = b"\x00" if e.constant() is not None else e.code()
            block += struct.pack("<BH", K["line"], len(body)) + cond + body
        block.append(K["end"])
        at = len(code)
        code += block
        for m in members:
            if m not in index:
                raise AnimError(f"{where}: group of keys has '{m}', which is no script")
            if m in given:
                raise AnimError(f"{where}: script {m} has keys rules already at {given[m]}")
            given[m] = where
            table[index[m]] = at + 1
    for name, (lines, where) in pieces.items():
        if name not in included:
            raise AnimError(f"{where}: keys {name}: no script or group of that name, and no include of it")
    at = len(code)
    code += b"".join(struct.pack("<H", t) for t in table)
    if len(code) > 65535:
        raise AnimError("the code is too large with its keys rules")
    return at


def assemble(text, images=None, points=None, events=None, kinds=None, timers=None, kind_params=None, own=None, constants=None, masks=None,
             musics=None, game_vars=None, late_talks=False):
    """
    The blob of a text, and the names of its scripts, events and params in
    order: Assembled(blob, scripts, events, params, games).
    images: names of pictures to their numbers in the pack; points: names of
    points of pictures to their numbers.
    kinds: names of kinds (animations, blobs of the pack) to their numbers, for shoot, draw and count.
    timers: the names of the pack's timers (timer(NAME)), given on as events are: new names are added.
    events: the events of the pack, shared by all its kinds, by name: the list
    is given on, known names keep their numbers, new ones are added. One kind
    meets another (a hand takes a pot: hit ... event taken) and the event
    must mean the same to both. An event a hit, a recoil or a contact names
    needs no declaring then: it is the pack's, the kind met reacts to it if it
    declares it. The matrix of a kind is as wide as the events known when it
    is made; those added later mean nothing to it. None: the events of this
    text alone.
    kind_params: the names of the params of kinds by their names, in order (for its. of a sense of that kind);
    own: (name, number) of this animation as a kind of the pack: a sense of its own kind.
    constants: the game's names of numbers (TICK_MS) by their values: the text may write them wherever a number goes,
    as if it defined them; it may not define them again.
    masks: the masks of the pack by their names (BODY: 1), as in its meets: the text may name a mask where one goes
    (masks, hit, contact).
    musics: the names of the pack's musics (music <name>), given on as timers are: new names are added (the pack gives
    them their notes, Pack.add_music).
    game_vars: the names of the game's variables (Pack.add_variable), by their numbers: game_var.<name> reads one, set and
    add game_var.<name> write it; a question to the game (game <name>) may not be named as one.
    late_talks: a talk of take named by no blob of kinds is left for the pack (Assembled.talks), a dialog it adds later;
    False: refused.
    """
    images = images or {}
    points = points or {}
    kinds = dict(kinds or {})
    kind_params = kind_params or {}
    if own:
        kinds.setdefault(own[0], own[1])
    timers = timers if timers is not None else []  # one list for the whole text: a name, one number
    musics = musics if musics is not None else []
    game_vars = list(game_vars or [])
    code = bytearray()
    scripts = []          # names, in order
    script_at = {}        # name -> offset
    labels = {}           # name -> (offset, script)
    shared = events is not None
    events = events if shared else []
    declared = set()      # the events this text declares
    constants = dict(constants or {})
    defines = dict(constants)  # name -> value: the game's first
    masks = masks or {}
    tables = {}           # name -> (offset after the code, values)
    games = []            # the questions to the game (game.<name>), by their numbers
    table_bytes = bytearray()
    params = {}           # name -> (index, initial value)
    groups = {}
    rules = []            # (event, sources, target, when, where)
    fixups = []           # (offset of the operand, target name, op offset, where)
    event_fixups = []     # (offset of an event of a hit, its name, where): events may come after the scripts
    hits_at = None        # where the HITS being written begins, while hit lines follow one another
    takes = []            # what is done with one of it taken: (event, how, point, the taker's event, talk, where)
    keys_blocks = []      # the keys rules: (names, [lines], where); a line: ("include", name, where) or (actions, condition, where)
    in_keys = None        # the lines of the keys block being written, while its lines follow
    current = None
    pockets, stack = 0, 0

    def const(text, low, high, where):
        """A number of the code, worked out here from an expression of numbers and defines."""
        return whole(constant(text, where), low, high, where)

    def mask_of(text, where):
        """A mask: its name in the pack, or a number."""
        return masks[text] if text in masks else const(text, 0, 15, where)

    def constant(text, where):
        value = Expr(text, defines, None, False, where, tables=tables, games=games, game_vars=game_vars).constant()
        if value is None:
            raise AnimError(f"{where}: '{text}' must be a constant")
        return value

    def frame_time(text, where):
        """The time of a frame: (ms, None) of constants, (None, its code) worked out as the frame begins."""
        e = Expr(without_ms(text), defines, params, False, where, kinds=kinds, timers=timers, tables=tables, games=games, game_vars=game_vars)
        if e.constant() is not None:
            return whole(e.constant(), 1, 65535, where), None
        return None, e.code()

    def operands(text):
        """The operands of a statement: by commas when it has them, else by spaces."""
        return split_top(text) if "," in text else text.split()

    for number, raw in enumerate(text.splitlines(), 1):
        where = f"line {number}"
        line = raw.split("#", 1)[0].strip()
        if not line:
            continue
        word, _, rest = line.partition(" ")
        rest = rest.strip()
        if word != "hit":
            hits_at = None  # hits go together only one line after another
        if in_keys is not None and word in KEYS_WORDS:
            in_keys.append(keys_line(line, where))
            continue
        if word in ("keys", "script", "label", "on", "group", "event", "param", "define", "table", "game", "pockets", "stack", "take"):
            in_keys = None
        elif in_keys is not None:
            raise AnimError(f"{where}: '{word}' in keys rules: event, use, signal, stop or include")
        if word == "keys":
            names = [n.strip() for n in rest.split(",")]
            if not rest or not all(re.fullmatch(r"\w+", n) for n in names):
                raise AnimError(f"{where}: keys <script or group>, ...; or keys <name> of a piece to include")
            in_keys = []
            keys_blocks.append((names, in_keys, where))
            current = None
            continue
        if word == "event":
            for e in (x.strip() for x in rest.split(",")):
                if not re.fullmatch(r"\w+", e) or e in declared:
                    raise AnimError(f"{where}: bad or repeated event '{e}'")
                declared.add(e)
                if e not in events:
                    events.append(e)
        elif word == "define":
            m = re.fullmatch(r"([A-Za-z_][A-Za-z0-9_]*)\s+(.+)", rest)
            if m and m.group(1) in constants:
                raise AnimError(f"{where}: {m.group(1)} is a constant of the pack ({constants[m.group(1)]}): not to be defined again")
            if not m or m.group(1) in defines or m.group(1) in params or m.group(1) in tables or m.group(1) in ("t", "now") + VELOCITY_NAMES + POSITION_NAMES + WORDS or m.group(1) in FUNCS:
                raise AnimError(f"{where}: define <name> <value>, a new name")
            defines[m.group(1)] = constant(m.group(2), where)
        elif word == "table":
            m = re.fullmatch(r"([A-Za-z_][A-Za-z0-9_]*)\s+(.+)", rest)
            if not m or m.group(1) in tables or m.group(1) in defines or m.group(1) in params or m.group(1) in ("t", "now") + VELOCITY_NAMES + POSITION_NAMES + WORDS or m.group(1) in FUNCS:
                raise AnimError(f"{where}: table <name> <value> <value> ..., a new name")
            values = [whole(constant(v, where), -32768, 32767, where) for v in operands(m.group(2))]
            if len(values) > 65535 or len(table_bytes) + 2 + 2 * len(values) > 65535:
                raise AnimError(f"{where}: the tables are too large")
            tables[m.group(1)] = (len(table_bytes), values)
            table_bytes += struct.pack(f"<H{len(values)}h", len(values), *values)
        elif word == "game":
            for name in rest.split():
                if not re.fullmatch(r"[A-Za-z_][A-Za-z0-9_]*", name) or name in games:
                    raise AnimError(f"{where}: game <name> <name> ..., new names")
                if name in game_vars:
                    raise AnimError(f"{where}: game {name}: {name} is a variable of the game (game_var.{name}), not a question to it")
                if len(games) == 255:
                    raise AnimError(f"{where}: 255 questions to the game at most")
                games.append(name)
        elif word == "param":
            m = re.fullmatch(r"([A-Za-z_][A-Za-z0-9_]*)\s+(.+)", rest)
            if not m or m.group(1) in params or m.group(1) in defines or m.group(1) in tables or m.group(1) in ("t", "now") + VELOCITY_NAMES + POSITION_NAMES + WORDS or m.group(1) in FUNCS:
                raise AnimError(f"{where}: param <name> <value>, a new name")
            if len(params) == PARAMS_MAX:
                raise AnimError(f"{where}: {PARAMS_MAX} params at most")
            params[m.group(1)] = (len(params), whole(constant(m.group(2), where), -32768, 32767, where))
        elif word in ("pockets", "stack"):
            if current is not None:
                raise AnimError(f"{where}: {word} is of the animation, before its scripts")
            n = const(rest, 0 if word == "pockets" else 1, 255, where)
            if word == "pockets":
                pockets = n
            else:
                stack = n
        elif word == "group":
            name, _, members = rest.partition(":")
            groups[name.strip()] = [m.strip() for m in members.split(",") if m.strip()]
        elif word == "take":
            # what is done with one of it taken: by the event a taker's hit sends it
            m = re.fullmatch(r"on\s+(\w+)\s*:\s*(.+)", rest)
            usage = "take on <event>: pockets [draw <point>] | hand <point> | search[, event <event>][, talk <dialog>]"
            if not m:
                raise AnimError(f"{where}: {usage}")
            parts = split_top(m.group(2))
            words = parts[0].split()
            if words == ["pockets"] or (len(words) == 3 and words[:2] == ["pockets", "draw"]):
                how, point = TAKE["pockets"], words[2] if len(words) == 3 else None
            elif len(words) == 2 and words[0] == "hand":
                how, point = TAKE["hand"], words[1]
            elif words == ["search"]:
                how, point = TAKE["search"], None
            else:
                raise AnimError(f"{where}: {usage}")
            if point is not None and point not in points:
                raise AnimError(f"{where}: take: no point '{point}' of the pictures")
            tell, talk = None, 0xFFFF
            for part in parts[1:]:
                what, _, name = part.partition(" ")
                name = name.strip()
                if what == "event" and re.fullmatch(r"\w+", name) and tell is None:
                    tell = name
                elif what == "talk" and name and talk == 0xFFFF:
                    if name.isdigit():
                        talk = _int(name, 0, 65534, where)
                    elif name in kinds:
                        talk = kinds[name]
                    elif late_talks and re.fullmatch(r"\w+", name):
                        talk = name  # the pack's to number: a dialog it adds later
                    else:
                        raise AnimError(f"{where}: talk {name}: no blob of that name (a dialog added to the pack before this)")
                else:
                    raise AnimError(f"{where}: {usage}")
            if any(t[0] == m.group(1) for t in takes):
                raise AnimError(f"{where}: take on {m.group(1)}: given already")
            takes.append((m.group(1), how, 0xFF if point is None else points[point], tell, talk, where))
        elif word == "on":
            m = re.fullmatch(r"(\w+)\s*:\s*(\w+)\s*->\s*(\w+)\s+(now|branch|end)", rest)
            if not m:
                raise AnimError(f"{where}: on <event>: <script or group> -> <script> now|branch|end")
            rules.append((m.group(1), m.group(2), m.group(3), WHEN[m.group(4)], where))
        elif word in ("script", "label"):
            if not re.fullmatch(r"\w+", rest) or rest in script_at or rest in labels:
                raise AnimError(f"{where}: bad or repeated name '{rest}'")
            if word == "script":
                current = rest
                scripts.append(rest)
                script_at[rest] = len(code)
            else:
                if current is None:
                    raise AnimError(f"{where}: a label outside a script")
                labels[rest] = (len(code), current)
        else:
            if current is None:
                raise AnimError(f"{where}: '{word}' outside a script")
            args = rest.replace(",", " ").split()
            if word == "frame" and rest.startswith("("):
                # the picture an expression: in parentheses, the pictures of the pack names in it
                depth, end = 0, None
                for k, c in enumerate(rest):
                    depth += c == "("
                    depth -= c == ")"
                    if depth == 0:
                        end = k
                        break
                if end is None:
                    raise AnimError(f"{where}: frame (<expression>) <ms>: a parenthesis is not closed")
                ms, timed = frame_time(rest[end + 1:], where)
                e = Expr(rest[1:end], {**defines, **images}, params, False, where, kinds=kinds, timers=timers, tables=tables, games=games, game_vars=game_vars)
                if timed is not None:
                    # the time worked out as the frame begins: the picture an expression too (a constant one a number)
                    pic = number_code(whole(e.constant(), 0, 65535, where)) if e.constant() is not None else e.code()
                    code += struct.pack("<Bbb", OP["FRAME_MS"], 0, 0) + pic + timed
                elif e.constant() is not None:
                    code += struct.pack("<BHH", OP["FRAME"], whole(e.constant(), 0, 65535, where), ms)
                else:
                    code += struct.pack("<BH", OP["FRAME_X"], ms) + e.code()
            elif word == "frame":
                m = re.fullmatch(r"(\w+)\s+(.+?)(?:\s+at\s+(.+))?", rest)
                if not m:
                    raise AnimError(f"{where}: frame <picture> <ms>[ms] [at dx, dy]")
                pic = m.group(1)
                if pic == "none":
                    image = 0xFFFF  # nothing shown: the actor's picture -1
                elif pic.isdigit():
                    image = _int(pic, 0, 65535, where)
                elif pic in images:
                    image = images[pic]
                else:
                    raise AnimError(f"{where}: no picture '{pic}'")
                ms, timed = frame_time(m.group(2), where)
                at = split_top(m.group(3)) if m.group(3) is not None else ["0", "0"]
                if len(at) != 2:
                    raise AnimError(f"{where}: at <dx>, <dy>")
                if timed is not None:
                    # the time worked out as the frame begins; the picture a number (none: -1, hidden)
                    code += (struct.pack("<Bbb", OP["FRAME_MS"], const(at[0], -128, 127, where), const(at[1], -128, 127, where))
                             + number_code(-1 if image == 0xFFFF else image) + timed)
                elif m.group(3) is None:
                    code += struct.pack("<BHH", OP["FRAME"], image, ms)
                else:
                    code += struct.pack("<BHHbb", OP["FRAME_AT"], image, ms, const(at[0], -128, 127, where), const(at[1], -128, 127, where))
            elif word in ("dx", "dy"):
                code += struct.pack("<Bb", OP[word.upper()], const(rest, -128, 127, where))
            elif word == "timer":
                words = rest.split()
                if len(words) != 2 or words[0] not in TIMER_ACTIONS or not re.fullmatch(r"[A-Za-z_]\w*", words[1]):
                    raise AnimError(f"{where}: timer start|stop|hold|go <name>")
                if words[1] not in timers:
                    timers.append(words[1])
                if timers.index(words[1]) > 254:
                    raise AnimError(f"{where}: 255 timers at most")
                code += struct.pack("<BBB", OP["TIMER"], TIMER_ACTIONS.index(words[0]), timers.index(words[1]))
            elif word == "keep":
                if rest:
                    raise AnimError(f"{where}: keep, alone")
                code.append(OP["KEEP"])
            elif word in ("flip", "branch", "hold"):
                code.append(OP[word.upper()])
            elif word == "tint":
                # a tint of the frame: its layer a constant, the color and how much worked out at the step
                parts = split_top(rest)
                if len(parts) != 3 or not all(parts):
                    raise AnimError(f"{where}: tint <layer 0..2>, <rgb>, <amount 0..255>")
                layer = const(parts[0], 0, TINT_LAYERS - 2, where)
                exprs = [Expr(v, defines, params, False, where, kinds=kinds, timers=timers, tables=tables, games=games, game_vars=game_vars)
                         for v in parts[1:]]
                for e, low, high in zip(exprs, (0, 0), (0xFFFFFF, 255)):
                    if e.constant() is not None:
                        whole(e.constant(), low, high, where)
                code += struct.pack("<BB", OP["TINT"], layer) + b"".join(e.code() for e in exprs)
            elif word == "rotate":
                # degrees clockwise, by them or (to) into them: a constant in quarter turns, an expression worked out at the step
                m = re.fullmatch(r"(to\s+)?(.+)", rest)
                if not rest or not m:
                    raise AnimError(f"{where}: rotate <degrees>, or rotate to <degrees>")
                to = ROTATE_TO if m.group(1) else 0
                e = Expr(m.group(2), defines, params, False, where, kinds=kinds, timers=timers, tables=tables, games=games, game_vars=game_vars)
                if e.constant() is not None:
                    code += struct.pack("<BB", OP["ROTATE"], to | half_away(e.constant() / 90.0) % 4)
                else:
                    code += struct.pack("<BB", OP["ROTATE_X"], to) + e.code()
            elif word in ("set", "add") and rest.startswith("game_var."):
                # a variable of the game, the pack's: always worked out as an expression
                m = re.fullmatch(r"game_var\.(\w+)\s+(.+)", rest)
                if not m:
                    raise AnimError(f"{where}: {word} game_var.<name> <value>")
                if m.group(1) not in game_vars:
                    raise AnimError(f"{where}: {word} game_var.{m.group(1)}: no such variable of the game (Pack.add_variable)")
                e = Expr(m.group(2), defines, params, False, where, kinds=kinds, timers=timers, tables=tables, games=games, game_vars=game_vars)
                if e.constant() is not None:
                    whole(e.constant(), -(1 << 24), 1 << 24, where)  # beyond, a float has it no more exactly
                code += struct.pack("<BB", OP[word.upper() + "_VAR"], game_vars.index(m.group(1))) + e.code()
            elif word in ("set", "add"):
                m = re.fullmatch(r"(\w+)\s+(.+)", rest)
                if not m or m.group(1) not in params:
                    raise AnimError(f"{where}: {word} <param> <value>, of a param given before")
                index = params[m.group(1)][0]
                e = Expr(m.group(2), defines, params, False, where, kinds=kinds, timers=timers, tables=tables, games=games, game_vars=game_vars)
                if e.constant() is not None and -32768 <= half_away(e.constant()) <= 32767:
                    code += struct.pack("<BBh", OP[word.upper()], index, half_away(e.constant()))
                else:
                    if e.constant() is not None:
                        whole(e.constant(), -(1 << 24), 1 << 24, where)  # beyond, a float has it no more exactly
                    code += struct.pack("<BB", OP[word.upper() + "_X"], index) + e.code()
            elif word in ("signal", "sound"):
                code += struct.pack("<BB", OP[word.upper()], const(rest, 0, 255, where))
            elif word == "music":
                words = rest.split()

                def ms_of(text):
                    m = re.fullmatch(r"(\d+)(ms|s)", text)
                    if not m or int(m.group(1)) * (1000 if m.group(2) == "s" else 1) > 65535:
                        raise AnimError(f"{where}: a time of 0..65535 ms (500ms, 2s), not {text}")
                    return int(m.group(1)) * (1000 if m.group(2) == "s" else 1)
                if words[:1] == ["volume"]:
                    m = re.fullmatch(r"(\d+)%", words[1]) if len(words) in (2, 3) else None
                    if not m or int(m.group(1)) > 100:
                        raise AnimError(f"{where}: music volume <0..100>% [<time>]")
                    code += struct.pack("<BBH", OP["MUSIC_LEVEL"], int(m.group(1)), ms_of(words[2]) if len(words) == 3 else 0)
                elif len(words) not in (1, 2) or not re.fullmatch(r"[A-Za-z_]\w*", words[0]):
                    raise AnimError(f"{where}: music <name> [<fade>], music stop [<fade>], or music volume <percent>% [<time>]")
                else:
                    name = words[0]
                    if name != "stop" and name not in musics:
                        musics.append(name)
                    if name != "stop" and musics.index(name) >= MUSIC_STOP:
                        raise AnimError(f"{where}: {MUSIC_STOP} musics at most")
                    code += struct.pack("<BBH", OP["MUSIC"], MUSIC_STOP if name == "stop" else musics.index(name), ms_of(words[1]) if len(words) == 2 else 0)
            elif word in ("velocity", "accel"):
                xy = operands(rest)
                if len(xy) != 2:
                    raise AnimError(f"{where}: {word} <x> <y>, or <x>, <y> with expressions")
                ex, ey = (Expr(v, defines, params, False, where, kinds=kinds, timers=timers, tables=tables, games=games, game_vars=game_vars) for v in xy)
                # whole numbers as such; one with a fraction (a speed of a game's own pace) kept exact as an expression
                if all(e.constant() is not None and e.constant() == half_away(e.constant()) for e in (ex, ey)):
                    code += struct.pack("<Bhh", OP[word.upper()], whole(ex.constant(), -32768, 32767, where),
                                        whole(ey.constant(), -32768, 32767, where))
                else:
                    code += bytes([OP[word.upper() + "_X"]]) + ex.code() + ey.code()
            elif word == "contact" and rest.split()[:1] and rest.split()[0] not in ("on", "off"):
                # contact <mask> <side> [within <points>] on <event> [off <event>] [first within <points>] | contact <mask> off
                words = rest.split()
                mask = mask_of(words[0], where)
                if words[1:] == ["off"]:
                    code += struct.pack("<BBBBBB", OP["CONTACT_MASK"], mask, 0, 0, 0xFF, 0xFF)
                    continue
                usage = (f"{where}: contact <mask> <side> [within <points>] on <event> [off <event>] [first within <points>] | ... off <event>"
                         " | contact <mask> off")
                if len(words) < 4 or words[1] not in TOUCH_SIDES:
                    raise AnimError(usage)
                i, reach = 2, 1
                if words[i] == "within":
                    if i + 1 >= len(words):
                        raise AnimError(usage)
                    reach = const(words[i + 1], 0, 255, where)  # 0: only inside counts
                    i += 2
                # first within <points>: begun with nothing that near, the off event at once
                first = None
                if len(words) >= i + 3 and words[-3:-1] == ["first", "within"]:
                    first = const(words[-1], 1, 255, where)
                    words = words[:-3]
                # on <event> [off <event>], or off <event> alone
                said = {}
                while i < len(words):
                    if words[i] not in ("on", "off") or i + 1 >= len(words) or words[i] in said:
                        raise AnimError(usage)
                    said[words[i]] = words[i + 1]
                    i += 2
                if not said or (first is not None and "off" not in said):
                    raise AnimError(usage)
                at = len(code)
                code += struct.pack("<BBBBBB", OP["CONTACT_FIRST" if first else "CONTACT_MASK"], mask, TOUCH_SIDES[words[1]], reach, 0xFF, 0xFF)
                if first:
                    code += bytes([first])
                if "on" in said:
                    event_fixups.append((at + 4, said["on"], where))
                if "off" in said:
                    event_fixups.append((at + 5, said["off"], where))
            elif word == "contact":
                words = rest.split()
                if not words or words[0] not in ("on", "off") or len(words) > 2 or (words[0] == "off" and len(words) == 2):
                    raise AnimError(f"{where}: contact on [<event>] | contact off")
                at = len(code)
                code += struct.pack("<BBB", OP["CONTACT"], words[0] == "on", 0xFF)
                if len(words) == 2:
                    event_fixups.append((at + 2, words[1], where))
            elif word == "path":
                m = re.fullmatch(r"x\s*:\s*(.+)", rest)
                xy = split_top(m.group(1)) if m else []
                if len(xy) != 2 or not re.match(r"y\s*:", xy[1]):
                    raise AnimError(f"{where}: path x: <expression of t>, y: <expression of t>")
                ex = Expr(xy[0], defines, params, True, where, tables=tables, games=games, game_vars=game_vars)
                ey = Expr(re.sub(r"^y\s*:\s*", "", xy[1]), defines, params, True, where, tables=tables, games=games, game_vars=game_vars)
                code += bytes([OP["PATH"]]) + ex.code() + ey.code()
            elif word == "hit":
                # hit <mask> on <mask> [<mask>...] [damage <n>] [event <e>] [recoil <e>]
                words = rest.split()
                if len(words) < 3 or words[1] != "on":
                    raise AnimError(f"{where}: hit <mask> on <masks> [damage n] [event e] [recoil e]")
                mask, on, i = mask_of(words[0], where), 0, 2
                while i < len(words) and words[i] not in ("damage", "event", "recoil"):
                    on |= 1 << mask_of(words[i], where)
                    i += 1
                if not on:
                    raise AnimError(f"{where}: hit {mask} on what?")
                damage, said = 0, {"event": None, "recoil": None}
                while i < len(words):
                    if i + 1 >= len(words):
                        raise AnimError(f"{where}: {words[i]} of what?")
                    if words[i] == "damage":
                        damage = const(words[i + 1], -32768, 32767, where)
                    elif words[i] in said:
                        said[words[i]] = words[i + 1]
                    else:
                        raise AnimError(f"{where}: '{words[i]}' is no part of a hit")
                    i += 2
                if hits_at is None:
                    hits_at = len(code)
                    code += bytes([OP["HITS"], 0])
                if code[hits_at + 1] == 255:
                    raise AnimError(f"{where}: 255 hits at once at most")
                code[hits_at + 1] += 1
                at = len(code)
                code += struct.pack("<BHhBB", mask, on, damage, 0xFF, 0xFF)
                for k, e in (("event", at + 5), ("recoil", at + 6)):
                    if said[k] is not None:
                        event_fixups.append((e, said[k], where))
                continue
            elif word == "carry":
                if len(args) != 2:
                    raise AnimError(f"{where}: carry <point> <picture> (or none)")
                if args[0] not in points:
                    raise AnimError(f"{where}: no point '{args[0]}' on the pictures")
                if args[1] == "none":
                    pic = 0xFFFF
                elif args[1].isdigit():
                    pic = _int(args[1], 0, 65534, where)
                elif args[1] in images:
                    pic = images[args[1]]
                else:
                    raise AnimError(f"{where}: no picture '{args[1]}'")
                code += struct.pack("<BBH", OP["CARRY"], points[args[0]], pic)
            elif word == "release":
                words = rest.split(None, 1)
                if not words or words[0] not in points:
                    raise AnimError(f"{where}: release <point> [<vx> <vy>], a point of the pictures")
                xy = operands(words[1]) if len(words) > 1 else ["0", "0"]
                if len(xy) != 2:
                    raise AnimError(f"{where}: release <point> <vx> <vy>, or <vx>, <vy> with expressions")
                ex, ey = (Expr(v, defines, params, False, where, kinds=kinds, timers=timers, tables=tables, games=games, game_vars=game_vars) for v in xy)
                code += struct.pack("<BB", OP["RELEASE"], points[words[0]]) + ex.code() + ey.code()
            elif word == "shoot":
                m = re.fullmatch(r"(\w+)\s+(\w+)\s*(.*)", rest)
                if not m or m.group(1) not in points:
                    raise AnimError(f"{where}: shoot <point> <kind> [<vx> <vy>], a point of the pictures")
                if m.group(2).isdigit():
                    kind = _int(m.group(2), 0, 65535, where)
                elif m.group(2) in kinds:
                    kind = kinds[m.group(2)]
                else:
                    raise AnimError(f"{where}: no kind of shot '{m.group(2)}'")
                xy = operands(m.group(3)) if m.group(3).strip() else ["0", "0"]
                if len(xy) != 2:
                    raise AnimError(f"{where}: shoot <point> <kind> <vx> <vy>")
                ex, ey = (Expr(v, defines, params, False, where, kinds=kinds, timers=timers, tables=tables, games=games, game_vars=game_vars) for v in xy)
                code += struct.pack("<BBH", OP["SHOOT"], points[m.group(1)], kind) + ex.code() + ey.code()
            elif word in ("stow", "draw"):
                if not args or args[0] not in points or len(args) != (1 if word == "stow" else 2):
                    raise AnimError(f"{where}: stow <point> | draw <point> <kind>, a point of the pictures")
                if word == "stow":
                    code += struct.pack("<BB", OP["STOW"], points[args[0]])
                else:
                    if args[1].isdigit():
                        kind = _int(args[1], 0, 65534, where)
                    elif args[1] in kinds:
                        kind = kinds[args[1]]
                    else:
                        raise AnimError(f"{where}: no kind '{args[1]}'")
                    code += struct.pack("<BBH", OP["DRAW"], points[args[0]], kind)
            elif word == "tell" and rest.split()[:1] == ["cell"]:
                # a cell of the map told an event, with a value of its own param (0 none): the game's world does it
                xs = split_top(rest[4:].strip())
                if len(xs) not in (2, 3) or not re.fullmatch(r"\w+", xs[1].strip()):
                    raise AnimError(f"{where}: tell cell <cell>, <event>[, <value>]")
                cell = Expr(xs[0], defines, params, False, where, kinds=kinds, timers=timers, tables=tables, games=games, game_vars=game_vars)
                value = Expr(xs[2] if len(xs) == 3 else "0", defines, params, False, where, kinds=kinds, timers=timers, tables=tables, games=games, game_vars=game_vars)
                at = len(code)
                code += struct.pack("<BB", OP["CELL"], 0xFF) + cell.code() + value.code()
                event_fixups.append((at + 1, xs[1].strip(), where))
            elif word == "appear":
                # an actor of a kind comes where the player is, told an event, at x, y, facing left or not: the game's;
                # with: params given to it, worked out now (dgx_ge_anim_said_params)
                rest, split, given = re.sub(r"\s+with\s+", "\0", rest, count=1).partition("\0")
                given = given if split else None  # the text after with, None without it
                xs = [v.strip() for v in split_top(rest)]
                left = len(xs) == 5 and xs[4] == "left"
                if len(xs) not in (4, 5) or (len(xs) == 5 and not left) or not re.fullmatch(r"\w+", xs[0]) or not re.fullmatch(r"\w+", xs[1]):
                    raise AnimError(f"{where}: appear <kind>, <event>, <x>, <y>[, left]")
                if xs[0].isdigit():
                    kind = _int(xs[0], 0, 65535, where)
                elif kinds and xs[0] in kinds:
                    kind = kinds[xs[0]]
                else:
                    raise AnimError(f"{where}: no kind '{xs[0]}' to appear")
                ex, ey = (Expr(v, defines, params, False, where, kinds=kinds, timers=timers, tables=tables, games=games, game_vars=game_vars) for v in xs[2:4])
                at = len(code)
                if given is None:
                    code += struct.pack("<BHBB", OP["APPEAR"], kind, 0xFF, 1 if left else 0) + ex.code() + ey.code()
                else:
                    if own and xs[0] == own[0]:
                        child = sorted(params, key=lambda n: params[n][0])
                    elif xs[0] in kind_params:
                        child = kind_params[xs[0]]
                    else:
                        raise AnimError(f"{where}: appear {xs[0]} with: its params are not known (a kind added before, or this one)")
                    pairs = []
                    for item in split_top(given):
                        name, eq, value = item.partition("=")
                        name = name.strip()
                        if not eq or not value.strip():
                            raise AnimError(f"{where}: appear ... with <param> = <expression>, ...")
                        if name not in child:
                            raise AnimError(f"{where}: appear {xs[0]} with: '{name}' is no param of it")
                        pairs.append(bytes([child.index(name)]) + Expr(value.strip(), defines, params, False, where, kinds=kinds, timers=timers, tables=tables, games=games, game_vars=game_vars).code())
                    if not pairs or len(pairs) > 255:
                        raise AnimError(f"{where}: appear ... with <param> = <expression>, ...")
                    code += (struct.pack("<BHBB", OP["APPEAR_WITH"], kind, 0xFF, 1 if left else 0) + ex.code() + ey.code()
                             + bytes([len(pairs)]) + b"".join(pairs))
                event_fixups.append((at + 3, xs[1], where))
            elif word == "sense":
                # the nearest one: an actor of a kind (any) or a cell, within a radius, that makes where not 0; what it is into params
                m = re.fullmatch(r"(\w+)\s+within\s+(.+?)(\s+seen)?(?:\s+where\s+(.+?))?\s+into\s+(.+)", rest)
                if not m:
                    raise AnimError(f"{where}: sense <kind|any|cell> within <radius> [seen] [where <condition>] into <d>[, <dx>[, <dy>]][, <param> = <expression>]...")
                target = m.group(1)
                flags, kind = 0, 0xFFFF
                if target == "cell":
                    flags, its = 1, dict(ITS_CELL)
                elif target == "any":
                    its = dict(ITS_BODY)
                else:
                    if target.isdigit():
                        kind = _int(target, 0, 65534, where)
                    elif target in kinds:
                        kind = kinds[target]
                    else:
                        raise AnimError(f"{where}: no kind '{target}' to sense")
                    names = sorted(params, key=lambda n: params[n][0]) if own and target == own[0] else kind_params.get(target, [])
                    its = dict(ITS_BODY, **{n: i for i, n in enumerate(names)})
                # the radius: a number as it always was, or an expression of its own worked out at the step (flag 4, after where)
                rexpr = Expr(m.group(2), defines, params, False, where, kinds=kinds, timers=timers, tables=tables, games=games, game_vars=game_vars)
                if rexpr.constant() is not None:
                    radius, rcode = const(m.group(2), 0, 65535, where), b""
                else:
                    radius, rcode = 0, rexpr.code()
                    flags |= 4
                if m.group(3):
                    flags |= 2  # only one the look reaches, as the terrain veils it
                cond = Expr(m.group(4), defines, params, False, where, kinds=kinds, timers=timers, tables=tables, its=its, games=games, game_vars=game_vars).code() if m.group(4) else b"\x00"
                outs, copies = [], []
                for item in split_top(m.group(5)):
                    name, eq, value = item.partition("=")
                    name = name.strip()
                    if name != "_" and name not in params:
                        raise AnimError(f"{where}: sense into '{name}': no such param")
                    if eq:
                        if name == "_":
                            raise AnimError(f"{where}: sense: a copy goes into a param, not _")
                        copies.append(bytes([params[name][0]]) + Expr(value.strip(), defines, params, False, where, kinds=kinds, timers=timers, tables=tables, its=its, games=games, game_vars=game_vars).code())
                    elif copies or len(outs) == 3:
                        raise AnimError(f"{where}: sense into: d, dx, dy first, then <param> = <expression>")
                    else:
                        outs.append(0xFF if name == "_" else params[name][0])
                if len(copies) > 255:
                    raise AnimError(f"{where}: sense: too many copies")
                outs += [0xFF] * (3 - len(outs))
                code += struct.pack("<BBHH", OP["SENSE"], flags, kind, radius) + cond + rcode + bytes(outs) + bytes([len(copies)]) + b"".join(copies)
            elif word == "steer":
                # the velocity steered toward or away from a place (and its velocity), or wandering by an angle: Reynolds
                way, _, tail = rest.partition(" ")
                if way not in STEER:
                    raise AnimError(f"{where}: steer seek|flee|arrive|pursue|evade|wander ...")
                number, before, link, after = STEER[way]
                m = re.fullmatch(rf"(.+?)\s+{link}\s+(.+)", tail.strip())
                usage = {"seek": "steer seek <speed>, <force> to <dx>, <dy>", "flee": "steer flee <speed>, <force> from <dx>, <dy>",
                         "arrive": "steer arrive <speed>, <force>, <radius> to <dx>, <dy>",
                         "pursue": "steer pursue <speed>, <force> to <dx>, <dy>, <vx>, <vy>",
                         "evade": "steer evade <speed>, <force> from <dx>, <dy>, <vx>, <vy>",
                         "wander": "steer wander <speed>, <force>, <spread> angle <param>"}[way]
                if not m:
                    raise AnimError(f"{where}: {usage}")
                first, second = split_top(m.group(1)), split_top(m.group(2))
                if len(first) != before or len(second) != after or not all(first) or not all(second):
                    raise AnimError(f"{where}: {usage}")
                angle = 0xFF
                if way == "wander":
                    if second[0] not in params:
                        raise AnimError(f"{where}: steer wander: angle <param>, no param '{second[0]}'")
                    angle, second = params[second[0]][0], []
                exprs = [Expr(v, defines, params, False, where, kinds=kinds, timers=timers, tables=tables, games=games, game_vars=game_vars).code() for v in first + second]
                code += struct.pack("<BBBB", OP["STEER"], number, angle, len(exprs)) + b"".join(exprs)
            elif word == "vanish":
                if rest:
                    raise AnimError(f"{where}: vanish, alone")
                code += bytes([OP["VANISH"]])
            elif word in ("press", "clear"):
                # a button of the map pressed as if trodden on; what lies in a cell gone: the game's world does it
                if not rest:
                    raise AnimError(f"{where}: {word} <cell>")
                code += bytes([OP[word.upper()]]) + Expr(rest, defines, params, False, where, kinds=kinds, timers=timers, tables=tables, games=games, game_vars=game_vars).code()
            elif word == "tell":
                words = rest.split()
                if len(words) != 2 or words[0] != "holder":
                    raise AnimError(f"{where}: tell holder <event>, or tell cell <cell>, <event>[, <value>]")
                at = len(code)
                code += struct.pack("<BBB", OP["TELL"], 0, 0xFF)
                event_fixups.append((at + 2, words[1], where))
            elif word == "masks":
                bits = 0
                for a in args:
                    bits |= 1 << mask_of(a, where)
                code += struct.pack("<BH", OP["MASKS"], bits)
            elif word == "goto" and re.search(r"\sif\s", rest):
                m = re.fullmatch(r"(\w+)\s+if\s+(.+)", rest)
                if not m:
                    raise AnimError(f"{where}: goto <label or script> if <expression>")
                e = Expr(m.group(2), defines, params, False, where, kinds=kinds, timers=timers, tables=tables, games=games, game_vars=game_vars)
                fixups.append((len(code), m.group(1), where, True))
                code += b"\0\0\0\0" + e.code()
            elif word == "goto":
                fixups.append((len(code), rest, where))
                code += b"\0\0\0"
            else:
                raise AnimError(f"{where}: no such statement '{word}'")

    if not scripts:
        raise AnimError("no script")
    if script_at[scripts[-1]] == len(code):
        # an empty script before another runs on into it; the last has nothing to run, the engine opens no such text
        raise AnimError(f"script {scripts[-1]}: no statements, and it is the last: end it with hold")
    if len(scripts) > 255:
        raise AnimError(f"{len(scripts)} scripts, 255 at most")
    for at, name, where in event_fixups:
        if name not in events and shared:
            events.append(name)  # an event of the pack: whoever is met may react to it
        if name not in events:
            raise AnimError(f"{where}: no event '{name}'")
        if events.index(name) > 254:
            raise AnimError(f"{where}: 255 events at most")
        code[at] = events.index(name)
    for at, name, where, *conditional in fixups:
        if conditional:
            # GOTO_IF: a script (1, its number) or a label (0, its offset), the expression after
            if name in script_at:
                code[at:at + 4] = struct.pack("<BBH", OP["GOTO_IF"], 1, scripts.index(name))
            elif name in labels:
                code[at:at + 4] = struct.pack("<BBH", OP["GOTO_IF"], 0, labels[name][0])
            else:
                raise AnimError(f"{where}: no script or label '{name}'")
            continue
        if name in script_at:
            # SCRIPT takes two bytes of the three kept: the third is never reached, the step goes elsewhere
            code[at:at + 3] = struct.pack("<BBx", OP["SCRIPT"], scripts.index(name))
        elif name in labels:
            code[at:at + 3] = struct.pack("<BH", OP["GOTO"], labels[name][0])
        else:
            raise AnimError(f"{where}: no script or label '{name}'")

    index = {s: i for i, s in enumerate(scripts)}
    keys_at = 0
    late = []  # talks named for the pack to number: (where in the code, the name)
    if keys_blocks or takes:
        keys_at = keys_code(code, keys_blocks, index, groups, declared, events, defines, params, kinds, timers, tables, games, game_vars) + 1
    if takes:
        # past the table of the keys rules: where the take rules lie + 1, then they
        block = bytes([len(takes)])
        for event, how, point, tell, talk, where in takes:
            if event not in declared:
                raise AnimError(f"{where}: take on {event}: no such event of this animation")
            if tell is not None and tell not in events:
                if not shared:
                    raise AnimError(f"{where}: take: no event '{tell}'")
                events.append(tell)  # an event of the pack, the taker's: whoever takes may answer it
            if tell is not None and events.index(tell) > 254:
                raise AnimError(f"{where}: 255 events at most")
            if isinstance(talk, str):
                late.append((len(code) + 2 + len(block) + 4, talk))  # in the code, for now
                talk = 0xFFFF
            block += struct.pack("<BBBBH", events.index(event), how, point, 0xFF if tell is None else events.index(tell), talk)
        code += struct.pack("<H", len(code) + 2 + 1) + block
        if len(code) > 65535:
            raise AnimError("the code is too large with its take rules")

    matrix = [[(0, 0)] * len(events) for _ in scripts]
    filled = {}  # (script, event) -> where it was filled
    for event, source, target, when, where in rules:
        if event not in declared:
            raise AnimError(f"{where}: no event '{event}'")
        if target not in index:
            raise AnimError(f"{where}: no script '{target}'")
        if source in groups:
            rows = groups[source]
        elif source in index:
            rows = [source]
        else:
            raise AnimError(f"{where}: no script or group '{source}'")
        if len(set(rows)) != len(rows):
            raise AnimError(f"{where}: group '{source}' names a script twice")
        for r in rows:
            if r not in index:
                raise AnimError(f"{where}: group '{source}' has '{r}', which is no script")
            cell = (index[target] + 1, when)
            key = (r, event)
            if key in filled and matrix[index[r]][events.index(event)] != cell:
                raise AnimError(f"{where}: '{r}' on '{event}' is given otherwise at {filled[key]}")
            filled.setdefault(key, where)
            matrix[index[r]][events.index(event)] = cell

    names = sorted(params, key=lambda n: params[n][0])
    # the rules as written, each once, by event and then source (the engine finds an event's by halves), and the
    # groups they name, each a bitmap of its scripts, in the order the groups are declared
    named = [g for g in groups if any(source == g for _, source, _, _, _ in rules)]
    kept = sorted({(events.index(event), 1 if source in groups else 0, named.index(source) if source in groups else index[source],
                    index[target] + 1, when) for event, source, target, when, _ in rules})
    if any(e > 255 for e, _, _, _, _ in kept):
        raise AnimError(f"a rule of event {events[max(e for e, _, _, _, _ in kept)]}: 256 events at most")
    if len(named) > 256:
        raise AnimError("the rules name more than 256 groups")
    if len(code) > 65535 or len(kept) > 65535:
        raise AnimError("the code or the matrix is too large")
    bitmaps = b""
    for g in named:
        bits = bytearray((len(scripts) + 7) // 8)
        for m in groups[g]:
            bits[index[m] >> 3] |= 1 << (index[m] & 7)
        bitmaps += bytes(bits)
    blob = struct.pack("<IHHHHHHBBH", MAGIC, VERSION, len(scripts), len(events), len(params), len(code), len(kept), pockets, stack, keys_at)
    blob += b"".join(struct.pack("<H", script_at[s]) for s in scripts)
    blob += b"".join(struct.pack("<h", params[n][1]) for n in names)
    blob += b"".join(struct.pack("<BBBB", e, s, t, w | (WHEN_GROUP if g else 0)) for e, g, s, t, w in kept)
    blob += bitmaps
    blob += bytes(code)
    blob += bytes(table_bytes)  # none: the blob as it was without tables
    at_code = len(blob) - len(table_bytes) - len(code)
    return Assembled(bytes(blob), scripts, list(events), names, list(games), tuple((at_code + at, name) for at, name in late))
