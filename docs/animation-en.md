# Scripts of actors in Tcl

[Русская версия](animation-ru.md)

An actor is anything on the scene that lives by itself: the hero, a guard, a
falling stone, a door. What it does is written in a script, a small text beside
its pictures: show this picture for so long, move, show the next one, on this
event do that. The packer compiles the scripts into the game's pack, and the
board runs them from its flash.

The language of the scripts is Tcl. You do not have to know it: section 2 gives
the little that a script needs, and every other word is a command of the engine,
explained here. When you want more of the language, DGX has a course of it,
[Tcl basics](https://github.com/jef-sure/esp32-component-dgx/blob/main/docs/tcl-basics-en.md).

This document tells how to write scripts. How a script gets into the pack, what
the build needs (DGX 0.13.3 or newer among it) and what the C of a game does
with it is in [workflow-en.md](workflow-en.md); the whole engine is in
[overview-en.md](overview-en.md). The smallest whole game with a script is
[examples/hello](../examples/hello/README.md): its robot is one file,
`game_data/BOT.tcl`.

Dialogs and the rules of a map are written in the same language, sections 17 and
18. Up to 0.8 the engine had languages of its own for all this; how a game goes over
from them is in section 21.

## Contents

1. [The first kind](#1-the-first-kind)
2. [The Tcl a script needs](#2-the-tcl-a-script-needs)
3. [Frames and time](#3-frames-and-time)
4. [Moving](#4-moving)
5. [Numbers an actor keeps](#5-numbers-an-actor-keeps)
6. [Choosing, repeating, sharing](#6-choosing-repeating-sharing)
7. [Events](#7-events)
8. [Buttons](#8-buttons)
9. [Touching and hitting](#9-touching-and-hitting)
10. [Hands and pockets](#10-hands-and-pockets)
11. [Looking around](#11-looking-around)
12. [A place by a formula](#12-a-place-by-a-formula)
13. [What the game hears](#13-what-the-game-hears)
14. [The variables of the game and its answers](#14-the-variables-of-the-game-and-its-answers)
15. [Lives of cells](#15-lives-of-cells)
16. [Tiles by a formula](#16-tiles-by-a-formula)
17. [The rules of a map](#17-the-rules-of-a-map)
18. [Dialogs](#18-dialogs)
19. [When something is wrong](#19-when-something-is-wrong)
20. [Names to stay clear of](#20-names-to-stay-clear-of)
21. [Going over from .anim and .dlg](#21-going-over-from-anim-and-dlg)
22. [Where to look further](#22-where-to-look-further)

---

## 1. The first kind

A lamp that blinks. This is the whole file `LAMP.tcl`:

<!-- file LAMP.tcl -->
```tcl
oo::class create LAMP {
    method blink {} {
        frame LAMP_ON 900
        frame LAMP_OFF 100
    }
}
```

The lamp shows its picture `LAMP_ON` for 900 milliseconds, then `LAMP_OFF` for
100, and then again from the start, for as long as the lamp is there.

- `oo::class create LAMP {…}` describes a **kind** of actors. Every lamp of the
  game is an actor of this kind. The file is named after the kind, and
  `oo::class` stands at the very start of its line.
- `method blink {} {…}` is a **script** of the kind. The name is yours. A script
  begins with a small letter and takes no words, so the first braces are empty.
- `frame LAMP_ON 900` shows a picture for so many milliseconds. The pictures are
  those of the pack, by the names they have there.
- The end of the method is the end of the script, and a script that has ended
  begins again.

An actor is in one script at a time. The game starts it in one of them, and
events lead it to others (section 7).

## 2. The Tcl a script needs

A script is a list of commands. A command is a line of words with spaces between
them: first its name, then what it is to work on.

| You write | It means |
| --- | --- |
| `dx 4` | the command `dx`, given the number 4 |
| `dx 4; dy 2` | two commands on one line |
| `# why` | a comment, to the end of the line. After a command on the same line write `;# why` |
| `set hp 3` | the variable `hp` is 3 from now on |
| `incr hp`, `incr hp -1` | 1 more, 1 less |
| `$hp` | the value of `hp` |
| `[rnd 3]` | the answer of the command in the brackets, put in this place |
| `[expr {$hp * 2 + 1}]` | the result of an expression |
| `{ … }` | all of it one word: the body of a method, of a loop, a list |
| `if {$hp < 1} { … } else { … }` | one or the other |
| `for {set i 0} {$i < 3} {incr i} { … }` | the last braces three times, with `i` 0, 1 and 2: how to begin, as long as what, what after each time |
| `while {$hp > 0} { … }` | again and again, as long as it is so. `while {1}`: for ever |
| `foreach i {0 2 1} { … }` | once for each word of the list |
| `return`, `return 5` | leave the method here; with an answer |
| `const STEP 4` | at the top of a file: a number with a name, `$STEP` |

Four things that catch everybody at first:

- **Spaces matter.** `if {$a} {…}` has a space between the braces; `if {$a}{…}`
  is an error.
- **A line ends a command.** `} else {` stands on one line. Put `else` on a line
  of its own and it is read as a command of that name, which there is not.
- **The name is written without `$`, the value with it.** `set hp 3`, but
  `if {$hp > 0}`. `incr hp`, not `incr $hp`.
- **Whole numbers divide to a whole number**, rounded down: `[expr {5 / 2}]` is 2
  and `[expr {-5 / 2}]` is -3. With a point in one of them it is a fraction:
  `[expr {5 / 2.0}]` is 2.5. A command that wants a whole number refuses 2.5, and
  `2.0` as well, so round it: `dx [expr {round($n / 2.0)}]`.

In an expression you have `+ - * / %`, the comparisons `== != < > <= >=`, and
`&&` (and), `||` (or), `!` (not), and functions: `min(a, b)`, `max(a, b)`,
`abs(a)`, `round(a)`, `int(a)`, `double(a)`, `sin(a)`, `cos(a)`, `sqrt(a)`. True
is 1, false is 0.

## 3. Frames and time

A bird flaps its wings and rests:

<!-- file BIRD.tcl -->
```tcl
oo::class create BIRD {
    method sits {} {
        for {set i 0} {$i < 3} {incr i} {
            frame BIRD_WING 70 -n $i
        }
        sound 2
        frame BIRD_SITS [expr {500 + [rnd 1000]}]
    }
}
```

**Time passes only in a frame.** Everything between two frames, here `sound`, is
done at one moment, the moment the frame before it ends. We call what lies
between two frames a step. So the bird's first second goes like this:

| moment, ms | what happens |
| --- | --- |
| 0 | `BIRD_WING_1` appears |
| 70 | `BIRD_WING_2` |
| 140 | `BIRD_WING_3` |
| 210 | the sound, and `BIRD_SITS` at the same moment, for 500 to 1500 ms |

These times do not depend on how fast the board draws. A slow board shows fewer
pictures, but each step of the script is made at its own moment, and none is
left out: the engine catches up with all of them.

The words of `frame`:

- `frame BIRD_SITS 500`: a picture and its time, from 1 to 65535 ms.
- `frame none 500`: nothing is seen for half a second.
- `frame BIRD_SITS 500 -at {2 -1}`: the picture drawn 2 points forward and 1 up.
  The actor itself does not move.
- `frame BIRD_WING 70 -n $i`: one picture of a **series**. Pictures named
  `BIRD_WING_1`, `BIRD_WING_2`, `BIRD_WING_3` that lie one after another in the
  pack are the series `BIRD_WING`, and `-n` says which: 0 is the first. A number
  past the end gives the last one. No picture may have the bare name: with a
  `BIRD_WING` in the pack beside them, `BIRD_WING` is that one picture, and
  `-n` stops the script on the board: the log says it `is no series of pictures`.

A picture's name in the pack is the name of its set and of its file:
`BIRD/wing_1.png` is `BIRD_WING_1`. A name is a number to the script, so a
picture can be worked out: `frame [expr {$BIRD_WING_1 + $i}] 70`. In an
expression the name takes `$`, as every value does.

To go through pictures out of order, go through their numbers in the series:

<!-- steps -->
```tcl
foreach i {0 1 2 1} {frame BIRD_WING 70 -n $i}
```

A list of the names themselves, `foreach p {BIRD_WING_1 BIRD_SITS} {frame $p 70}`,
does not work: inside a list a name is only letters, and the script stops with
an error.

**`hold`** stops the script on the picture it shows. The actor stays so until an
event leads it out:

<!-- steps -->
```tcl
frame LAMP_OFF 100
hold
```

A script that comes to its end and has shown no frame would go round for ever at
one moment. The engine does not let it: the actor stands as after `hold`, and
the log says once `script 2 of kind 5 ended with no frame: it holds`. The same
happens to a loop that never comes to a frame. So every way through a script
passes a `frame` or ends with `hold`.

## 4. Moving

A crab walks to one side, turns, and walks back:

<!-- file CRAB.tcl -->
```tcl
oo::class create CRAB {
    method walk {} {
        for {set strides 0} {$strides < 3} {incr strides} {
            for {set i 0} {$i < 4} {incr i} {
                frame CRAB_WALK 90 -n $i
                dx 2
            }
        }
        flip
    }
}
```

`dx 2` moves the actor 2 points **forward**, `dy 2` two points down; below 0 is
back and up. One command moves 127 points at most (128 back). Forward is the way
the actor faces. The pictures are drawn facing right; after `flip` they are
mirrored, and forward is to the left. So the same lines take the crab there and
back.

The place of an actor is the origin of its picture, for a figure the point
between its feet. `frame … -at` moves only the picture, `dx` and `dy` move the
actor.

**Turning.** `rotate 90` turns the actor a quarter clockwise, `rotate -to 0`
into the given turn. Forward and down turn with it: a tank seen from above,
turned by 90, drives down the screen with the same `dx 2`.

**Speed.** `dx` moves by a jump at each step. For smooth movement give a speed,
and the engine moves the actor at every picture of the display. A snowflake:

<!-- file FLAKE.tcl -->
```tcl
oo::class create FLAKE {
    method falls {} {
        velocity -30 30
        while {1} {
            accel 60 0
            frame FLAKE 1000
            accel -60 0
            frame FLAKE 1000
        }
    }
}
```

- `velocity -30 30`: forward and down, points a second. It stays through frames and
  through other scripts, until it is set again. `velocity 0 0` stops the actor.
- `accel 60 0`: how much the speed changes in a second. Here it takes the flake
  from 30 points a second one way to 30 the other, and back. A thing that falls has
  an `accel` down, `accel 0 400`. It stays too: end it with `accel 0 0`.
- Turning the actor does not turn a speed it already has.

Look at `while {1}`. The loop never ends, so the script never begins again and
`velocity` is done once. Without the loop the script would end after the second
frame and begin again, and the speed would be set anew each time.

Speeds by a stick, places by a formula and steering to a target are in sections
8, 12 and 11.

## 5. Numbers an actor keeps

A hen walks, and pecks after every five steps:

<!-- file HEN.tcl -->
```tcl
oo::class create HEN {
    variable steps x
    constructor {} {set steps 0}

    method walk {} {
        for {set i 0} {$i < 2} {incr i} {
            frame HEN_WALK 120 -n $i
            dx 3
        }
        incr steps
        if {$steps >= 5} {goto peck}
        if {$x < 20 || $x > $WIDTH - 20} {flip; dx 6}
    }

    method peck {} {
        set steps 0
        frame HEN_PECK 300
        goto walk
    }
}
```

There are three kinds of names here.

**Params** are what an actor remembers: `steps`. They are named in the line
`variable` of the class, and `constructor` gives them their first values, by
lines `set name number` and nothing else. (With no such line a param begins at
0.) A param is a whole number, from -2147483648 to 2147483647. It stays when the
script changes, and each hen has its own. The game reads it in C as
`hen.params[MYGAME_HEN_PARAM_STEPS]`.

**Fields** are what the engine keeps of the actor. Name one in the line
`variable` and you can read it, but not set it:

| Field | What it is |
| --- | --- |
| `x`, `y` | where the actor is on the scene, whole points. Between two points it is the one to the left, the one above |
| `vx`, `vy` | its speed, forward and down, points a second, with a fraction |
| `now` | the moment of this step on the game's clock, seconds, with a fraction |
| `image` | the picture it shows, -1 none |
| `amount` | how many things a lying stack is |
| `rotation` | its turn: 0, 90, 180, 270 |

**Every other name is local**: `i` lives while the script runs and is gone when
the method ends. A script may keep numbers and words in such names. It may not
keep over a frame a list or a text that it has made itself:

```tcl
set l [list 1 $steps]
frame HEN_PECK 300        ;# an error: "variable "l" holds a list made while the script runs"
```

Lists that are written out are fine, in `foreach i {0 2 1} {…}` or with a name at
the top of the file, `const ORDER {0 2 1}`.

Numbers of the whole game (`WIDTH` here) come from the pack: the data of the game
name them, and scripts, dialogs and C all use the same name. In scripts it is
`$WIDTH`. `const` at the top of a file gives a name to a number of that file.

**What it costs.** A param is 8 bytes in every actor of the game, and a local
name of a script 5: all actors are made as large as the greediest kind needs. A
loop `foreach` takes two such places beside its own name. The build works the
size out by itself. A number that belongs to the game and not to an actor, a
score, is better a variable of the game (section 14).

**A number too large** is an error, "integer overflow", and so is a division by
zero. Both stop the script (section 19).

## 6. Choosing, repeating, sharing

A dog runs up and down its yard. Sometimes it sits down, sometimes it barks:

<!-- file DOG.tcl -->
```tcl
const BARK 5

oo::class create DOG {
    variable strides
    constructor {} {set strides 0}

    method run {} {
        for {set i 0} {$i < 2} {incr i} {
            frame DOG_RUN 80 -n $i
            my Stride
        }
        if {$strides >= 20} {
            set strides 0
            goto Turning
        }
        switch [rnd 9] {
            0 {goto sit}
            1 {tailcall my Bark}
        }
    }

    method sit {} {
        frame DOG_SIT 1500
        goto run
    }

    # a part of run with a name of its own
    method Turning {} {
        frame DOG_SIT 150
        flip
        goto run
    }

    # shared pieces
    method Stride {} {
        dx 5
        incr strides
    }
    method Bark {} {
        sound 1
        signal $BARK
    }
}
```

**`if`, `while`, `for`, `foreach`, `switch`** are Tcl's, and frames may stand
inside them. `[rnd 9]` is a throw of the game's dice, a whole number from 0 to 9.

**`goto sit`** leaves this method for the start of another, and nothing after it
is done. There are two kinds of places to go to:

- a **script**, a method whose name begins with a small letter. The actor is in
  that script from now on, and events are answered as that script says
  (section 7);
- a **label**, a method whose name begins with a capital: `Turning`. The actor
  stays in the script it was in. For its events it is still running. When a
  label's method ends, the script begins again from its own start.

**`my Stride`** calls a shared piece: its commands are done, and the script goes
on after it. A shared piece begins with a capital too. It may take words
(`method Stride {n} {dx $n}`, called `my Stride 5`) and may give an answer, that
of its last command: `if {[my Tired]} {…}`.

**A frame cannot stand in a method called by `my`.** `frame` and `hold` belong in
the script's own methods, those the actor is in or came to by `goto`. If a piece
with frames is to be shared, go to it by `goto`.

**`tailcall my Bark`** calls a shared piece as the last thing the script does:
the piece takes the script's place, and its end is the script's end. Use it for a
shared piece that says something the game may answer at once (`signal`, `sound`,
`appear`). Why: the game can answer a signal with an event that leads the actor
into another script this very moment. If the signal was said inside `my Bark`,
the new script has nowhere to begin but inside that call, where no frame can
stand, and the log says "cannot pause in a procedure another one called". Said
by `tailcall my Bark`, or by the script itself, it begins as it should. So:

- say `signal` and the like in the script itself, or
- put them in a shared piece and call it last, by `tailcall my`.

`goto` and `branch` obey the same rule: in the script itself, not in a piece
called by `my`.

### What several kinds share

Kinds that do alike take it from one class. The class lies in the folder
`scripts/` beside the kinds and is no kind itself. `scripts/BEAST.tcl`:

<!-- file scripts/BEAST.tcl -->
```tcl
enum event scared

oo::class create BEAST {
    variable hp
    constructor {} {set hp 3}

    method graze {} {
        frame [my Pictures] 900
        frame [my Pictures] 300 -n 1
    }

    method flees {} {
        for {set i 0} {$i < 8} {incr i} {
            frame [my Pictures] 60 -n [expr {2 + $i % 2}]
            dx 6
        }
        goto graze
    }

    # each kind has its own
    method Pictures {} {return 0}
}
```

`SHEEP.tcl` is a beast with its own pictures:

<!-- file SHEEP.tcl -->
```tcl
oo::class create SHEEP {
    superclass BEAST
    method Pictures {} {return $SHEEP_POSE}
}

on scared graze flees now
```

A kind with a `superclass` has all the methods of that class, its params and its
events. It may add methods and params, and a method it writes again takes the
place of the other. Here only `Pictures` differs: it gives the series
`SHEEP_POSE`.

**Events it cannot add.** All the events its kinds need stand in the `enum event`
of the shared file, those of one kind alone too. An `enum event` in `SHEEP.tcl`
stops the build: `the members of enum "event" are given by BEAST.tcl`. The same
goes for `enum game` (section 14) once the shared file has one.

**A param of the shared class is named again** by a kind whose own methods use it:

```tcl
oo::class create SHEEP {
    superclass BEAST
    variable hp                 ;# the hp of BEAST, the same param
    method Pictures {} {return $SHEEP_POSE}
    method eats {} {
        frame SHEEP_POSE 500 -n 0
        incr hp
        goto graze
    }
}
```

Do not forget that line. Without it `hp` in `eats` is a local name: `incr hp` counts
there from nothing, the sheep's `hp` stays what it was, and no error tells you,
neither in the build nor in the log.

**The lines after the class are not shared**: `on`, `group`, `keys`, `take`,
`pockets`, `stack` belong to the class they follow. Each kind writes its own, as
the sheep does with its `on`. Without that line the sheep would have the script
`flees` and never come to it.

## 7. Events

A runner starts, stops and jumps when told to:

<!-- file RUNNER.tcl -->
```tcl
enum event go stop jump

oo::class create RUNNER {
    method stand {} {
        frame RUNNER_STAND 500
    }

    method run {} {
        frame RUNNER_RUN_1 80
        dx 4
        frame RUNNER_RUN_2 80
        branch
        dx 4
        frame RUNNER_RUN_3 80
    }

    method leap {} {
        foreach down {-6 -3 -1 1 3 6} {
            frame RUNNER_LEAP 40
            dx 3
            dy $down
        }
        goto stand
    }
}

group ground stand run
on go stand run now
on stop run stand branch
on jump ground leap now
```

The game decides that something has happened and tells the actor:

```c
dgx_ge_actor_event(&runner, MYGAME_EVENT_JUMP, now_ms, say, ctx);
```

What follows is said by the lines `on` after the class:

```
on <event> <the script it is in> <the script to go to> <when>
```

| when | what happens |
| --- | --- |
| `now` | at once: the picture shown is cut short |
| `branch` | when the script comes to its next `branch`, or to its end if that is first |
| `end` | when the script comes to its end |

The end of a script is the end of its method, a `goto`, or `hold`.

`enum event go stop jump` at the top of the file names the events. `group ground
stand run` gives several scripts one name for the lines below it. An event with
no line for the script the actor is in does nothing: there is no second jump in
the air, because nothing says `on jump leap …`.

Let us follow `stop`. The runner began to run at 0, and `stop` comes at 100 ms:

```
ms    0          80          160
      │ RUN_1    │ dx 4      │ branch: a transition waits, so
      │          │ RUN_2     │ stand begins
                  ↑
                  100: stop is remembered
```

Had it come at 170, the `branch` would have been passed already, and `stand`
would begin at the end of the script, at 240. A leg is never cut in mid-air.

Some things worth knowing:

- **One transition waits, no more.** A later event that is answered by `branch`
  or `end` takes the place of the one waiting. One answered by `now` is taken at
  once, and the one waiting is forgotten.
- **An actor that holds** answers any event at once, whatever its line says.
- **Two answers to one event** for the same script are an error of the build.
  The order of the lines means nothing.
- **The game may answer at once.** A script says `signal 1`, and the game sends
  the same actor an event from its function `say`. If the line for it says
  `now`, the new script begins at that moment and the rest of the old one is not
  done. The line looked up is that of the script that said the signal: a script
  whose signals the game answers needs its own `on`.
- **Several answers in one step** wait in a queue and are taken one after
  another, 4 at most unless the build says more (`dgx_ge_now_events`,
  [workflow-en.md](workflow-en.md#6-building)).
- **An event sent while a question is asked.** The game may send an event from
  the function that answers a script's question (`[game near]`, section 14), or
  from its answer to a `sense`. A question is no step, so even an event for `now`
  waits: it is taken at the next `frame` or `hold`, or at the end of the script. All
  that stands before that is still done, `dx`, `sound`, `signal`, `incr`. If a
  `goto` to another script comes first, the event is looked up in that script, and
  is lost when no line answers it there.
- **Names of events are the pack's.** `taken` in the file of the flask and
  `taken` in the file of the sword are one event with one number.

## 8. Buttons

A hero who listens to the arrows and the button A:

<!-- file HERO.tcl -->
```tcl
enum event run stop turn jump

oo::class create HERO {
    method stand {} {frame HERO_STAND 500}
    method turn {} {flip; goto stand}
    method run {} {
        for {set i 0} {$i < 4} {incr i} {
            frame HERO_RUN 80 -n $i
            dx 4
            branch
        }
    }
    method leap {} {
        foreach down {-8 -4 -1 1 4 8} {
            frame HERO_LEAP 40
            dx 3
            dy $down
        }
        goto stand
    }

    method buttons {} {
        if {[key fresh a]} {
            key use a
            send jump
            return
        }
        if {[key held back]} {send turn}
        if {[key held fwd]} {send run} else {send stop}
    }
}

on run stand run now
on stop run stand branch
on turn stand turn now
on turn run stand branch
on jump stand leap now
on jump run leap now
keys buttons stand run
```

`keys buttons stand run` says: while the hero is in `stand` or in `run`, look at
the buttons by the method `buttons`. The game calls it once a tick, by
`dgx_ge_actor_control`. In `leap` nobody looks, so the buttons do nothing in the
air.

The method shows nothing and takes no time. It asks about buttons and sends
events, and the lines `on` say what follows, as if the game had sent them.

| Command | What it answers or does |
| --- | --- |
| `[key held a]` | 1 while the button is down |
| `[key pressed a]` | 1 when it went down since the tick before |
| `[key fresh a]` | 1 while it is down and has not been used up |
| `key use a` | the button is used up until it is let go: a jump is not repeated while A stays down |
| `send jump` | an event to this actor, now |
| `send strike -to knight` | an event to another, by its name (section 13) |
| `talk bridge` | a dialog asked for (section 13) |
| `[key axis lx]` | a stick, from -1 to 1: `lx`, `ly`, `rx`, `ry`; the triggers `lt`, `rt` from 0 to 1 |

The buttons are `left right up down a b x y start select home lb rb lt rt l3 r3`.
`fwd` is the arrow the actor faces and `back` the one behind it, so the hero
above needs no second set of lines for the left. `tap` is a finger on the
display. `key use arrows` uses up all four arrows.

What the method may do besides asking: `send`, `key use`, `signal`, `talk`. It reads
params and fields but may not write them, and it may not move the actor or show a
picture; do that in the script the event leads to. After `send` the rules go on
and see the actor as it has become; `return` ends them.

`key` answers in scripts as well. A stick that drives a hovercraft:

<!-- file HOVER.tcl -->
```tcl
oo::class create HOVER {
    method glides {} {
        velocity [expr {[key axis lx] * 120}] [expr {[key axis ly] * 120}]
        frame HOVER 50
    }
}
```

The game says once whose buttons the scripts see: `dgx_ge_expr_input = &input;`
([overview-en.md](overview-en.md#214-input-and-menus)). With `keys` it is the input given
to `dgx_ge_actor_control`.

## 9. Touching and hitting

### The ground and the walls

A stone is thrown, flies, and stays where it lands:

<!-- file STONE.tcl -->
```tcl
enum event landed

oo::class create STONE {
    method flies {} {
        contact on landed
        velocity 120 -80
        accel 0 400
        while {1} {frame STONE_FLIES 40}
    }

    method lies {} {
        contact off
        velocity 0 0
        accel 0 0
        world keep
        frame STONE_LIES 1000
        hold
    }
}

on landed flies lies now
```

`contact on landed` asks the engine to watch the actor's place. At the moment it
goes into something solid, the engine puts the actor at that place and sends it
`landed`. What is solid is the game's to say, in its C: the terrain it gives the
actor. For tiles the engine has it ready
([overview-en.md, 2.7](overview-en.md#what-the-game-does-for-its-scripts)).

A wall may mean something else than a floor. A ball comes back off a wall and lies on
the floor:

<!-- file BALL.tcl -->
```tcl
enum event landed bumped

oo::class create BALL {
    variable vx vy

    method flies {} {
        contact on landed -beside bumped
        velocity 120 -80
        accel 0 400
        while {1} {frame BALL 40}
    }

    method back {} {
        velocity [expr {-$vx / 2}] $vy
        while {1} {frame BALL 40}
    }

    method lies {} {
        contact off
        velocity 0 0
        accel 0 0
        world keep
        frame BALL 1000
        hold
    }
}

group in_air flies back
on bumped in_air back now
on landed in_air lies now
```

`-beside bumped` names the event for a wall: something solid at the side the actor is
moving to. It is sent in place of `landed`, which is left for a floor and a ceiling.
When it comes, the actor still stands before the wall, not in it, and `vx` and `vy` are
what they were. This ball turns back at half the speed and goes on falling as it fell. If
the script does nothing about the wall, the actor goes on into it and is not told again
until it has been out. `contact on -beside bumped` alone tells of walls only.

Take short frames in flight. The engine looks at the ends of steps and at each
picture of the display. A thing that flies through a thin wall between two looks
does not notice it. So a step in flight is to last less than the thickness divided by the
speed. With `accel 0 400` a thing that has fallen 128 points falls at 320 points a second
(the root of 2 * 400 * 128); a floor 8 points thick is crossed in 25 ms, and
`frame DAGGERS 20` is short enough. A deeper fall wants shorter steps.

For feet, a head, a side, watch a **mask**, a shape drawn over the picture
(section 2.8 of [overview-en.md](overview-en.md#28-collisions)):

<!-- file WALKER.tcl -->
```tcl
enum event landed fell bumped

oo::class create WALKER {
    method walks {} {
        contact watch FEET below -off fell
        contact watch BODY front -on bumped
        while {1} {
            foreach i {0 1} {frame WALKER_WALK 100 -n $i; dx 3}
        }
    }
    method turns {} {flip; goto walks}
    method falls {} {
        contact unwatch BODY
        contact watch FEET below -on landed
        accel 0 400
        while {1} {frame WALKER_FALLS 40}
    }
    method lands {} {
        velocity 0 0
        accel 0 0
        frame WALKER_LANDS 200
        goto walks
    }
}

on fell walks falls now
on bumped walks turns now
on landed falls lands now
```

`-on` is sent when the mask touches, `-off` when it lets go. The sides are
`below above left right`, `beside` (left or right), `front` and `back` by the way
the actor faces, `inside` (in water), and `any`. `-within 3` counts what is no
farther than 3 points. `-first 2`, with `-off`, sends the `-off` event at once
when there is nothing within 2 points as the watch begins: a walker put in the
air falls right away. Two masks are watched at a time; a third is not, and the log
says so.

### What is round a mask

`contact watch` tells the moment of a touch. A script may also ask what is there, before
it makes a step. A guard walks along his ledge, and turns where the floor ends or a wall is
near:

<!-- file GUARD.tcl -->
```tcl
oo::class create GUARD {
    method walks {} {
        while {1} {
            foreach i {0 1} {
                frame WALKER_WALK 100 -n $i
                if {[touch gap FEET below -dx 12 -within 4] < 0 || [touch gap BODY front -within 12] >= 0} {
                    flip
                } else {
                    dx 3
                }
            }
        }
    }
}
```

`touch gap` is how many points there are between a mask and the nearest solid on a side: 0
when it touches it or is in it, -1 when there is none within the points asked for. With
`-dx 12` the guard asks as if he stood 12 points further on, so he learns of the gap before
he is over it. The question is about the picture the actor has now, and before his first
`frame` he has none, so ask after it.

| Command | What it does |
| --- | --- |
| `[touch gap FEET below -within 4]` | points to the nearest solid on a side: `below`, `above`, `left`, `right`, `front`, `back`. `-dx` and `-dy`: as if he stood so many points further forward and down |
| `[touch out BODY]` | how far to the right to go, to the left below 0, to be out of what the mask is in; 0, it is in nothing, or no way out is near. `[touch out BODY left]` and `right` look one way only. `-within 32`, no farther than that |
| `[touch look FEET below inside]` | how many things the mask touches on the sides named, on any if none is named. `-within`, `-dx`, `-dy` as above; without `-within` only what is next to it |
| `[touch get $i tile]` | about one of them, from 0: its `tile`, the `column` and the `row` of its cell, the number of the `cell`, the `side` as a word; `left right top bottom`, the edges of the part of the mask that touches it; `solid_left solid_right solid_top solid_bottom`, its own edges |
| `[touch mask BODY left]` | where the mask itself is: `left right top bottom`, points of the scene; -32768, the picture has no such mask |

`-within` counts as in `contact watch`: 1 is next to it. So `-within 4` finds what is at
most 3 points away.

`touch look` and `touch get` are for rules of your own. This is a ceiling that stops only
where its tile is a wall, here tile 1:

<!-- steps -->
```tcl
set n [touch look BODY above]
set stopped 0
for {set i 0} {$i < $n} {incr i} {
    if {[touch get $i tile] == 1} {set stopped 1}
}
```

What was found is kept until the next `touch look` of any actor, 12 things at most. So
read it at once, before a `frame`.

Often only some tiles matter. `-only`, in `touch gap`, `touch out` and `contact watch`,
gives their numbers, 8 at most. `-except` is the other way round: all tiles but these, 8
at most too, as for a door that is solid but should not turn him back. Give one of the two,
not both. `contact watch` has `-row` too: only the tiles of the row of cells the actor
stands in, so that a shelf at his head is no wall to him:

```tcl
contact watch BODY front -on bumped -only {1 4} -row
set ahead [touch gap BODY front -except 7]
```

The row is the one his point is in, unless the game says another
([overview-en.md, 2.10](overview-en.md#210-a-living-world)).

Two things to know of a watch. One said with other sides, another `-within` or other tiles
begins anew, and what the mask touches already is no event. So say it before the `dx` that
may bring him to the wall, not after. And a mask wholly inside something touches it on
every side: one that has sunk into a floor is told of a wall in front too.

The tiles left out are still there. A point of the mask inside one of them touches nothing
beside it, so a wall behind a curtain is felt only when the body has gone through the
curtain.

Solid here are the bodies of tiles; other actors and the bounds of a crowd are not seen.
The game has to turn these questions on, by one call in its C
([overview-en.md, 2.7](overview-en.md#what-the-game-does-for-its-scripts)). In a game that
has not they are errors, and so are `-only`, `-except` and `-row`.

### Blows

A knight strikes. On the first picture a shield can stop the blade, on the second
it wounds:

<!-- file KNIGHT.tcl -->
```tcl
enum event strike hurt parried

oo::class create KNIGHT {
    variable hp
    constructor {} {set hp 3}

    method stand {} {
        masks BODY
        frame KNIGHT_STAND 500
    }

    method strike {} {
        masks BODY BLADE
        hit BLADE -recoil parried SHIELD
        frame KNIGHT_STRIKE_1 80
        hit BLADE -recoil parried SHIELD
        hit BLADE -damage 1 -event hurt BODY
        frame KNIGHT_STRIKE_2 80
        masks BODY
        frame KNIGHT_STRIKE_3 80
        goto stand
    }

    method staggers {} {
        masks BODY
        frame KNIGHT_STAGGERS 400
        goto stand
    }
}

on strike stand strike now
on parried strike staggers now
on hurt stand staggers now
```

`masks BODY BLADE` says which masks of the picture count from now on. The others
do not.

`hit BLADE -damage 1 -event hurt BODY` says what happens when my `BLADE` meets
the `BODY` of another: 1 is taken off, and that one is sent `hurt`. What `hurt`
means is said in its own lines `on`: one staggers, another does not care.
`-recoil parried` is an event for the one who strikes.

**The hits of one step go together**, 4 at most. All `hit` lines between two
frames make one set; the first `hit` of a later step begins a new one, and the
old set is gone. That is why the second step above says both. The set also ends
with `masks` and with the script.

The engine finds the meetings and sends the events when the game calls
`dgx_ge_collisions_hits`. The damage comes off the param the game names
(`dgx_ge_collisions_damage`).

### Behind the edge of a floor

A hero who climbs over the edge of a floor is behind that edge, and once he stands on
the floor he is before it:

<!-- file CLIMBER.tcl -->
```tcl
enum hider edge floor
enum event letgo

oo::class create CLIMBER {
    method hangs {} {
        behind -upper floor
        frame CLIMBER_HANGS 200
        goto climbs
    }

    method climbs {} {
        behind edge
        frame CLIMBER_CLIMBS_1 80
        frame CLIMBER_CLIMBS_2 80
        behind
        frame CLIMBER_CLIMBS_3 80
        goto stands
    }

    method stands {} {
        frame CLIMBER_STANDS 1000
    }

    method falls {} {
        behind floor
        velocity 0 200
        frame CLIMBER_FALLS 1000
        hold
    }
}

on letgo climbs falls now
```

`behind edge` says that from the next frame on the tiles that hide `edge` cover him.
`behind` with no names puts him before everything again. The names are yours, by the
line `enum hider`; their numbers, 0..7 from the first, are what a tile says in `for` of
its `hides`, so here `edge` is 0 and `floor` is 1
([overview-en.md, 2.6](overview-en.md#26-tiles-a-level-made-of-cells)).

**It ends with the script.** The climb broken off by `letgo` is not behind the edge any
more, and `falls` says what it is behind itself. A label keeps it.

`-upper` looks only at the upper half of him. He hangs by the floor over his head, and
his feet reach down to the one below: that one does not hide him.

The bars of a gate need no command. Whether they cover him is a matter of the cell he
stands in, not of what he does, and the gate tells that by itself, with `"here"` in its
`hides`.

What he holds is hidden with him. A game that shows its actors by
`dgx_ge_scene_show_actor`, or in a crowd or a show, does nothing more for it; one that
gives them to the scene itself calls
`dgx_ge_scene_actor_behind(scene, hero.behind)` after `dgx_ge_scene_actor`. The layer has
to have what hides: `dgx_ge_scene_hides`, once.

## 10. Hands and pockets

A flask lies on the floor. Whoever takes it holds it:

<!-- file FLASK.tcl -->
```tcl
enum event taken broken drink swallowed

oo::class create FLASK {
    method lies {} {
        world keep
        masks BODY
        frame FLASK 1000
        hold
    }
    method held {} {
        masks
        frame FLASK 1000
        hold
    }
    method empty {} {
        frame FLASK_EMPTY 1000
        hold
    }
    method shards {} {
        frame FLASK_SHARDS 3000
        vanish
        hold
    }
}

on taken lies held now
on swallowed held empty now
on broken held shards now
take taken hand HAND -event drink
```

A held thing is an actor with a kind and scripts of its own. Its holder has a
**point** in its pictures, `HAND`, and the thing is drawn there.

`take taken hand HAND -event drink` says what is done with this thing when the
event `taken` takes it:

| Line | What is done |
| --- | --- |
| `take taken hand HAND` | held in the taker's hand |
| `take taken pockets` | put into the taker's pockets, as many of a stack as go in |
| `take taken pockets -draw HAND` | the same, and one of them drawn into the hand |
| `take taken search` | it stays where it is, and the game shows what it holds (a chest) |

`-event drink` is an event for the taker. `-talk FOUND` names a dialog to start.
The game does the taking by one call, `dgx_ge_take`, or leaves it to the engine together
with all else that is done with the things of a room, the throwing and the flight too
([overview-en.md, 2.10](overview-en.md#210-a-living-world)).

The one who has taken the flask drinks of it, and it is empty at the moment of the
swallow and not when it is taken:

<!-- file DRINKER.tcl -->
```tcl
enum event drink swallowed

oo::class create DRINKER {
    method stand {} {frame DRINKER_STAND 500}
    method drinks {} {
        frame DRINKER_DRINKS_1 200
        send swallowed -held HAND
        frame DRINKER_DRINKS_2 300
        goto stand
    }
}

on drink stand drinks now
```

`send swallowed -held HAND` is an event for the thing held at that point. It takes the
event at the moment of the step, by its own lines `on`; with nothing in the hand nothing
happens. The other way, from the thing to the one who holds it, is `send … -to holder`
(section 13).

A thrower with daggers in the belt:

<!-- file THROWER.tcl -->
```tcl
enum event throw

oo::class create THROWER {
    method stand {} {frame THROWER_STAND 500}
    method throw {} {
        if {[pocket count DAGGER] == 0} {goto stand}
        pocket draw HAND DAGGER
        frame THROWER_THROW_1 80
        frame THROWER_THROW_2 80
        release HAND 220 -40
        frame THROWER_THROW_3 160
        goto stand
    }
}

on throw stand throw now
pockets 6
```

<!-- file DAGGER.tcl -->
```tcl
enum event thrown landed unfloored

oo::class create DAGGER {
    variable amount
    method lies {} {
        contact off
        velocity 0 0
        accel 0 0
        world keep
        frame DAGGERS 1000 -n [expr {$amount - 1}]
        hold
    }
    method flies {} {
        contact on landed
        accel 0 400
        while {1} {frame DAGGERS 20}
    }
}

on thrown lies flies now
on landed flies lies now
on unfloored lies flies now   ;# the floor under it is gone: section 15
stack 10
```

A dagger let go is sent `thrown` by the game, and flies.

`pockets 6` gives the kind six pockets. `stack 10` says that ten daggers go into
one. `amount` is how many lie in this heap, and the series `DAGGERS` has a picture
for one, for two and so on.

| Command | What it does |
| --- | --- |
| `pocket draw HAND DAGGER` | takes one out of the pockets into the hand. No dagger, or the hand full: nothing |
| `pocket stow HAND` | puts what is in the hand into the pockets. No room: it stays in the hand |
| `[pocket count DAGGER]` | how many there are |
| `release HAND 220 -40` | lets go of what the hand holds, at this speed, forward and down |
| `shoot HAND DAGGER 220 0` | fires a shot of a kind. An actor with pockets takes it from them |
| `send swallowed -held HAND` | an event for what the hand holds. Nothing there: nothing |
| `carry HAND SWORD_3` | the held thing is shown by this picture from now on: a sword turns with the arm. `carry HAND none` ends that |

An actor holds two things at a time, at two points. `world keep` asks the world
to keep a lying thing: it is not forgotten to make room for newer ones, as shards
are.

## 11. Looking around

A wolf looks for a weak sheep and runs it down:

<!-- file WOLF.tcl -->
```tcl
oo::class create WOLF {
    variable far ahead below
    constructor {} {set far -1}

    method prowls {} {
        velocity 0 0
        sense where SHEEP 120 weak saw -seen
        if {$far >= 0} {goto chases}
        frame WOLF_STANDS 200
    }

    method chases {} {
        sense find SHEEP 160 saw
        if {$far < 0} {goto prowls}
        steer seek 60 15 $ahead $below
        frame WOLF_RUNS 100 -n [rnd 1]
    }

    # does this one do?
    method weak {} {
        expr {[its hp] < 3}
    }

    # what was found
    method saw {distance forward down} {
        set far $distance
        set ahead $forward
        set below $down
    }
}
```

`sense find SHEEP 160 saw` looks for the nearest sheep within 160 points and then
calls the method `saw` with three whole numbers: how far it is, and the way to
it, forward and down. With nobody there the distance is -1 and the way 0 0. The
method writes into params what the script wants to know.

`sense where SHEEP 120 weak saw` takes only a sheep for which `weak` gives a
number that is not 0. **It must be a number.** An `expr` gives one; so does
`return 1`. `return true` is not a number but an error: the log says `gave no
finite number` and `sense where: its condition failed`, and the actor stands
(section 19).

`[its hp]` is a param of the one looked at, by the name its kind gave it. It works
in these two methods only. Besides the params there are `its vx`, `its vy`,
`its image`, `its script`, `its flip`, `its rotation`. If a kind has a param of
such a name, it is the param. When you look for anybody at all, `sense find any
80 saw`, it is the other way round: these common names mean what every actor has.

`-seen` finds only one that can be seen: tiles may hide it (a bush, a wall).
`sense find cell 30 saw` looks for a cell of the map; of a cell there are `its
tile`, `its mod` and `its cell`, its number.

Whom there is to find is told by the C of the game, by the terrain it gives the
actor ([overview-en.md, 2.7](overview-en.md#what-the-game-does-for-its-scripts)).

**The names of these methods begin with a small letter**, for the engine calls
them from outside. One with a capital, `Saw`, builds, and stops the script at the
`sense`: `procedure "Saw" is no method class "WOLF" exports`. What they may do:

- `weak` asks, and reads params and fields. It writes nothing.
- `saw` may write params and variables of the game too.
- Neither moves the actor, shows a picture, or says something to the game. Do
  that in the script, after the `sense`.

### Steering

`steer` turns the speed a little towards what you want, at each step:

| Command | Where it goes |
| --- | --- |
| `steer seek 60 15 $ahead $below` | to the place, at 60 points a second |
| `steer flee 60 15 $ahead $below` | away from it |
| `steer arrive 60 15 40 $ahead $below` | to the place, slowing down within 40 points of it |
| `steer pursue 60 15 $ahead $below $itsvx $itsvy` | to where the other will be |
| `steer evade 60 15 $ahead $below $itsvx $itsvy` | away from there |
| `set angle [steer wander 40 10 30 $angle]` | about, turning by up to 30 degrees at a time; the angle is a param |

The first number is the speed, the second the force: by how much the speed may
change in one `steer`. A small force makes wide curves. `steer` works once, so
say it in every step.

## 12. A place by a formula

A lantern on a chain:

<!-- file LANTERN.tcl -->
```tcl
oo::class create LANTERN {
    variable reach
    constructor {} {set reach 12}

    method swings {} {
        path sideways down
        while {1} {
            frame LANTERN 100
        }
    }
    method sideways {t} {expr {$reach * sin($t * 3)}}
    method down {t} {expr {-2 * abs(sin($t * 3))}}
}
```

`path sideways down` gives the actor's place to two methods. The engine calls
them whenever it moves the actor. `t` is the seconds since the path began, a
fraction; the answers are how far forward and how far down from where it began.
The place is exact at any moment, on a slow board and a fast one.

A path goes on through frames and scripts until `velocity`, `accel`, `steer` or
another `path`. The actor then goes on at the speed it had. `dx` and `dy` move the
whole path.

**A formula works out its answer from `t` and the params, and from nothing
else.** The engine may ask for any moment, in any order, so the answer must not
depend on when it is asked. In these methods a question (`rnd`, `key`, `game`) and
a field (`x`, `now`) are errors that end the path. Variables of the game can be
read there, but the place would jump when one changes: leave them out.

## 13. What the game hears

A bomb burns down, flashes the screen and throws sparks:

<!-- file BOMB.tcl -->
```tcl
enum event light burst flies

const SHAKE 3

oo::class create BOMB {
    variable x y
    method lies {} {frame BOMB 1000; hold}

    method burns {} {
        timer start fuse
        while {1} {
            sound 4
            frame BOMB_BURNS 120 -n 0
            frame BOMB_BURNS 120 -n 1
        }
    }

    method bursts {} {
        signal $SHAKE
        tint 2 0xFFFFFF 200
        frame BOMB_BURSTS_1 60
        tint 2 0 0
        for {set i 0} {$i < 3} {incr i} {
            appear SPARK flies $x [expr {$y - 4}] -with [list rise [expr {20 * $i}]]
        }
        frame BOMB_BURSTS_2 200
        vanish
        hold
    }
}

on light lies burns now
on burst burns bursts now
```

<!-- file SPARK.tcl -->
```tcl
enum event flies

oo::class create SPARK {
    variable rise
    constructor {} {set rise 0}
    method waits {} {frame none 1000; hold}
    method flight {} {
        velocity 50 [expr {-60 - $rise}]
        accel 0 300
        frame SPARK 500
        vanish
        hold
    }
}

on flies waits flight now
```

A script does not call the game's C. It says something, and the game's function
`say` hears it, with the moment of the step it was said in:

| The script says | The game hears | What it is for |
| --- | --- | --- |
| `signal 3` | `DGX_GE_ANIM_SIGNAL`, 3 | anything: a number from 0 to 255 whose meaning you and the game agree on |
| `sound 4` | `DGX_GE_ANIM_SOUND`, 4 | a sound by its number in the pack |
| `music play theme -fade 500`, `music stop`, `music volume 30 -fade 500` | `DGX_GE_ANIM_MUSIC`, `DGX_GE_ANIM_MUSIC_LEVEL` | the music. `[music playing]` is the one playing, -1 none |
| `timer start fuse`, `stop`, `hold`, `go` | `DGX_GE_ANIM_TIMER_…` | a timer the pack describes; when it goes off, it sends the actor its event. `[timer ms fuse]` is how long it has been going, ms, -1 when it is not |
| `tint 2 0xFFFFFF 200` | `DGX_GE_ANIM_TINT` | the whole picture tinted: a layer from 0 to 2, a color, how much of it, 0 none |
| `appear SPARK flies $x $y` | `DGX_GE_ANIM_APPEAR` | a new actor of a kind, at a point of the scene, sent an event. `-left` makes it face left, `-with {hp 5}` gives it params, `-in $room` puts it into another room (section 15) |
| `scene enter $room` | `DGX_GE_ANIM_ENTER` | this actor goes into another room (section 15) |
| `vanish` | `DGX_GE_ANIM_VANISH` | take this actor away |
| `release`, `shoot` | `DGX_GE_ANIM_RELEASE`, `DGX_GE_ANIM_SHOOT` | section 10 |
| `send strike -to knight` | `DGX_GE_ANIM_SEND` | an event for another, by a name the pack gives |
| `send drink -to holder`, or `tell holder drink` | `DGX_GE_ANIM_TELL` | an event for the one who holds this actor |
| `send swallowed -held HAND` | `DGX_GE_ANIM_HELD` | an event for the thing this actor holds there (section 10) |
| `talk bridge` | `DGX_GE_ANIM_TALK` | open this dialog of the pack |
| `cell tell $c open`, `cell press $c`, `cell clear $c` | `DGX_GE_ANIM_CELL`, `_PRESS`, `_CLEAR` | a cell of the map, by its number (section 15) |
| a param changed | `DGX_GE_ANIM_PARAM`, its number | the hero got drunk, the world changes color |
| a variable of the game changed | `DGX_GE_ANIM_VAR`, its number | section 14 |

Much of it the engine does itself when the game passes it on:
`dgx_ge_anim_said_sound`, `dgx_ge_anim_said_send`, `dgx_ge_anim_said_held`, `dgx_ge_frame_said`,
`dgx_ge_timers_said`. What the game writes for `appear`, `vanish` and `send … -to` is in
[overview-en.md, 2.7](overview-en.md#what-the-game-does-for-its-scripts).

**An actor that appears** begins in the first script of its class (of a class with
a `superclass`, the first of that one), as the C shown there starts it. Then the
event comes, and its lines `on` lead it on: a spark begins in `waits`, and `flies`
takes it to `flight` at the same moment. With no line for the event in the first
script it stays in that script.

In the bomb, `-with [list rise [expr {20 * $i}]]` makes the list of names and
numbers as the script runs. In `{rise 20}` everything is taken as it is written,
so it is for numbers that do not change.

`vanish` asks the game to take the actor away, and the script goes on until it
does. So write `hold` after it.

**An event for another** goes by a name. A trap snaps: a knight nearby attacks, and
the rules of the level (section 17) count a death:

<!-- file TRAP.tcl -->
```tcl
enum event touched strike death

oo::class create TRAP {
    method lies {} {frame none 1000; hold}

    method snaps {} {
        send strike -to knight
        send death -to level
        frame SPIKES_OUT 400
        hold
    }
}

on touched lies snaps now
```

The script of the pack gives the names, before the kinds:
`pack.add_who("knight", "level")`; a document of the editor has them as
`"who": ["knight", "level"]`. The name `holder` is there without that. A name the pack
has not stops the build, and so does an event the file does not declare. The name is
written out in the line itself: the board has the numbers of the names only, so
`send strike -to $who` stops the build too. A piece shared by two actors sends its event
from where it is called, or by an `if`.

Who the knight is now, the game says in a table, and it may change it at any time
([overview-en.md, 2.7](overview-en.md#what-the-game-does-for-its-scripts)). With
nobody under the name nothing happens, and the event is not kept: one who only appears
has to be in the table before a script sends it anything. The other one takes the
event at the moment of the step that sends it, by its own lines `on`, before the
script here goes on.

Without `-to` or `-held` an event is for the actor itself, and only the method of `keys` may send
one: a step has `goto` for that. A dialog has `role tell` (section 18).

**A line said in passing**, "Who is there?", is a dialog of one line (section 18), and
a step or the method of `keys` asks for it: `talk who_is_there`. The text, its
translation and its look stay with the dialogs. The game opens it and says who takes
part, after the pass and not in the middle of the step. A dialog added to the pack after
the kinds is named to them ahead: `add_kinds(…, later={"talk": ["who_is_there"]})`; a
document does this itself. How it looks the dialog says, by its line `style`.

A script that waits till the line is over asks the game, by a question of its own:
`while {[game talking]} {frame none 80}`. The game answers yes from the moment the dialog
is asked for, though it opens it only after the pass.

**When the game hears of a changed param.** Not at the line that changes it, but
just before the next command that does something (`dx`, `sound`, `frame`; a
question like `rnd` is none), or when the script stops. Each changed param is told
once, with the value it has then:

<!-- steps -->
```tcl
incr hp -1
incr hp -1
sound 3      ;# before this the game hears once: hp has changed
```

If the game answers with an event for `now` ("dead"), the new script begins right
there, and the `sound` is not played.

This holds for every line of the table above, wherever it stands in the script.
In a shared piece it belongs last, by `tailcall my`, as section 6 tells.

## 14. The variables of the game and its answers

A coin gives points. With the hero in trouble it gives more:

<!-- file COIN.tcl -->
```tcl
enum event taken
enum game danger

oo::class create COIN {
    method spins {} {
        for {set i 0} {$i < 4} {incr i} {frame COIN 100 -n $i}
    }
    method goes {} {
        incr ::game(score) 10
        if {[game danger] > 2} {incr ::game(score) 40}
        frame COIN_GOES 200
        vanish
        hold
    }
}

on taken spins goes now
```

A **variable of the game** belongs to the game and not to an actor: the score,
the time left, a setting. The pack declares it with its first value. A script
reads it as `$::game(score)` and writes it by `set ::game(score) 0` or
`incr ::game(score) 10`. All scripts and dialogs see the same one. The name must
be written out: a variable the pack has not stops the build.

A **question** is something only the game knows. `enum game danger` names it, and
`[game danger]` asks: a function in the C of the game answers with a number, whole
or not (0 when there is none). How it is written is in
[overview-en.md, 2.7](overview-en.md#what-the-game-does-for-its-scripts).
Questions are best kept few.

The questions a script can ask in all: `game`, `rnd`, `key`, `pocket count`,
`timer ms`, `music playing`, `its` while sensing, and of the cells and the rooms
(section 15).

## 15. Lives of cells

A cell of the map can live too: spikes come out when somebody steps on them.

<!-- file SPIKES.tcl -->
```tcl
enum event trodden

oo::class create SPIKES {
    variable mod tile

    method rest {} {hold}

    method springs {} {
        foreach high {1 2 3} {set mod $high; frame none 60}
        sound 6
        frame none 1000
        foreach high {2 1 0} {set mod $high; frame none 60}
        hold
    }
}

on trodden rest springs now
```

The kind has no pictures. The cell is drawn by its tile, and the tile looks at a
number of the cell, its modifier: how far the spikes are out, how high a gate
stands. The first two params of such a kind are always these:

- the first, `mod` here, is the modifier of the cell;
- the second, `tile` here, is the tile in it.

Set one, and the cell changes. The names are yours, the order is not. The kind
may have two more params of its own after them. A step waits by `frame none`.

A life begins with an event for the cell. It begins in the first script of the
class (of a class with a `superclass`, the first of that one), so that script is
the rest: it holds. When a script comes to `hold`, the life is over and costs
nothing; what the cell has become stays in the cell. While it goes on, it goes on
with nobody looking, and it is saved with the game in the middle of a script.

Which kind lives in which tile is said by the tile, `life`; events come from a
foot, a link, a timer or `cell tell` ([overview-en.md](overview-en.md#210-a-living-world)).

### The cells of the rooms

A game may give the rooms of a map to the engine (`dgx_ge_rooms.h`,
[overview-en.md, 2.10](overview-en.md#210-a-living-world)). Then a script can ask of
any cell and change it. One who walks to the right turns back before a gap:

<!-- steps -->
```tcl
set column [expr {$x / 32}]                                   ;# cells of 32 x 64 points
set ahead [cell at [scene shown] [expr {$column + 1}] [expr {$y / 64}]]
if {![cell floor $ahead]} {flip}
```

| Command | What it does |
| --- | --- |
| `[scene shown]` | the room on the display, by its number in the map; -1 none |
| `[scene beside $room left]` | the room on that side of it: `left`, `right`, `up`, `down`; -1 none |
| `[scene here]` | the room the actor of this script is in; in the life of a cell, the room of the cell. -1: in none, or the game has not told it |
| `[cell here]` | the cell whose life this is; -1 in the script of an actor |
| `[cell at $room 3 1]` | the number of the cell in that column and row of the room, from 0; -1 beyond the map |
| `[cell tile $c]`, `[cell mod $c]` | the tile in a cell and its modifier; beyond the map both are 0 |
| `[cell floor $c]` | is there a floor in it to stand on |
| `cell put $c 0` | puts another tile into it, `cell put $c 5 2` with a modifier. A life the old tile had there is over. The rules of keys may do it too |

A column or a row may lie past the edge of the room. Column -1 is the last one of the
room on the left, so the example works at the edge too. In a game that has not given
its rooms these commands are errors, which the log tells.

A floor may go too. This one shakes under a foot and falls:

<!-- file LOOSE.tcl -->
```tcl
enum event trodden

oo::class create LOOSE {
    variable mod tile

    method rest {} {hold}

    method shakes {} {
        foreach turn {1 2 1 2} {set mod $turn; frame none 80}
        set tile 0
        hold
    }
}

on trodden rest shakes now
```

What lies on it is not left in the air. The game names an event for it, and each thing
under which there is no floor any more is sent that event, in a room nobody looks at too.
The rest is in its script. A dagger lies until its floor is gone, then flies as one
thrown does, straight down, and lies where it lands, in the room below if there is no
floor nearer (section 10). Its steps are short, so that it does not fall through a floor
(section 9):

```tcl
on unfloored lies flies now
```

Shards would `vanish` instead. A kind with no line for the event stays where it is.

### Actors that go through the rooms

The loose floor of the example is gone at once. To see it fall, let an actor appear in its place. The
life of the cell does it, with these lines for its `set tile 0`:

<!-- steps -->
```tcl
set tile 0
set at [expr {[cell here] % 30}]                              ;# which cell of its room, of 10 x 3
appear PLATE falls [expr {$at % 10 * 32 + 16}] [expr {$at / 10 * 64 + 63}]
```

Such an actor lives on in rooms nobody looks at, and goes from one to another, if the
game has them (`dgx_ge_roamers.h`, [overview-en.md, 2.10](overview-en.md#210-a-living-world)).
This one falls to the first floor under it and breaks there. If that floor is a loose
one too, it is told `trodden`, shakes, and falls in its turn:

<!-- file PLATE.tcl -->
```tcl
enum event falls lands trodden

oo::class create PLATE {
    variable x y

    method waits {} {hold}

    method drops {} {
        contact on lands
        accel 0 800
        while {1} {frame STONE_FLIES 20}
    }

    method breaks {} {
        cell tell [cell at [scene here] [expr {$x / 32}] [expr {$y / 64}]] trodden
        velocity 0 0
        accel 0 0
        frame STONE_LIES 200
        vanish
        hold
    }
}

on falls waits drops now
on lands drops breaks now
```

The room below is found by the engine as the actor crosses the edge, when the game has
said so. An actor may also go by its script, through a door or a pipe:

| Command | What it does |
| --- | --- |
| `scene enter $room` | goes into that room and stays at the same point of it; `scene enter $room 0 -192` moves the point as well, here up by the height of a room |
| `appear BAT flies 40 20 -in $room` | the new actor appears in that room; without `-in`, in the room of this one |

A room the map has not got, such as the -1 of `scene beside`, is out of the map: the
actor goes on there with nothing solid around it. If it has no use there, its script
ends it with `vanish`.

## 16. Tiles by a formula

The tile that shows those spikes. Its pictures rise by the modifier of the cell,
and there is rust on some of them:

<!-- python -->
```python
pack.add_tileset("TRAPS", 16, 16, slots=["back"], fields={"rusty": ("variant", 0, 1)}, tiles=[
    {"name": "spikes", "life": "SPIKES", "pieces": [
        {"image": spikes_out, "slot": 0, "dx": 0, "dy": "12 - 4 * $mod", "when": "$mod > 0"},
        {"image": rust, "slot": 0, "dx": 0, "dy": "12 - 4 * $mod", "when": "$rusty && $mod > 1"}]}])
```

This is Python, the script that makes the pack: `spikes_out` and `rust` are the
numbers of two pictures, as `add_png` gave them. A formula stands where a number
may stand: `dx`, `dy`, `when`, `pick`, the `w` and `h` of a body, the number of a
color. It is what you would write in the braces of `expr`, and it reads three
kinds of things:

- `$mod`, the modifier of the cell, 0..255;
- `$variant`, a number of 32 bits, the decoration of the cell, which stays as the
  level gives it;
- the names in `fields`: `"rusty": ("variant", 0, 1)` is one bit of the variant,
  the lowest.

There is no variable of the game in a tile: a cell is laid anew only when it
changes, so it would show a value long gone.

The packer works a formula out for every value it can meet and puts the answers
into the pack as a table. The board looks an answer up and counts nothing. Hence
its limits:

- One formula reads 12 bits of a cell at most, that is 4096 answers. `$variant` is
  32 bits at once: name the bits you need in `fields`.
- An answer is a whole number from -32768 to 32767. A fraction is rounded to the
  nearest one, a half away from zero.
- Whole numbers divide to a whole number: `$mod / 4` goes by whole steps,
  `$mod / 4.0` is rounded.

A table of answers takes a byte for each when they lie close together, two when
they do not: a formula of `$mod` alone is 263 bytes. The same formula written in
several places is one table.

A mistake stops the build and names the tile:

```text
ValueError: tileset TRAPS: tile spikes: '$mood > 0': no $mood in a tile: there are $mod, $variant, $rusty
ValueError: tileset TRAPS: tile spikes: '$variant > 0' reads 32 bits of its cell, 12 at most; $variant is all of it: name the bits it reads as a field
```

What else a piece of a tile can do is in
[overview-en.md, 2.6](overview-en.md#26-tiles-a-level-made-of-cells).

## 17. The rules of a map

The hero has died: where does he begin again? The level is done: what comes next?
Such things belong to no actor. They are the rules of a map, and they are a kind
with no pictures:

<!-- file LEVEL.tcl -->
```tcl
enum event death end

oo::class create LEVEL {
    variable deaths
    constructor {} {set deaths 0}

    method rest {} {hold}

    method died {} {
        incr deaths
        if {$deaths % 3} {go checkpoint} else {go start}
        goto rest
    }

    method ended {} {go next; hold}
}

on death rest died now
on end rest ended now
```

Two deaths of three lead back to the checkpoint, every third to the start.
`go checkpoint` leaves by an exit of the map. Where that exit leads is said by the
graph of scenes, so one `LEVEL` serves many maps:

<!-- python -->
```python
from dgx_ge_graph import Graph

world = Graph("WORLD")
for name in ("cave", "tower"):
    world.map(name, rules="LEVEL")
cave, gate, tower = world.scene("cave", 1), world.scene("cave", 2), world.scene("tower", 1)
world.side(cave, "right", gate)
world.side(gate, "left", cave)
world.entry(cave, "start", 40, 183)
world.entry(gate, "middle", 160, 183)
world.entry(tower, "start", 20, 183)
world.exit("cave", "start", cave, "start", "fade")
world.exit("cave", "checkpoint", gate, "middle", "fade")
world.exit("cave", "next", tower, "start", "wipe")
world.exit("tower", "start", tower, "start", "fade")
world.exit("tower", "checkpoint", tower, "start", "fade")
world.exit("tower", "next", cave, "start", "wipe")
world.start(cave, "start")
pack.add_graph(world)
```

- `world.map(name, rules="LEVEL")` gives the map its rules, a kind added to the
  pack before. Each map has params of its own: the deaths in the tower are counted
  apart from those in the cave.
- `world.exit("cave", "checkpoint", gate, "middle", "fade")`: from anywhere in the
  cave the exit `checkpoint` leads into the scene `gate`, to its entry `middle`,
  through a fade.
- The exits come after the scripts that name them, so the scripts are told of them
  beforehand: `pack.add_kinds([("LEVEL", "LEVEL.tcl")], later={"exit": ["start", "checkpoint", "next"]})`.
  A document of the editor does this itself.

The game tells the rules what has happened, by an event, and learns which exit
they take ([overview-en.md, 2.10](overview-en.md#210-a-living-world)). The graph
tells some events itself: a scene entered, a scene left by one of its sides.

Between events the rules hold. They may do what needs no body: count, ask,
`sound`, `timer start`, `cell tell`, `cell press`, `signal`, `send … -to`, `talk`.

## 18. Dialogs

A dialog is a class too, in a file of its name. It says lines, offers answers, and
its methods are the places it goes to. A knight at a bridge, `bridge.tcl`:

<!-- file dialogs/bridge.tcl -->
```tcl
enum role game knight hero
enum event strike

oo::class create bridge {
    variable asked
    constructor {} {set asked 0}

    method start {} {
        style talk
        say knight "Halt! Nobody crosses this bridge."
        goto Ask
    }

    method Ask {} {
        answer "Why?" Why
        if {[role count hero FLASK]} {answer "Have a drink with me." Drink}
        answer "Out of my way!" Fight
        silence 10000 Silent
        choose hero
    }

    method Why {} {
        incr asked
        if {$asked > 2} {
            say knight "You ask too much."
            goto Fight
        }
        say knight "The king said so." -ms 2500
        goto Ask
    }

    method Drink {} {
        role give hero FLASK 1 knight
        say knight "To the king! Go on, nobody saw you." -important
        signal 3
    }

    method Silent {} {
        say knight "Lost your tongue?" -ms 2000
        goto Ask
    }

    method Fight {} {
        say knight "Draw!" -ms 800
        role tell knight strike
    }
}

cast knight KNIGHT -name "Knight" -face KNIGHT_STAND
cast hero HERO -name "Hero"
```

It begins with the method `start`. It is over when a method ends with nothing to
go on to: here after `Drink` and after `Fight`.

**Who takes part.** `enum role game knight hero` names the roles. The first is
always `game`, the game itself, a voice with no actor; up to 8 follow. A line
`cast` after the class says of what kind each is, by what name it is shown and
with what portrait. Which actor plays it the game says as the talk begins.

| Command | What it does |
| --- | --- |
| `say knight "Halt!"` | a line. It waits for a button |
| `say knight "Draw!" -ms 800` | a line that goes on by itself, so long after it is seen whole |
| `say knight "…" -important` | a line always shown whole: scrolled if it is long, never cut |
| `answer "Why?" Why` | an answer that leads to a method |
| `silence 10000 Silent` | nobody has answered for so long: on to that method |
| `choose hero` | the answers given so far are shown, and this role chooses |
| `role tell knight strike` | an event to the actor who plays the role |
| `role give hero FLASK 1 knight` | so many of a kind from the pockets of one into those of another |
| `[role count hero FLASK]` | how many of a kind the pockets have |
| `[role param knight hp]` | a param of that actor |
| `style talk` | how the lines look from here on: a style of the pack |

`goto`, `signal`, `sound`, `music`, `timer`, and the questions of section 14 are
there too. What moves an actor or shows it is not: a dialog has no body.

**Answers may depend on anything.** They are given one by one, in any `if` or
loop, and `choose` shows them. 16 at most. With none given the method goes on past
`choose`.

**What a dialog remembers** is in its `variable`, as with an actor, and lasts as
long as the talk. `say` and `choose` wait, so they stand in the method itself and
not in one called by `my`. All that lies between two waits is done at one moment.

**Texts** are written in place, in quotes or braces. They cannot come from a
variable or be put together: the pack keeps them all, in the language it is made
for, and translators get them from it. A name in braces is a number:

<!-- lines -->
```tcl
say knight "{hp} wound to go" "{hp} wounds to go"
say game "Your score is {game_var.score}." -ms 2000
```

`{hp}` is a param of the one who speaks, `{game_var.score}` a variable of the game.
What `game` says can show the dialog's own variables. A second text is the one for
many, and a translation gives as many forms as its language has. A line shows up
to 4 numbers, either params or variables of the game.

**A page of settings** is a dialog as well, `options.tcl`:

<!-- file dialogs/options.tcl -->
```tcl
enum role game

oo::class create options {
    method start {} {
        style menu
        setting "Volume" SLIDER volume
        field "Name" name
        answer "Back" Back
        choose game
    }
    method Back {} {}
}

pause
```

- `pause` after the class: the world stands while this dialog is open.
- `setting "Volume" SLIDER volume` is a line with a variable of the game and a kind
  that shows and changes it.
- `field "Name" name` is a line with a text of the game, typed into on the spot
  (`Pack.add_field`).
- `method Back {} {}` does nothing, and so the page is closed.

The kind of a setting is an actor on the line. Its first param is the value. It is
sent `more` and `less` by the arrows and `activate` by the button:

<!-- file SLIDER.tcl -->
```tcl
enum event more less

oo::class create SLIDER {
    variable value
    method shown {} {frame SLIDER 100 -n $value; hold}
    method up {} {if {$value < 3} {incr value}; goto shown}
    method down {} {if {$value > 0} {incr value -1}; goto shown}
}

on more shown up now
on less shown down now
```

When a value changes, the method is run again from its start up to `choose`, so an
answer or a setting that depends on another appears at once. That is why nothing
that leaves a trace may stand before the `choose` of such a page: no line, no
`role tell`, no `incr`. Questions, answers and `style` may. The answers of the page
are all given in its own method: one given before a `goto` to it would be gone after
the first change, and `choose` stops with an error instead.

**Into the pack.** The dialogs are added after the kinds they name:
`pack.add_dialogs(["dialogs/bridge.tcl", "dialogs/options.tcl"])`. With a document
of the editor every `.tcl` of the folder `dialogs/` beside it is a dialog. In the C
of the game a dialog is given the scripts of the pack once it is open,
[overview-en.md, 2.12](overview-en.md#212-text-labels-dialogs-fonts).

A mistake in a dialog stops the build as one in a script does:

```text
ValueError: dialogs/bridge.tcl:15: "Wyh" is no method of its class
ValueError: dialogs/bridge.tcl:28: {kng}: no such param of knight, a KNIGHT
ValueError: dialogs/bridge.tcl:50: bad kind "HEROO": no member of enum kind; names alike: HERO, HOVER
ValueError: dialogs/options.tcl:6: bad variable "loudness": must be score or volume
```

One found only as the dialog runs, a misspelt `$name` for instance, ends the talk,
and the log names the line.

## 19. When something is wrong

**The build stops** at a mistake that can be seen in the text, and says where:

```text
CAT.tcl:4: invalid command name "fraem"
CAT.tcl:4: bad image "CAT_SITT": no member of enum image; names alike: CAT_SIT
CAT.tcl:4: "stnad" is no method of its class
CAT.tcl:4: wrong # args: should be "frame img ms ?-at value? ?-n value?"
CAT.tcl:5: invalid command name "else"
CAT.tcl:1: missing close-brace
```

So a misspelt command, picture, script, event, kind or variable of the game never
reaches the board.

**A misspelt `$name` does.** For Tcl a name with no value is no mistake until the
script comes to it. Then the log of the game has a line like this:

```text
E (5310) dgx-ge: CAT.tcl:6: can't read "speeed": no such variable
```

The same log shows what is wrong with a value: `dx: 500, not within -128..127`,
`expected integer but got "2.5"`, `divide by zero`, `integer overflow`.

**The actor then stands.** An error ends the script. What was done before it
stays done; the actor stays on its last picture, as after `hold`, goes on moving
if it had a speed, and an event may lead it out. An actor that freezes for no
reason is a reason to look at the log. The other actors do not notice.

What else you may meet there:

| In the log | What it means |
| --- | --- |
| `script 2 of kind 5 ended with no frame: it holds` | section 3: a way through the script with no `frame` |
| `the light context ran out of its 4096 steps before it paused` | a loop that never comes to a `frame` |
| `cannot pause in a procedure another one called` | a `frame` in a method called by `my`, or a new script that began inside one (section 6) |
| `variable "l" holds a list made while the script runs` | section 5: a made list kept over a frame |
| `a light context cannot wait` | `after`: Tcl's own way to wait. In a script only `frame` waits |
| `path: a formula of script …` | section 12: the formula reads something besides `t` and the params |

**Too many scripts one inside another.** While one script makes its step, the
engine may have to run another inside it: that of a thing drawn by `pocket draw`,
a method of `sense`, of `keys` or of a path, a cell sent an event by what it has
just said itself, an actor that has appeared and makes an actor appear at its
first moment. Four fit one inside another, the first script counted. The fifth is
refused, and the log says `too many light contexts and calls from C run one inside
another`. In practice this is a chain: a kind whose first step makes an actor
appear, whose first step makes another. Put a `frame` before the `appear`, and
each begins in a step of its own.

**The lines take room.** To name the line, the pack keeps tables of them. They are
about a quarter to a third of the scripts: 584 bytes of 2188 for the robot of
`hello`. A game that is ready can keep them in a file beside the pack instead:

```python
pack.write("mygame.pack", "mygame_pack.h", lines_path="mygame.lines")
```

An error on the board then has no line but a place in the code:

```text
E (5310) dgx-ge: can't read "speeed": no such variable
    (procedure 0 of "CAT.tcl" at 0x156)
```

Save those lines of the log to a file, and the compiler finds the line by the
table: `dgx_tclc -w mygame.lines error.txt` ends with

```text
CAT.tcl:6: velocity $speeed 0
```

Keep the `.lines` file of every pack you give away: only the table of the same
pack fits. `dgx_tclc` is the compiler of DGX. The packer builds it for itself, once,
into `~/.cache/dgx-ge/`.

## 20. Names to stay clear of

The names of the pack, its pictures, masks, points, kinds and constants, are
values in every script: `$CAT_SIT`, `$WIDTH`. Some surprises come of it.

**A local name that the pack has too cannot be set.** The points of pictures have
their names in small letters as well, `HAND` and `hand`, and a pack with such a
point breaks this script:

```tcl
set hand 5       ;# CAT.tcl:4: can't set "hand": variable is a constant
```

A param may have such a name: named in the line `variable`, it is the param.

**One name of two things** has no value: when a picture and a kind are both called
`SHEEP`, `$SHEEP` stops the build, which says so. As a word where a picture or a
kind is expected, `frame SHEEP 100`, `appear SHEEP …`, it is clear and works.

**A name forgotten in `variable` may still mean something.** When the pack has a
point `HAND`, `$hand` in a script is the number of that point, and nobody tells
you that you never set it.

To stay clear: write the names of the pack in capitals, do not call a point by an
everyday word (`HAND_R` rather than `HAND`, if a script counts hands), and name
every param in the line `variable`.

Some names are taken in any case: the fields `x y vx vy now image amount
rotation`, which can be read and not set, and `SCRIPTS`, which the packer needs for
itself, so no kind can have it.

## 21. Going over from .anim and .dlg

Up to 0.8 scripts and the rules of maps were written in a language of the engine's
own, files `.anim`, dialogs in another, files `.dlg`, and the formulas of tiles in a
third. 0.9.0 reads none of them. The last version that does is 0.8.1, and its
[description of them](https://github.com/jef-sure/esp32-component-dgx-ge/blob/0.8.1/docs/anim-en.md)
stays there.

A game goes over whole, in one go. The packer stops at the first file it does not
read and names the command that translates it:

```text
ValueError: animation DOG: scripts and dialogs are in Tcl from 0.9 on: python3 …/tools/dgx_ge_anim_tcl.py DOG.anim -o DOG.tcl translates it, Pack.add_kinds adds it
```

1. **Translate the files**, each into the one beside it, and remove the old ones:

   ```sh
   python3 tools/dgx_ge_anim_tcl.py DOG.anim -o DOG.tcl
   python3 tools/dgx_ge_anim_tcl.py bridge.dlg -o bridge.tcl
   python3 tools/dgx_ge_anim_tcl.py mygame.json -o mygame.json
   ```

   The third is a document of the editor: the formulas of its tiles are translated
   in place. The comments stay, and so do the texts of a dialog with their
   translations in `.po`.
2. **Read the places marked `# TODO:`.** The translator writes one where Tcl does
   something otherwise, and says so on the screen.
3. **The rules of maps** given to a graph as a text become a file of a kind: save
   the text as `LEVEL.anim`, translate it, add the kind before the graph, and give
   its name, `rules="LEVEL"` (section 17).
4. **The script that makes the pack**: `add_anim`, `add_anims` and `add_both` become
   one `add_kinds`, and `add_dialog` with a text becomes `add_dialogs` with paths. Formulas
   of tiles written there are translated by hand: `mod > 0 and rusty` is
   `$mod > 0 && $rusty`.
5. **The C**: `kinds.scripts = &scripts` once the kinds are there, and
   `dialog.scripts = &scripts` once a dialog is open. The actor of the rules starts
   from `dgx_ge_kind`, as any other.
6. **The settings**: `CONFIG_DGX_GE_TCL` and `CONFIG_DGX_GE_ANIM` leave
   `sdkconfig.defaults`; `CONFIG_ESP_MAIN_TASK_STACK_SIZE=8192` has to be there
   ([workflow-en.md, 6](workflow-en.md#the-scripts-in-the-firmware)).

**What was, what is:**

| In `.anim`, `.dlg` | In Tcl |
| --- | --- |
| `script run` | `method run {} {…}` |
| `goto run` at the end of `run` | nothing: a script begins again by itself |
| `label again` | a loop, `while {1} {…}`; or a method with a capital, `method Again {} {…}` |
| `goto stand if hp < 1` | `if {$hp < 1} {goto stand}` |
| `frame DOG_RUN_1 80ms at 2,-1` | `frame DOG_RUN_1 80 -at {2 -1}` |
| `frame (DOG_RUN_1 + n) 80ms` | `frame DOG_RUN 80 -n $n` |
| `param hp 3` | `variable hp` and `constructor {} {set hp 3}` |
| `set hp 5`, `add hp -1` | `set hp 5`, `incr hp -1` |
| `add game_var.score 10` | `incr ::game(score) 10` |
| `game.near` | `[game near]`, with `enum game near` |
| `define tick 83`, `table order 0 2 1` | `const tick 83`, `const order {0 2 1}` |
| `order[n]` | `[lindex $order $n]` |
| `event hit, jump` | `enum event hit jump` |
| `on jump: stand -> leap now` | `on jump stand leap now` |
| `group ground: stand, run` | `group ground stand run` |
| `keys stand`, lines `event jump, stop if pressed(a)` | `keys buttons stand` and `method buttons {} {if {[key pressed a]} {send jump; return}}` |
| `key(a)`, `fresh(a)`, `axis(lx)` | `[key held a]`, `[key fresh a]`, `[key axis lx]` |
| `hit TIP on BODY damage 1 event hurt` | `hit TIP -damage 1 -event hurt BODY` |
| `contact FEET below on landed` | `contact watch FEET below -on landed` |
| `draw hand SWORD`, `stow hand`, `count(SWORD)` | `pocket draw hand SWORD`, `pocket stow hand`, `[pocket count SWORD]` |
| `sense DOG within 80 into far, ahead` | `sense find DOG 80 saw` and `method saw {d dx dy} {set far $d; set ahead $dx}` |
| `where its.hp < 3` | `sense where DOG 80 weak saw` and `method weak {} {expr {[its hp] < 3}}` |
| `path x: 40*t, y: 0` | `path ahead level`, `method ahead {t} {expr {40 * $t}}`, `method level {t} {return 0}` |
| `music theme 500ms`, `music >= 0` | `music play theme -fade 500`, `[music playing] >= 0` |
| `keep` | `world keep` |
| `tell cell c, open` | `cell tell $c open` |
| `dialog bridge` | `oo::class create bridge {…}` |
| `roles knight KNIGHT "Knight" face K` | `enum role game knight`, `cast knight KNIGHT -name "Knight" -face K` |
| `label friend` | `method Friend {} {…}` |
| `say! knight "Read." 2s` | `say knight "Read." -ms 2000 -important` |
| `choose hero 8s -> silent` | `silence 8000 Silent`, `choose hero` |
| `"Yes." if count(FLASK) > 0 -> drink` | `if {[role count hero FLASK]} {answer "Yes." Drink}` |
| `"Volume" control SLIDER game_var.volume` | `setting "Volume" SLIDER volume` |
| `"Name" field name` | `field "Name" name` |
| `tell knight strike` | `role tell knight strike` |
| `give hero FLASK 1 to knight` | `role give hero FLASK 1 knight` |
| `end` | nothing: a method that has ended ends the talk |
| `game_var.score > 9` | `$::game(score) > 9` |

Some things Tcl does otherwise:

- whole numbers divide to a whole number;
- a number too large is an error and does not stop at the limit, and so is a
  division by zero;
- `hit` lines with other commands between them, but no frame, are one set;
- a setting or a field on a page of settings leads nowhere: the page stays, and an
  answer closes it;
- a setting changes a variable of the game and not a param of the one who chooses.

## 22. Where to look further

- [`src/tcl/dgx_ge_actor.tcmd`](../src/tcl/dgx_ge_actor.tcmd): every command with
  its words and limits, in the form the compiler reads. Music and timers are in
  `dgx_ge_music.tcmd` and `dgx_ge_timer.tcmd` beside it. This is the last word
  when you doubt.
- [`examples/hello/game_data/BOT.tcl`](../examples/hello/game_data/BOT.tcl): a
  whole script with a comment on every part.
- The examples of this document are built and played by the engine's own tests
  (`test/host/test_kinds.py`, `test/host/test_examples.c`), so what you copy from
  here compiles.
- [Tcl basics](https://github.com/jef-sure/esp32-component-dgx/blob/main/docs/tcl-basics-en.md)
  of DGX for the language itself.

What to do beyond scripts, commands of your own in C for the scripts among it, is
in [workflow-en.md](workflow-en.md).
