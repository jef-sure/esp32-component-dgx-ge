# The robot: it stands, walks while an arrow is held, and hops at a tap or a button.
#
# This is Tcl. A line is a command and its words, with spaces between them; braces {...} make one word of all they hold;
# $NAME is a value by its name. The build compiles this file into the game's pack: a command misspelled stops it, with the
# line. A $NAME misspelled is found only when the robot comes to it: the game's log tells the line.
#
# Each method of the first part, "what it does", is a script: what the robot does while it stands, walks, hops. It is in
# one of them at a time. A frame shows a picture for so many milliseconds; everything between two frames is done at once.
# A script that has ended begins again from its start, until an event leads to another one (the lines "on" at the end of
# the file). The commands of the robot (frame, dx, sound, send, on and others) are described in the engine's
# src/tcl/dgx_ge_actor.tcmd; the rest (const, foreach, if, expr, oo::class) is Tcl: DGX's docs/tcl-basics-en.md.

# What happens to the robot. The buttons send these events, by the rules in the middle of the file.
enum event walk stop hop turn

# The width of the game's screen, and how close to its sides the robot comes: a hop there still lands on the screen.
const WIDTH 320
const SIDE 22

# What it tells the game (main.c): the number of a sound to play, the first of the pack, and "I have hopped".
const HOP_SOUND 0
const HOPPED 1

# A hop, picture by picture: so many points down each time, less than 0 is up. They add up to 0: it lands where it began.
const ARC {-6 -5 -4 -3 -2 -1 1 2 3 4 5 6}

oo::class create BOT {
    # where the robot is on the screen: the engine keeps it, and named here it can be read in every method, as $x
    variable x

    # --- what it does ---

    method stand {} {
        frame BOT_STAND 1000
    }

    # its pictures face right; turned, they face left, and forward (dx) is to the left too
    method turn {} {
        flip
        goto stand
    }

    # one stride; a robot told to stop does it at branch, not in the middle of the stride
    method walk {} {
        frame BOT_WALK_1 100
        dx 2
        frame BOT_WALK_2 100
        dx 2
        branch
    }

    # up and down again: down takes the numbers of ARC one after another
    method hop {} {
        sound $HOP_SOUND
        signal $HOPPED
        foreach down $ARC {
            frame BOT_HOP 35
            dy $down
        }
        goto stand
    }

    # a hop on the way: the same, and a point forward with each picture, about as fast as it walks
    method leap {} {
        sound $HOP_SOUND
        signal $HOPPED
        foreach down $ARC {
            frame BOT_HOP 35
            dx 1
            dy $down
        }
        goto stand
    }

    # --- what the buttons do ---
    # The engine calls one of these two many times a second (the lines "keys" at the end of the file). They show nothing:
    # they look at the buttons and send events. fwd is the arrow the robot faces, back the one behind it.

    method buttons_standing {} {
        if {[key held back] && ![my AtSide]} {send turn}
        if {[key held fwd] && ![my AtSide]} {send walk}
        my HopIfPressed
    }

    method buttons_walking {} {
        if {![key held fwd] || [my AtSide]} {send stop}
        my HopIfPressed
    }

    # A method whose name begins with a capital letter is no script. The others call it, by the word my.

    # tap is a finger on the display, or a click of the mouse
    method HopIfPressed {} {
        if {[key pressed a] || [key pressed b] || [key pressed tap]} {send hop}
    }

    # true when the arrow held leads off the screen; a method gives back what its last command gives
    method AtSide {} {
        expr {([key held left] && $x <= $SIDE) || ([key held right] && $x >= $WIDTH - $SIDE)}
    }
}

# What an event leads to: on <event> <the script it is in> <the script to go to> <when>. now: at once, the picture shown
# is cut short; branch: when the script comes to its branch, or to its end if that is first; end: at its end. An event
# with no line for the script it is in does nothing: there is no second hop in the air.
on turn stand turn now
on walk stand walk now
on stop walk stand branch
on hop stand hop now
on hop walk leap now

# Which method looks at the buttons in which script. In a hop no one does.
keys buttons_standing stand
keys buttons_walking walk
