# a kind of the test: two methods, a frame each
oo::class create HOP {
    method stand {} {frame 1 100}
    method leap {} {frame 2 100}
}

# a kind that steps: two frames and two moves a round, a turn with no frame, an error after a frame
oo::class create STEP {
    method walk {} {frame 1 100; dx 2; frame 2 100; dx 2}
    method turn {} {flip}
    method bad {} {frame 1 100; dx [expr {1/0}]}
}

# a kind of transitions: rules taken at the end of a method and at a branch point, events at once from its own signal
# and from another's, a hold, a goto to a label that keeps the script
oo::class create GO {
    method walk {} {frame 1 100; dx 2; frame 2 100; dx 2}
    method stand {} {frame 9 1000}
    method stride {} {frame 1 80; dx 4; frame 2 80; branch; dx 4; frame 3 80}
    method hop {} {signal 1; dx 5; frame 1 100}
    method fall {} {frame 3 100}
    method shout {} {signal 2; frame 1 100}
    method rest {} {frame 5 100}
    method stay {} {frame 4 100; hold}
    method loop {} {frame 1 100; goto round}
    method round {} {dx 1; frame 2 100; goto round}
    unexport round
}

# a kind of frames out of range: a time below 1 ms and above 65535, a picture below -1 and above 32767, moves of more
# than -128..127
oo::class create CLAMP {
    method quick {} {frame 40000 0; frame -5 70000}
    method far {} {frame 1 100; dx 200}
    method deep {} {frame 1 100; dy -129}
}

# a series of pictures, its first and how many above it: one of it by -n, the first with none; held by its first; one
# series of a single picture; -n of a picture that is no series
oo::class create SERIES {
    method shows {} {
        set s [expr {5 | (3 << 16)}]
        frame $s 100 -n -1
        frame $s 100 -n 1
        frame $s 100 -n 9
        frame $s 100
        frame $s 100 -n 2 -at {3 4}
        carry 3 $s
        frame [expr {32767 | (1 << 16)}] 100 -n 1
        carry 3 40000
        frame 5 100
        carry 3 -7
        frame 5 100 -n 0
    }
}

# things that are taken, all of these scripts: what is done with each is told by the parts of its kind; and one who takes them
oo::class create THING {
    method held {} {masks 2; frame 6 1000; hold}
    method lying {} {world keep; masks 1; frame 5 1000; hold}
}
oo::class create TAKER {
    variable glad
    method idle {} {frame 1 100; hold}
    method gets {} {incr glad; goto idle}
    method drinking {} {frame 2 100; hold}
}

# a kind with a param: written by a script, the game told of it
oo::class create PARAM {
    variable hp
    constructor {} {set hp 3}
    method hurt {} {incr hp -1; frame 1 100}
}

# a kind that reads its fields: x decides the velocity; probe puts what it reads into its params; look reads the
# velocity back along its own axes after a turn
oo::class create FIELDS {
    variable a b c d e x vx vy now image rotation amount
    method go {} {velocity [expr {$x < 100 ? 40 : 0}] 0; frame 1 100}
    method probe {} {set a [expr {int($x)}]; set b [expr {int($now * 1000)}]; set c $image; set d $rotation; set e $amount; frame 3 100}
    method look {} {rotate 90; velocity 10 0; frame 1 10; set a [expr {int($vx)}]; set b [expr {int($vy)}]; set c $rotation; frame 1 10}
}

# turns, as they are made: to, by, a quarter of a turn rounded half away from zero, accelerations along the axes
oo::class create TURN {
    method quarter {} {rotate 90 -to; frame 1 100}
    method back {} {rotate -45; frame 1 100}
    method mix {} {rotate 90; rotate 100; rotate 44; rotate 180 -to; rotate 44; frame 1 100}
    method half {} {rotate 45; frame 1 100}
    method push {} {rotate 180 -to; accel 5 0; velocity 2 3; frame 1 100}
}

# a kind that drifts: a velocity set as each script begins; an event takes it back the other way
oo::class create DRIFT {
    method drift {} {velocity 40 0; frame 1 100; frame 2 100}
    method back {} {velocity -20 0; frame 9 1000}
}

# a kind that counts and speaks at every frame: a param, a signal, a sound, a velocity, a move
oo::class create TALLY {
    variable n
    method count {} {incr n; signal 3; sound 1; velocity 10 0; frame [expr {$n % 4}] 100; dx 1}
}

# the events of this file, numbered otherwise than the test's pack numbers them
enum event poke stop hit
oo::class create EVENTS {
    method wait {} {contact on hit; frame 1 100}
}

# a kind that hits: what a mask of it does to one of another, each event leading into a script of its own; and hits of
# one step said apart, of a later one, taken off, too many of them
oo::class create BITER {
    variable picture hp
    method stand {} {masks 1 2; hit 2 -damage 3 -event hit -recoil stop 1; frame $picture 1000}
    method stopped {} {frame $picture 1000}
    method struck {} {frame $picture 1000}
    method poked {} {frame $picture 1000}
}
oo::class create HITS {
    method sets {} {
        hit 1 -damage 1 2
        dx 1
        velocity 5 0
        hit 3 -damage 2 2
        frame 1 100
        frame 2 100
        hit 5 -damage 3 2
        frame 3 100
        hit 6 -damage 4 2
        masks 6
        hit 7 -damage 5 2
        frame 4 100
        hit 1 2
        hit 2 2
        hit 3 2
        hit 4 2
        hit 5 2
        frame 5 100
    }
}

# shots of Tcl: their picture, fall, mask and hits; one that does nothing
oo::class create DART {
    method flies {} {masks 2; accel 0 100; hit 2 -damage 3 -event hit 1; hit 2 -damage 7 -recoil poke 1 4; frame 8 100}
}
oo::class create FEATHER {
    method flies {} {masks 2; frame 9 100}
}

# a script that says its signal from a method it calls
oo::class create HELPER {
    method outer {} {my inner; frame 1 100}
    method inner {} {signal 1}
    method other {} {frame 2 100}
}

# a kind that writes the variables of the game, ::game: each before what the script says, and after all it says
oo::class create GAME {
    variable n
    method scores {} {set ::game(score) 5; signal 1; incr ::game(score); frame 1 100; incr ::game(score)}
    method order {} {set ::game(light) 1; set ::game(score) 9; set n 4; incr ::game(light); set ::game(lives) $::game(lives); sound 3; frame 1 100}
    method many {} {
        for {set i 254} {$i > 2} {incr i -1} {set ::game(v$i) $i}
        set ::game(light) 2
        set ::game(lives) 1
        incr ::game(score)
        signal 2
        frame 1 100
    }
    method whole {} {dict set ::game light 8; frame 1 100}
    method last {} {frame 1 100; incr ::game(light)}
    method led {} {frame 2 100}
}

# a script of no actor
proc bonus {} {incr ::game(score) 10}

# a goto and nothing before it
oo::class create AWAY {
    method away {} {goto away}
}
