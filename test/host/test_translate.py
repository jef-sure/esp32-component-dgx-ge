"""
Scripts of .anim translated into Tcl (tools/dgx_ge_anim_tcl.py): what each statement becomes, the names and comments
kept, what is told to a person and what is refused; and expressions made by dice, always the same. Then the packer builds
the translations of every text here, of the robot of hello, the lives of cells and parity.anim: into the directory given,
was.pack with the kinds in .anim and now.pack with the same translated, their scripts for test_translate.c to play side by
side (kinds.txt); and tcl_parity.tcl, the scripts of test_tcl_parity.c with the class PARITY translated in place of the one
written by hand.
"""
import os
import random
import re
import shutil
import subprocess
import sys

here = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(here, "..", "..", "tools"))
import dgx_ge_anim_tcl  # noqa: E402
from dgx_ge_anim import AnimError  # noqa: E402
from dgx_ge_anim_tcl import translate  # noqa: E402
from dgx_ge_pack import Pack  # noqa: E402

out = os.path.abspath(sys.argv[1])
shutil.rmtree(out, ignore_errors=True)
os.makedirs(out)
failed = []
kinds = []  # (name, its text in .anim, in Tcl) of all that is built and played


def check(ok, what):
    if not ok:
        failed.append(what)


def has(what, made, *lines):
    """The lines, one after another, stand in the text made (however far they are set in)."""
    want = "\n".join(line.strip() for line in "\n".join(lines).strip().splitlines())
    check(want in "\n".join(line.strip() for line in made.splitlines()), f"{what}: no\n{want}\nin\n{made}")


def translated(name, text, *notes, play=True):
    """
    The translation of a text as the kind of that name; notes: words of each line it tells a person, in order. play: the
    packer builds it, and it does what the text does.
    """
    made, told = translate(text, name, name + ".anim")
    check(len(told) == len(notes) and all(n in t for n, t in zip(notes, told)), f"{name}: it tells {told}, not {notes}")
    if play:
        kinds.append((name, text, made))
    return made


def refused(what, text, *words):
    """The translation ends with an error that has the words."""
    try:
        translate(text, "K", "k.anim")
    except AnimError as e:
        check(all(w in str(e) for w in words), f"{what}: {e}")
        return
    check(False, f"{what}: translated")

# --- where a script goes on --------------------------------------------------------------------------------------------
made = translated("ENDS", """
event hit
param n 0
script stand
    add n 1
    frame STAND 40ms
    goto stand
script walk
    dx 1
label tick
    frame STAND 30ms
    goto tick if n < 5
    goto run
script run
    frame WALK_1 30ms
    add n 1
script leap
    frame WALK_2 30ms
    goto run if n % 3
    goto leap
script rest
    frame STAND 10ms
    hold
on hit: stand -> walk now
on hit: run -> rest end
on hit: leap -> rest branch
""")
has("the goto of a script to itself is not written", made, "method stand {} {", "incr n 1", "frame STAND 40", "}")
has("into a label", made, "method walk {} {", "dx 1", "tailcall my Tick", "}")
has("a goto to a label and to another script", made, "method Tick {} {", "frame STAND 30", "if {$n < 5} {goto Tick}", "goto run", "}")
has("into a script", made, "method run {} {", "frame WALK_1 30", "incr n 1", "tailcall my leap", "}")
# the one in run runs on into leap: its script is run still, and the goto leads it to leap
has("a goto one in another script may come to is written", made, "if {int(fmod($n, 3))} {goto run}", "goto leap", "}")

made = translated("NAMES", """
event hit
param amount 3
param n 0
script set
    add amount -1
    frame STAND 40ms
    goto next if amount < 0
script next
    set n amount * 2
    appear NAMES, hit, 1, 2 with amount = n
    frame WALK_1 40ms
    goto label
label label
    frame STAND 20ms
    goto set
script Label
    frame STAND 20ms
    hold
script _low
    path x: 3 * t, y: 0
    frame STAND 20ms
    hold
group Label: set, next
on hit: Label -> Label now
""", "script set is set_", "script next is next_", "group Label is Label_", "param amount is amount_")
has("a script named as a command, a param as a field", made, "method set_ {} {", "incr amount_ -1", "frame STAND 40", "if {$amount_ < 0} {goto next_}")
has("a param of its own kind given", made, "appear NAMES hit 1 2 -with [list amount_ $n]")
has("a method a class does not export by itself", made, "export Label _low _low_x _low_y")
has("a label like a script, and a group", made, "goto Label_2")
has("the group before the script", made, "group Label_ set_ next_", "on hit Label_ Label now")

made = translated("TWICE", "script set\n    frame STAND 20ms\n    goto set_\nscript set_\n    frame WALK_1 20ms\n    goto set\n",
                  "TWICE.anim:1: the script set is set_ here", "TWICE.anim:4: the script set_ is set_2 here")
has("a script whose name another has got", made, "goto set_2")

# --- numbers -----------------------------------------------------------------------------------------------------------
made = translated("DIVIDES", """
event hit
define tick 1000 / 80
define third 1 / 3
define wide sin(1) * 100
param a 7
param b 2
param c tick
script s
    velocity a / 2, 5 / b
    set a a / b * 3
    accel (a + 1) / b, 7 / 2
    set b (b + 1) / 2
    frame STAND (tick / 3)ms
    dx tick
    set c wide * a / third
    set a rnd(9) / 4
    set b rnd(5)
    hold
""")
has("a constant divided", made, "const tick [expr {1000 / 80.0}]", "const third [expr {1 / 3.0}]", "const wide 84.1470985  ;# sin(1) * 100")
has("a param of a fraction", made, "set c 13  ;# tick")
has("divided with a point, and never by 0", made, "velocity [expr {$a / 2.0}] [expr {$b != 0 ? 5.0 / $b : 0.0}]",
    "set a [expr {round(($b != 0 ? double($a) / $b : 0.0) * 3)}]", "accel [expr {$b != 0 ? double($a + 1) / $b : 0.0}] [expr {7 / 2.0}]",
    "set b [expr {round(($b + 1) / 2.0)}]", "frame STAND [expr {round($tick / 3)}]", "dx [expr {round($tick)}]")

made = translated("RESTS", """
table chance 5 -3 8
param a 7
param n -5
script s
    set a a % 3
    add n 1
    set a (n & 7) % 3
    set a n % (rnd(3) + 1)
    set a 17 % n
    frame STAND 20ms
    set a chance[n]
    set a chance[rnd(2)] + chance[1] + chance[7]
    set a chance[n & 3]
    set a sqrt(n) + sqrt(n * 0 + 4)
    set a bit(n) + field(n, 4, 3) + field(n, 28, 4) + bits(n) + xor(n, 3)
    frame (WALK_1 + (n & 1)) 20ms
    set a in(chance, a) or not (n > 3 and a < 2) ? -n : abs(n)
    set a rnd(5 / 2) + rnd(n)
    frame WALK_1 20ms
    hold
""", "RESTS.anim:17: frame takes n for the param")
has("the rest of a number that may be below 0", made, "set a [expr {int(fmod($a, 3))}]", "incr n 1", "set a [expr {($n & 7) % 3}]",
    "set a [expr {int(fmod($n, [rnd 3] + 1))}]", "set a [expr {$n != 0 ? int(fmod(17, $n)) : 0}]")
has("a table read outside it", made, "set a [expr {$n >= 0 && $n <= 2 ? [lindex $chance $n] : 0}]",
    "set a [expr {[lindex $chance [rnd 2]] + [lindex $chance 1] + 0}]", "set a [expr {($n & 3) <= 2 ? [lindex $chance [expr {$n & 3}]] : 0}]",
    "set a [expr {round(sqrt(max(0, $n)) + sqrt($n * 0 + 4))}]",
    "set a [expr {($n >= 0 && $n <= 30 ? 1 << $n : 0) + (($n >>> 4) & 7) + ($n >>> 28) + bits($n) + ($n ^ 3)}]")
has("a picture worked out", made, "frame [expr {$WALK_1 + ($n & 1)}] 20")
has("a number cut to a whole one, not rounded", made, "set a [expr {[rnd [expr {int(5 / 2.0)}]] + [rnd $n]}]")

made = translated("PARTS", """
define K 2
table few 5 6 7 8
param p 45
param a 0
script s
    set a few[K & 1] * 10 + few[K % 2]
    frame STAND 20ms
    set a few[bits(3)] * 10 + few[bit(1)] + few[K | 1] + few[xor(K, 3)]
    frame STAND 20ms
    set a field(p, 1, K & 2)
    frame STAND 20ms
    set a field(p, K & 2, 3)
    frame STAND 20ms
    hold
""")
has("whole numbers worked out here stay whole", made, "set a [expr {[lindex $few [expr {$K & 1}]] * 10 + [lindex $few [expr {$K % 2}]]}]", "frame STAND 20",
    "set a [expr {[lindex $few [expr {bits(3)}]] * 10 + [lindex $few [expr {1 << 1}]] + [lindex $few [expr {$K | 1}]] + [lindex $few [expr {$K ^ 3}]]}]")
has("the places of a field too", made, "set a [expr {($p >>> 1) & 3}]", "frame STAND 20", "set a [expr {($p >>> 2) & 7}]")

made = translated("SIGNS", """
define K 1
define T1 -2 * TICK
define same TICK
define odd 7 % (TICK & 1)
param n 47
param a 0
script s
    set a n % T1
    frame STAND 20ms
    set a n % (TICK & 1) + n % same
    frame STAND 20ms
    set a 7 / (TICK & K) + 100 / T1
    frame STAND 20ms
    set a odd
    frame STAND 20ms
    add n -31
    goto s if n > -200
    hold
""")
has("a divisor made of constants of the pack may be 0 or below it", made, "set a [expr {$T1 != 0 ? int(fmod($n, $T1)) : 0}]", "frame STAND 20",
    "set a [expr {(($TICK & 1) != 0 ? int(fmod($n, $TICK & 1)) : 0) + ($same != 0 ? int(fmod($n, $same)) : 0)}]", "frame STAND 20",
    "set a [expr {round((($TICK & $K) != 0 ? 7.0 / ($TICK & $K) : 0.0) + ($T1 != 0 ? 100.0 / $T1 : 0.0))}]")
has("in a constant too", made, "const odd [expr {($TICK & 1) != 0 ? 7 % ($TICK & 1) : 0}]")
made = translated("BARE", "param n 47\nparam a 0\nscript s\n    set a 7 % NEG\n    set a n / TICK + n % (TICK)\n    set a 7 / ZERO\n    hold\n",
                  "BARE.anim:4: NEG is taken for a number above 0", "BARE.anim:5: TICK is taken for a number above 0", "BARE.anim:6: ZERO is", play=False)
has("a constant of the pack itself is trusted, and told of", made, "set a [expr {7 % $NEG}]", "set a [expr {round(double($n) / $TICK + int(fmod($n, $TICK)))}]")

made = translated("LOOKS", """
define HEX 0x10
define K 2
define F 2.0
table few 2 16 -3
define way in(few, 0x10)
define one K ? HEX : 2
define other TICK ? 0x10 : 2
define again other
param h 0x10
param p 16
param a 0
script s
    set a in(few, 0x10) + in(few, HEX) * 2 + in(few, 2.0) * 4 + in(few, F) * 8 + in(few, K) * 16
    frame STAND 20ms
    set a in(few, 2.5) + in(few, K * 8) * 2 + in(few, -3) * 4 + in(few, p) * 8 + in(few, HEX + 1) * 16
    frame STAND 20ms
    set a in(few, p ? 0x10 : 2) + in(few, p ? HEX : 2) * 2 + in(few, min(p, 0x10)) * 4
    frame STAND 20ms
    set p 0x10
    set a in(few, p) + in(few, h) * 2
    frame STAND 20ms
    set p a ? HEX : 0x2
    set game_var.score 0x10
    set a in(few, p) + in(few, game_var.score) * 2
    frame STAND 20ms
    set a in(few, one) + in(few, other) * 2 + in(few, again) * 4 + in(few, K ? HEX : 2) * 8
    frame STAND 20ms
    hold
""")
has("a number is looked for as a list has it", made,
    "set a [expr {(16 in $few) + (16 in $few) * 2 + (2 in $few) * 4 + (2 in $few) * 8 + ($K in $few) * 16}]")
has("one it may be written in another way", made, "set a [expr {(16 in $few) + ($other + 0 in $few) * 2 + ($again + 0 in $few) * 4 + (16 in $few) * 8}]")
has("one worked out here", made, "const way 1  ;# in(few, 0x10)")

made = translated("PICTURE", """
define far 2
param n 1
script s
    frame (WALK_1 + n) 20ms
    frame (STAND + far - n) (n * 20)ms
    frame (STAND + 1) 20ms
    hold
""", "PICTURE.anim:5: frame takes n for the param: a picture of that name", "PICTURE.anim:6: frame takes far for the define",
                  "PICTURE.anim:6: frame takes n for the param")
has("a picture worked out of a param", made, "frame [expr {$WALK_1 + $n}] 20", "frame [expr {$STAND + $far - $n}] [expr {$n * 20}]")

# --- what the actor does and is asked ----------------------------------------------------------------------------------
made = translated("SAYS", """
event hit, go
game far near
pockets 2
stack 3
define some 3
param n 3
param d 0
script s
    appear SAYS, go, x + n / 2, 20.5, left with n = n / 2, d = 7
    appear SAYS, go, 1, 2 with n = 4, d = 2.5
    set d count(SAYS) + count(3) + timer(clock) + music
    set d game.near * 2 + axis(lx) * 3 + key(fwd) + pressed(a) + fresh(b)
    set game_var.score game_var.score + 1
    add game_var.lives n / 2
    timer start clock
    music theme 500ms
    music volume 30% 2s
    music stop 1s
    tint 1, 0xFF40C0, n * 4
    tell cell n * 2, hit, 3
    tell cell 4, go
    tell holder go
    press 3
    clear n
    keep
    rotate to 90
    rotate n * 30
    frame STAND 20ms at 2, -1
    frame STAND (n * 10)ms at some, 1
    frame none 20ms
    frame 1 TICK
    vanish
    frame STAND 20ms
script t
    draw hand SAYS
    frame STAND 20ms
    release hand 20, n / 2
    carry off WALK_1
    shoot hand SAYS 20 -5
    shoot hand SAYS
    frame STAND 20ms
    stow hand
    release off
    steer wander 40, 20, 30 angle d
    steer seek 40, 20 to n, d / 2
    frame STAND 20ms
    goto t
on hit: s -> t now
take on go: pockets draw hand, event hit, talk 3
""")
has("a kind that appears, given fractions", made, "appear SAYS go [expr {$x + $n / 2.0}] 20.5 -left -with [list n [expr {round($n / 2.0)}] d 7]",
    "appear SAYS go 1 2 -with {n 4 d 3}")
has("what is asked", made, "set d [expr {[pocket count SAYS] + [pocket count 3] + [timer ms clock] + [music playing]}]",
    "set d [expr {round([game near] * 2 + [key axis lx] * 3 + [key held fwd] + [key pressed a] + [key fresh b])}]",
    "set ::game(score) [expr {$::game(score) + 1}]", "incr ::game(lives) [expr {round($n / 2.0)}]")
has("what is said", made, "timer start clock", "music play theme -fade 500", "music volume 30 -fade 2000", "music stop -fade 1000",
    "tint 1 0xFF40C0 [expr {$n * 4}]", "cell tell [expr {$n * 2}] hit 3", "cell tell 4 go", "tell holder go", "cell press 3", "cell clear $n",
    "world keep", "rotate 90 -to", "rotate [expr {$n * 30}]", "frame STAND 20 -at {2 -1}", "frame STAND [expr {$n * 10}] -at [list $some 1]",
    "frame none 20", "frame 1 $TICK", "vanish")
has("hands", made, "pocket draw hand SAYS", "frame STAND 20", "release hand 20 [expr {$n / 2.0}]", "carry off WALK_1", "shoot hand SAYS 20 -5",
    "shoot hand SAYS", "frame STAND 20", "pocket stow hand", "release off", "set d [steer wander 40 20 30 $d]", "steer seek 40 20 $n [expr {$d / 2.0}]")
has("what stands after the class", made, "pockets 2", "stack 3", "on hit s t now", "take go pockets -draw hand -event hit -talk 3")

made = translated("CALLED", """
event hit, go
param d 0
param found 0
param k 0
script s
    path x: d * t, y: 5 * t * t
    frame STAND 100ms
    sense any within 60 where its.vx >= 0 and d < 40 into d, _, found, k = its.vx / 2, found = k
    sense cell within d * 2 seen into d
    sense CALLED within 90 into _, d, k = its.k + 1
    path x: d * t, y: 9 * t
    frame STAND 100ms
script t
    path x: d * t, y: 5 * t * t
    frame WALK_1 100ms
    hold
on go: s -> t now
on hit: t -> s now
keys alive
    # nothing more
    stop if d > 200
keys count
    signal 4 if k > 3
keys s, t
    include alive
    include count
    event go, use a, stop if fresh(a)
    use arrows
    event hit if key(b)      # b too
""")
has("the methods of a path, one for the same formula", made, "path s_x s_y2", "frame STAND 100", "tailcall my t", "}", "", "method t {} {", "path s_x s_y")
has("a sense", made, "sense where any 60 s_fits s_found", "sense find cell [expr {$d * 2}] s_found2 -seen", "sense find CALLED 90 s_found3")
has("the methods the actor calls are exported", made, "method s_x {t} {expr {$d * $t}}", "method s_y {t} {expr {5 * $t * $t}}")
has("the condition of a sense, and what it writes", made, "method s_fits {} {expr {[its vx] >= 0 && $d < 40}}", "",
    "method s_found {found_ dx dy} {", "set d $found_", "set found $dy", "if {$found_ >= 0} {", "set k [expr {round([its vx] / 2)}]", "set found $k", "}")
check("unexport" not in made and not re.search(r"export", made), f"a method the actor calls, not exported:\n{made}")
has("a piece of the rules of keys", made, "method Keys_alive {} {", "# nothing more", "if {$d > 200} {return 1}", "return 0", "}")
has("the rules of keys", made, "method keys_s {} {", "if {[my Keys_alive]} {return}", "my Keys_count", "if {[key fresh a]} {send go; key use a; return}",
    "key use arrows", "if {[key held b]} {send hit}  ;# b too", "}")
has("whose they are", made, "keys keys_s s t")

made = translated("TOUCHES", """
event hit, land, lost
define feet 1
param n 0
script s
    masks BODY 2
    hit 2 on 1 BODY damage 3 event hit recoil lost
    hit BODY on 1 damage -2
    contact on land
    contact feet below within 2 on land off lost first within 8
    contact 2 beside off lost
    frame STAND 30ms
    velocity 0 60
    masks
    contact 2 off
    frame STAND 300ms
    contact off
script t
    hit 2 on 1
    frame STAND 30ms
    hold
on land: s -> t end
on lost: s -> t branch
""", "TOUCHES.anim:10: contact takes feet for the define")
has("masks, hits and contacts", made, "masks BODY 2", "hit 2 -damage 3 -event hit -recoil lost 1 BODY", "hit BODY -damage -2 1", "contact on land",
    "contact watch $feet below -within 2 -on land -off lost -first 8", "contact watch 2 beside -off lost")
has("no more of them", made, "masks", "contact unwatch 2", "frame STAND 300", "contact off")

made = translated("MASKED", """
define base 1
define feet 0x1
param n 0
script s
    masks base+1 feet (base-1)
    hit base+1 on base*2-1 0 damage 3
    contact base+1 below within 2 on land
    frame STAND 30ms
    contact base+1 off
    frame STAND 30ms
    masks SLOT-1
    hold
event land
""", "MASKED.anim:6: masks takes feet for the define: a mask of that name")
has("masks worked out", made, "masks [expr {$base + 1}] $feet [expr {$base - 1}]", "hit [expr {$base + 1}] -damage 3 [expr {$base * 2 - 1}] 0",
    "contact watch [expr {$base + 1}] below -within 2 -on land", "frame STAND 30", "contact unwatch [expr {$base + 1}]", "frame STAND 30",
    "masks [expr {$SLOT - 1}]")
refused("a mask of a param", "param n 1\nscript s\n    masks n+1\n", "k.anim:3", "'n+1'", "constant")

# --- comments ----------------------------------------------------------------------------------------------------------
made = translated("COMMENTS", """# Of the whole { text.

# the events
event hit    # of all
# a rate
define rate 3  # so often

# what it has \\
param n 2    # two }
# it stands
script s     # here
    # before the frame

    frame STAND 20ms  # shown {
    # after it
    goto s
    # and nothing more

# it walks
script walk
    frame WALK_1 20ms
    goto walk  # and again
# rules
on hit: s -> walk now  # at once
# the end
""")
has("comments before the class", made, "# COMMENTS: translated from COMMENTS.anim by tools/dgx_ge_anim_tcl.py", "", r"# Of the whole \{ text.", "",
    "# the events", "# of all", "enum event hit", "# a rate", "const rate 3  ;# so often")
has("comments of params", made, "constructor {} {", "# what it has", r"set n 2  ;# two \}", "}")
has("comments of a script", made, "# it stands", "# here", "method s {} {", "# before the frame", "", r"frame STAND 20  ;# shown \{", "# after it",
    "# and nothing more", "}", "", "# it walks", "method walk {} {", "frame WALK_1 20", "# and again", "}")
has("comments of rules", made, "# rules", "on hit s walk now  ;# at once", "# the end")

made = translated("ESCAPED", r"""
script s
    # one \{
    frame STAND 20ms  # } and \} there
    # { and }
    hold  # two \\{ of them \
""")
has("a brace that has its backslash already", made, r"# one \{", r"frame STAND 20  ;# \} and \} there", "# { and }", r"hold  ;# two \\\{ of them")

many = [f"a_rather_long_name_of_a_script_{i}" for i in range(9)]
made = translated("LONG", "event hit\non hit: all -> " + many[0] + " now\n" + "".join(f"script {s}\n    frame STAND 20ms\n    hold\n" for s in many)
                  + "group all: " + ", ".join(many) + "\n")
check(all(len(line) <= 120 for line in made.splitlines()), f"a line too long:\n{made}")
check(made.index("\ngroup all") < made.index("\non hit"), f"a group after the rule that names it:\n{made}")

# --- what a person must look at ----------------------------------------------------------------------------------------
made = translated("HITS", """
event hit
script s
    hit 2 on 1
    signal 1
    goto l
label l
    signal 2
    hit 1 on 1
    frame STAND 20ms
    hit 0 on 1
    frame STAND 20ms
    hold
""", "TODO: the hits said before in this step", play=False)
has("hits of one step said apart", made, "signal 2", "# TODO: the hits said before in this step were over with these in .anim: here they stay, and go together", "hit 1 1")
check(made.count("TODO") == 1, f"one TODO:\n{made}")
made = translated("DICE", "event hit\ntable few 1 2\nscript s\n    dx 5\n    frame STAND (few[rnd(3)] * 9 / rnd(2))ms\n    hold\n",
                  "DICE.anim:5: TODO: few[...] of [rnd 3]", "DICE.anim:5: TODO: division by [rnd 2]", play=False)
has("a number of dice where it would be an error", made, "# TODO: few[...] of [rnd 3], dice in it: outside 0..1 it was 0, here it is not")
made = translated("CAST", """
param p 0
param a 0
script s
    set a rnd(9) / 3 + rnd(9) % 4
    set a rnd(9) / p
    set a rnd(9) % p
    set a rnd(9) / 0
    set a field(rnd(9), 40, 1)
    frame STAND 20ms
    hold
""", *[f"CAST.anim:{n}: TODO: {what} of" for n, what in ((6, "division"), (7, "the rest of a division"), (8, "division"), (9, "field"))], play=False)
has("dice that are not cast where .anim cast them", made, "set a [expr {round([rnd 9] / 3.0 + [rnd 9] % 4)}]",
    "# TODO: division of double([rnd 9]) by $p: .anim still cast the dice in it when that is 0, here they are not cast then, and every later cast is another",
    "set a [expr {round($p != 0 ? double([rnd 9]) / $p : 0.0)}]")
made = translated("MANY", "event hit\nscript s\n" + "    hit 0 on 1\n" * 5 + "    frame STAND 20ms\n    hold\n", "TODO: 5 hits at once", play=False)
has("more hits than an actor has", made, "method s {} {", "# TODO: 5 hits at once: an actor has 4, unless the game's build gives it more", "hit 0 1")
made = translated("OWN", "param amount 2\nparam n 0\nscript s\n    sense OWN within 90 into _, n = its.amount\n    frame STAND 20ms\n    hold\n", "param amount is amount_")
has("a param of its own kind, sensed", made, "set n [its amount_]")
translated("OTHER", "param d 0\nscript s\n    sense K within 9 into d, d = its.amount\n    hold\n", "OTHER.anim:3: TODO: the param amount of the other kind",
           play=False)
made = translated("FALLS", "script s\n    frame STAND 20ms\n", "TODO: the script s, the last, ends")
has("a script that ends the text holds", made, "frame STAND 20", "# TODO: the script ended with no goto and no hold: see where it is to go", "hold", "}")
made = translated("RUNS_OFF", "event hit\nscript s\n    frame STAND 20ms\nkeys s\n    event hit\n", "TODO: the script s, the last, ends", play=False)
has("one that ran on into the code of the rules of keys", made, "# TODO: the script ended with no goto and no hold: see where it is to go", "hold", "}")

made = translated("RULES", """
event end
script rest
    hold
script ended
    press 9
    go next    # up the stairs
    goto rest
on end: rest -> ended now
""", play=False)
has("the rules of a map", made, "cell press 9", "go next  ;# up the stairs", "goto rest")
refused("no exit", "script s\n    go\n    hold\n", "k.anim:2")

refused("a path of the velocity", "script s\n    path x: now * t, y: 0\n    hold\n", "k.anim:2", "now in a path")
refused("a path of dice", "script s\n    path x: rnd(3) * t, y: 0\n    hold\n", "k.anim:2", "rnd in a path")
refused("a constant of a function not known here", "define a min(TICK, 3)\n", "k.anim:1", "min(TICK, 3)", "with no function")
refused("a table of constants not known here", "table a 1 TICK\n", "k.anim:1", "table a")
refused("a param of a fraction not known here", "param a TICK / 2\n", "k.anim:1", "TICK / 2")
refused("a rule that is none", "script s\n    hold\non hit: s now\n", "k.anim:3", "not a statement as the assembler of .anim takes it")
for line in ("frame STAND", "frame (STAND 20ms", "set a", "goto a if", "velocity 1", "rotate", "path x: t", "path y: t, x: t", "steer", "steer seek 1",
             "steer over 1 to 2",
             "contact", "contact BODY", "contact BODY below on", "hit 1 2", "hit 1 on 2 damage", "carry hand", "shoot hand", "release", "music", "music volume",
             "music theme soon", "tell", "tell holder", "tell cell 1", "appear K, go, 1", "appear K, go, 1, 2 with n", "sense K within 9", "sense K into n",
             "sense K within 9 into n = ", "dx"):
    refused(f"a statement that is none: {line}", f"param n 1\nscript s\n    {line}\n    hold\n", "k.anim:3:")
for line in ("define", "define a", "table", "table a", "param a", "take on a", "take a: hold", "take on a: draw", "pockets", "keys", "script", "label"):
    refused(f"a declaration that is none: {line}", f"event a\n{line}\n", "k.anim:2:")
for line in ("event", "signal", "stop if", "use"):
    refused(f"a rule of keys that is none: {line}", f"script s\n    hold\nkeys s\n    {line}\n", "k.anim:4:")
refused("a piece of keys that is none", "script s\n    hold\nkeys s\n    include alive\n", "k.anim:4", "include alive")
refused("no such statement", "script s\n    leap 3\n", "k.anim:2", "no such statement 'leap'")

# --- as a program ------------------------------------------------------------------------------------------------------
def run(text, *options):
    path = os.path.join(out, "a kind.anim")
    with open(path, "w", encoding="utf-8") as f:
        f.write(text)
    tool = os.path.join(here, "..", "..", "tools", "dgx_ge_anim_tcl.py")
    return subprocess.run([sys.executable, "-I", tool, path, *options], capture_output=True, text=True)


done = run("param amount 1\nscript s\n    hold\n")
check(done.returncode == 0 and "oo::class create A_KIND {" in done.stdout and done.stderr.startswith("a kind.anim:1: the param amount"), f"to the standard output: {done}")
done = run("script s\n    hold\n", "-o", os.path.join(out, "made.tcl"), "--class", "DOOR")
with open(os.path.join(out, "made.tcl"), encoding="utf-8") as f:
    check("oo::class create DOOR {" in f.read() and (done.returncode, done.stdout, done.stderr) == (0, "", ""), f"to a file: {done}")
done = run("script s\n    leap 3\n", "-o", os.path.join(out, "none.tcl"))
check(done.returncode == 1 and done.stderr == "a kind.anim:2: no such statement 'leap'\n" and not os.path.exists(os.path.join(out, "none.tcl")), f"a mistake: {done}")

# a mistake of the translator itself is not laid on the text
frame = dgx_ge_anim_tcl.Translator.frame
dgx_ge_anim_tcl.Translator.frame = lambda *_: {}["none"]
sys.argv, argv = ["dgx_ge_anim_tcl.py", os.path.join(out, "a kind.anim")], sys.argv
with open(sys.argv[1], "w", encoding="utf-8") as f:
    f.write("script s\n    frame STAND 20ms\n    hold\n")
try:
    dgx_ge_anim_tcl.main()
    check(False, "a mistake of the translator: it went on")
except SystemExit as e:
    check(str(e.code).startswith("a kind.anim:2: an error of the translator, not of the text: KeyError"), f"a mistake of the translator: {e.code}")
dgx_ge_anim_tcl.Translator.frame, sys.argv = frame, argv

# --- expressions made by dice, always the same -------------------------------------------------------------------------
dice = random.Random(20261222)
HEAD = """define K 2
define M -3
define Z 0
define HEX 0x10
define F 2.5
define T1 -2 * TICK
define T2 TICK & 1
table few 2 16 -3 7 0
param p -21
param q 9
param a 0
param b 0
param c 0
param d 0
"""
SMALL = ("p", "q", "K", "M", "Z", "HEX", "F", "T1", "T2", "TICK", "NEG", "ZERO", "0", "1", "2", "3", "7", "0x10", "2.0", "0.5", "x", "rnd(5)")


def some(depth):
    """An expression, of numbers that stay small: past 32 bits the two are not the same."""
    if depth == 0:
        return dice.choice(SMALL)
    a, b = some(dice.randrange(depth)), some(depth - 1)
    if dice.random() < 0.5:
        a, b = b, a
    way = dice.randrange(17)
    if way < 4:
        op = dice.choice(("+", "-", "/", "%", "&", "|", "and", "or"))
        return f"{a} {op} {b}" if dice.random() < 0.4 else f"({a}) {op} ({b})"
    if way < 6:  # they do not chain
        return f"(({a}) {dice.choice(('<', '<=', '>', '>=', '==', '!='))} ({b}))"
    c = dice.choice(SMALL)
    first, count = dice.choice(("K", "0", "K & 1", "3", "40")), dice.choice(("K", "3", "Z", "bits(7)"))
    return (f"({a}) % ({b})", f"({a}) / ({b})", f"({a}) * {c}", f"-({a})", f"(not ({a}))", f"(({a}) ? {b} : {c})", f"few[{a}]", f"in(few, {a})",
            f"{dice.choice(('min', 'max', 'xor'))}({a}, {b})", f"{dice.choice(('bits', 'abs', 'sqrt', '-'))}({a})", f"field({a}, {first}, {count})")[way - 6]


def plain(text):
    """Whether the translation of a text has nothing to tell a person."""
    return not translate(text, "DICE_", "dice.anim")[1]


compared, marked = [], 0
while len(compared) < 360:
    text = some(dice.randrange(1, 5))
    if plain(f"{HEAD}script s\n    set a {text}\n    hold\n"):
        compared.append(text)
    else:
        marked += 1
check(0 < marked < len(compared), f"{marked} expressions a person is told of, of {marked + len(compared)}")
for i in range(0, len(compared), 4):
    sets = "".join(f"    set {name} {text}\n" for name, text in zip("abcd", compared[i:i + 4]))
    translated(f"DICE_{i // 4}", f"{HEAD}script s\n{sets}    frame STAND 20ms\n    add p 5\n    add q -2\n    goto s if p < 40\n    hold\n")

# --- the packer builds them --------------------------------------------------------------------------------------------
for name, file in (("BOT", "hello_bot"), ("SPIKE", "tcl_spike"), ("GATE", "tcl_gate"), ("WALKER", "parity")):
    with open(os.path.join(here, file + ".anim"), encoding="utf-8") as f:
        text = f.read()
    made, told = translate(text, name, file + ".anim")
    check(told == [], f"{file}.anim: {told}")
    kinds.append((name, text, made))

# the module of test_tcl_parity.c, whose other classes and events are those of tcl_parity.tcl
with open(os.path.join(here, "tcl_parity.tcl"), encoding="utf-8") as f:
    written = f.read()
parts = re.split(r"^oo::class create (\w+) \{\n(.*?)^\}\n", kinds[-1][2], flags=re.S | re.M)
consts = "".join(re.findall(r"^const .*\n", parts[0], flags=re.M))
whole = re.sub(r"^oo::class create PARITY \{\n.*?^\}\n", lambda m: f"{consts}oo::class create PARITY {{\n{parts[2]}}}\n", written, count=1, flags=re.S | re.M)
check(whole != written, "tcl_parity.tcl: no class PARITY to put the translated one in place of")
with open(os.path.join(out, "tcl_parity.tcl"), "w", encoding="utf-8") as f:
    f.write(whole)


def pack_of(events):
    """A pack with all that the texts name, but the kinds; events: in the order of their numbers."""
    pack = Pack("T")
    art = pack.add_set("ART", [(255, 0, 0)])
    for name in ("STAND", "WALK_1", "WALK_2", "TURN", "FALLEN", "BLADE_1", "BLADE_2", "BOT_STAND", "BOT_WALK_1", "BOT_WALK_2", "BOT_HOP"):
        image = pack.add_image(name, art, 1, 1, [1], 4)
        for number, point in enumerate(("off", "hand", "belt")):
            pack.add_point(image, point, number, 0)
    for number, name in enumerate(("BODY", "FEET", "TIP")):
        pack.name_mask(number, name)
    pack.add_constants(TICK=20, NEG=-3, ZERO=0, SLOT=1)
    for name, value in (("score", 30), ("lives", 40), ("light", 50)):
        pack.add_variable(name, value)
    for name in ("clock", "bomb"):
        pack.add_timer(name, every="100s")
    for name in ("theme", "boss"):
        pack.add_music(name, "A t120 o4 c4\n")
    pack.events += events
    return pack


def built(events):
    """Both packs, their kinds of the same numbers."""
    was, now = pack_of(events), pack_of(events)
    was.add_anims([(name, text) for name, text, _ in kinds])
    os.makedirs(os.path.join(out, "now"), exist_ok=True)
    files = []
    for name, _, made in kinds:
        files.append((name, os.path.join(out, "now", name + ".tcl")))
        with open(files[-1][1], "w", encoding="utf-8") as f:
            f.write(made)
    now.add_kinds(files)
    return was, now


try:
    was, now = built([])
    if was.events != now.events:  # numbered as the texts come: once more in one order
        was, now = built(sorted(set(was.events) | set(now.events)))
    for pack, name in ((was, "was"), (now, "now")):
        pack.write(os.path.join(out, name + ".pack"), os.path.join(out, name + "_pack.h"))
    blobs = [n for n, _ in now.blobs]
    check(was.events == now.events, f"the events: {was.events}, {now.events}")
    lines = [f"{blobs.index('SCRIPTS')} {blobs.index('VARIABLES')} {len(was.timers)}"]
    for (name, scripts, _, params), (_, methods, _, variables) in zip(was.anims, now.anims):
        names = {"NAMES": ["set_", "next_"] + scripts[2:], "TWICE": ["set_", "set_2"]}.get(name, scripts)
        check(methods[:len(names)] == names, f"{name}: the scripts {methods}, not {names} first")
        check(variables == [p + "_" if p == "amount" else p for p in params], f"{name}: the params {variables}, not {params}")
        check([n for n, _ in was.blobs].index(name) == blobs.index(name), f"{name}: its number")
        # those made by dice have no event of theirs: each is played once
        lines.append(f"{name} {blobs.index(name)} {len(scripts)} {0 if name.startswith('DICE_') else len(was.events)}")
    with open(os.path.join(out, "kinds.txt"), "w", encoding="utf-8") as f:
        f.write("\n".join(lines) + "\n")
except (ValueError, AnimError) as e:
    check(False, f"the packer: {e}")

for what in failed:
    print("FAILED", what)
print(f"translations: {len(kinds)} texts, {len(failed)} failed; {len(compared)} expressions made by dice, {marked} more a person is told of")
sys.exit(1 if failed else 0)
