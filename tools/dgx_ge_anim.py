"""
The language DGX-GE had for its scripts before Tcl (.anim), up to 0.8: scripts of frames and the rules of passing
between them. The engine plays it no more; dgx_ge_anim_tcl.py translates it, by the grammar of its expressions here.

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

# the behaviours of steer by name: their number, how many numbers they take, the word before the place, how much a place says
STEER = {"seek": (0, 2, "to", 2), "flee": (1, 2, "from", 2), "arrive": (2, 3, "to", 2), "pursue": (3, 2, "to", 4),
         "evade": (4, 2, "from", 4), "wander": (5, 3, "angle", 1)}
TOUCH_SIDES = {"inside": 1, "below": 2, "above": 4, "left": 8, "right": 16, "front": 32, "back": 64, "beside": 24, "any": 31}
TIMER_ACTIONS = ("start", "stop", "hold", "go")

COMPARE = ("<", "<=", ">", ">=", "==", "!=")
FUNCS = {"min": 2, "max": 2, "abs": 1, "sin": 1, "cos": 1, "sqrt": 1, "exp": 1, "rnd": 1, "smoothstep": 1,
         "xor": 2, "bits": 1, "bit": 1, "field": 3}
KEY_HOW = {"key": 0, "fresh": 1, "pressed": 2}  # key(): held; fresh(): held and not used by a move; pressed(): went down this tick
KEYS_WORDS = ("event", "use", "signal", "stop", "include")  # what a line of keys rules does


class AnimError(Exception):
    pass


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
    An atom, a number or a name, is read by the one who knows the names (atom).
    """

    def __init__(self, text, allow_t, where):
        """allow_t: a path, where t is a name."""
        self.where = where
        self.tokens = re.findall(r"0[xX][0-9a-fA-F]+|\d+\.?\d*|\.\d+|[A-Za-z_]\w*|<=|>=|==|!=|[-+*/%&|(),<>]|\S", text)
        self.i = 0
        self.allow_t = allow_t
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
        raise NotImplementedError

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


def half_away(value):
    """Rounded as the engine rounds (lroundf): a half away from zero."""
    return int(math.floor(abs(value) + 0.5)) * (1 if value >= 0 else -1)


def without_ms(text):
    """The time of a frame without its unit: 83ms, (speed)ms, TICK ms; fall_ms is a name, not fall_ and ms."""
    text = text.strip()
    m = re.search(r"([A-Za-z0-9_]*)ms$", text)
    return text[:-2].rstrip() if m and (not m.group(1) or m.group(1)[0].isdigit()) else text
