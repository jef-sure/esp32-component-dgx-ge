# who takes part in a dialog: for the lines of dialogs, which no actor may say
enum role game kid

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
# velocity back along its own axes after a turn; place puts where it is into them, and whether it is at a bound
oo::class create FIELDS {
    variable a b c d e x y vx vy now image rotation amount
    method go {} {velocity [expr {$x < 100 ? 40 : 0}] 0; frame 1 100}
    method probe {} {set a $x; set b [expr {int($now * 1000)}]; set c $image; set d $rotation; set e $amount; frame 3 100}
    method look {} {rotate 90; velocity 10 0; frame 1 10; set a [expr {int($vx)}]; set b [expr {int($vy)}]; set c $rotation; frame 1 10}
    method place {} {set a $x; set b $y; set c [expr {$x <= -3}]; set d [expr {$y / 2}]; frame 1 100}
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

# what an actor is behind, by the names of this file: from a frame on, over a label too, until it is said again or the
# script is over; a number that is none
enum hider edge floor bars
oo::class create BEHIND {
    method climbs {} {
        frame 1 100
        behind edge bars
        frame 2 100
        behind -upper floor
        frame 3 100
        goto Hangs
    }
    method Hangs {} {
        frame 4 100
        behind
        frame 5 100
        behind 0 7
        frame 6 100
        behind -upper
        frame 7 100
        behind bars
        frame 8 100
    }
    method stands {} {frame 9 100}
    method past {} {behind 1; frame 1 100; behind 8; frame 2 100}
    method below {} {behind -1; frame 1 100}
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

# a script whose last word is a method shared by scripts, which says the signal; the move after it is for nobody answering
oo::class create HELPER_LAST {
    method outer {} {frame 1 100; tailcall my Shout}
    method Shout {} {signal 1; dx 5}
    method other {} {frame 2 100}
}

# pauses refused, made in a method the script calls, and the errors caught: a hold, a frame between the hits of one step,
# and a frame in a script that shows no other
oo::class create REFUSED {
    variable n image
    method held {} {catch {my holds}; frame 5 100; frame 6 100}
    method shown {} {frame 1 100; hit 1 -damage 1 2; catch {my shows}; set n $image; hit 3 -damage 2 2; frame 2 100}
    method none {} {incr n; catch {my shows}}
    method holds {} {hold}
    method shows {} {frame 7 500 -at {3 4}}
}

# what a script may keep over a frame and where one may stand, as the description of the commands tells it: those of the
# first part go on to picture 9, each of the others stops with an error
const PICTURES {4 5}
oo::class create KEEPS {
    variable n
    method literal {} {foreach p {4 5} {frame $p 10}; frame 9 1000}
    method constant {} {foreach p $PICTURES {frame $p 10}; frame 9 1000}
    method words {} {set w two; set l {1 2}; set f 0.5; frame 1 10; if {$w eq "two" && $f == 0.5} {frame 9 1000}}
    method picked {} {set p [lindex $PICTURES 1]; frame $p 10; frame 9 1000}
    method four {} {set a 1; set b 2; set c 3; set d 9; frame 1 10; frame $d 1000}
    method bodies {} {
        while {$n < 1} {incr n; frame 1 10}
        switch $n {1 {frame 2 10}}
        catch {frame 3 10}
        try {frame 4 10} finally {incr n}
        frame 9 1000
    }
    method caught {} {if {[catch {dx 500}]} {dx 1}; frame 9 1000}
    method moves {} {frame 1 10; my moved; frame 9 1000}
    method moved {} {set a 1; set b 2; set c 3; set d [list 4 5]; set e "$a$b"; dx [llength $d]}

    method made {} {frame 1 10; set l [list 1 $n]; frame 9 1000}
    method text {} {frame 1 10; set s "a$n"; frame 9 1000}
    method message {} {frame 1 10; catch {dx 500} m; frame 9 1000}
    method read {} {set l {4 5}; frame 1 10; set n [lindex $l 0]; frame 9 1000}
    method over {} {frame 1 10; set l {4 5}; foreach p $l {frame 9 1000}}
    method five {} {set a 1; set b 2; set c 3; set d 4; set e 9; frame $e 1000}
    method twice {} {foreach p {4 5} {foreach q {1 2} {frame 9 1000}}}
    method called {} {frame 1 10; my shown}
    method shown {} {frame 9 1000}
    method held {} {frame 1 10; my holds}
    method holds {} {hold}
    method mapped {} {frame 1 10; lmap p {4 5} {frame 9 1000}}
    method handled {} {frame 1 10; try {error no} on error {} {frame 9 1000}}
    method nested {} {frame 1 10; list a [frame 9 1000]}
    method answered {} {frame 1 10; catch {signal 1}; frame 9 1000}
    method leads {} {frame 1 10; my led}
    method led {} {goto literal}
    method waits {} {frame 1 10; after 10; frame 9 1000}
    method spins {} {frame 1 10; while 1 {}}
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

# a goto and nothing before it, a path and the senses the same
oo::class create AWAY {
    method away {} {goto away}
    method led {} {path away away}
    method finds {} {sense find -1 10 away}
    method finds_where {} {sense where -1 10 away away}
}

# a kind that goes by formulas of t, after 3 points at a velocity: whole ones, one past any place, and ones that
# break: each in place of a whole one is the end of the path
oo::class create PATHS {
    variable n x y vx vy now image amount rotation
    method goes {} {velocity 30 0; frame 1 100; path along down; frame 2 100; frame 3 1000; hold}
    method divided {} {velocity 30 0; frame 1 100; path divides down; frame 2 100; frame 3 1000; hold}
    method moved {} {velocity 30 0; frame 1 100; path along moves; frame 2 100; frame 3 1000; hold}
    method far {} {path huge deep; frame 1 100}
    method speaks {} {path along down; frame 1 100; signal 1; incr n; dx 5; contact watch 1 below -on 0; incr n; dy 2; frame 2 1000; hold}
    method wild {} {
        steer seek 1e38 1e38 1e38 1e38
        steer pursue 1e38 1e38 1e30 1 1e38 1e38
        set n [steer wander 1e15 1e15 1e30 1e30]
        frame 1 100
        steer arrive 0 1e38 0 1 1
        frame 2 100
    }
    method along {t} {expr {100 * $t}}
    method down {t} {expr {$n * $t}}
    method huge {t} {expr {1e30 * $t}}
    method deep {t} {expr {-1e38 * $t}}
    method late {t} {expr {$t < 0.18 ? 100 * $t : 1 / 0}}
    method keeps {t} {
        catch {set n 5}
        catch {incr ::game(score)}
        catch {dx 1}
        catch {rnd 6}
        expr {100 * $t}
    }
    method divides {t} {expr {1 / 0}}
    method moves {t} {dx 1}
    method shows {t} {frame 1 100}
    method leads {t} {goto goes}
    method begins {t} {path along down}
    method steers {t} {steer wander 1 2 3 4}
    method says {t} {signal 1}
    method starts {t} {timer start 1}
    method plays {t} {music play 1}
    method sets {t} {set n 5; return 1}
    method scores {t} {set ::game(score) 5; return 1}
    method asks {t} {game 1}
    method casts {t} {rnd 6}
    method holds {t} {key held 1}
    method freshens {t} {key fresh 1}
    method presses {t} {key pressed 1}
    method leans {t} {key axis lx}
    method hears {t} {music playing}
    method counts {t} {timer ms 1}
    method owns {t} {pocket count 1}
    method of_x {t} {return $x}
    method of_y {t} {return $y}
    method of_vx {t} {return $vx}
    method of_vy {t} {return $vy}
    method of_now {t} {return $now}
    method of_image {t} {return $image}
    method of_amount {t} {return $amount}
    method of_rotation {t} {return $rotation}
    method hides_x {t} {catch {expr {$x + 1}}; return 1}
    method adds_x {t} {expr {$x + 1}}
    method seeks {t} {sense find -1 100 goes}
    method finds {t} {its image}
    method turns {t} {while 1 {}}
    method texts {t} {return far}
    method nothing {t} {}
    method endless {t} {expr {1 / 0.0}}
    method sends {t} {send hit}
    method sends_far {t} {send hit -to holder}
    method sends_held {t} {send hit -held 1}
    method talks {t} {talk 1}
    method uses {t} {key use a}
    method converses {t} {say kid "Hello."}
    method offers {t} {answer "Yes." far; return 1}
    method trusts {t} {role param kid hp}
    method hidden {t} {return 1}
    unexport hidden
}

# a kind that senses others (-1 any, -2 a cell, else the number of a kind): what is found goes into its params, by takings that
# copy it, and by some that do what they may not or find an error; conditions of all sorts
oo::class create SENSES {
    variable hp d dx dy n rotation
    method finds {} {sense find 7 10.5 copies -seen; frame 1 100}
    method finds_any {} {sense find -1 -5 copies; sense find -1 1e9 copies; frame 1 100}
    method finds_cell {} {sense find -2 100 copies_cell; frame 1 100}
    method numbers {} {sense find -1 100 copies_numbers; frame 1 100}
    method numbers_of {} {sense find 7 100 copies_numbers; frame 1 100}
    method chooses {} {sense where -1 100 third copies_numbers; sense where 7 100 third copies_found; frame 1 100}
    method third {} {expr {[its script] == 3}}
    method copies_found {found x y} {set hp $found}
    method faces {} {rotate 90; sense find -1 100 copies_speed; frame 1 100}
    method nobody {} {sense find 5 100 copies; sense find 5 100 asks_hp; frame 1 100}
    method tells {} {sense find -1 100 writes_all; signal 3; frame 1 100}
    method slips {} {frame 1 100; sense find -1 100 steps_too; set n 9; frame 2 100}
    method goes_on {} {catch {sense where -1 100 divides copies}; catch {sense find -1 100 steps_too}; sense where -1 100 hides copies; frame 2 100}
    method after {} {sense find -1 100 copies; catch {its hp}; its hp; frame 1 100}
    method lurks {} {catch {set n [its hp]}; dx 5; sense find -1 100 copies; frame 1 100}
    method asks {} {sense where -1 100 asks_game copies; frame 1 100}
    method flies {} {path along along; frame 1 1000}
    method along {t} {expr {100 * $t}}

    method copies {found x y} {set d $found; set dx $x; set dy $y; if {$found >= 0} {set hp [its hp]}}
    method copies_cell {found x y} {set d $found; set dx [its tile]; set dy [its mod]; set n [its cell]}
    method copies_numbers {found x y} {set d [its script]; set dx [its flip]; set dy [its image]; set n [its rotation]}
    method copies_speed {found x y} {set d [expr {round([its vx] * 100)}]; set dx [expr {round([its vy] * 100)}]; set dy $x; set n $y}
    method asks_hp {found x y} {set n $found; set n [its hp]}
    method writes_all {found x y} {set d $found; incr ::game(score); set hp 8}
    method steps_too {found x y} {set d 6; incr ::game(score); dx 1; set hp 0}

    method hides {} {catch {dx 1}; catch {set hp 0}; catch {incr ::game(score)}; return 1}
    method asks_game {} {expr {[its hp] + [game 1] + [its hp] + [rnd 0] + $rotation == 8}}

    method takes_sends {} {sense find -1 100 sends_too; set n 9; frame 1 100}
    method takes_uses {} {sense find -1 100 uses_too; set n 9; frame 1 100}
    method sends_too {found x y} {set d 6; send hit; set hp 0}
    method uses_too {found x y} {set d 6; key use a; set hp 0}

    method by_moves {} {sense where -1 100 moves copies; set n 9; frame 1 100}
    method by_shows {} {sense where -1 100 shows copies; set n 9; frame 1 100}
    method by_seeks {} {sense where -1 100 seeks copies; set n 9; frame 1 100}
    method by_writes {} {sense where -1 100 writes copies; set n 9; frame 1 100}
    method by_scores {} {sense where -1 100 scores copies; set n 9; frame 1 100}
    method by_divides {} {sense where -1 100 divides copies; set n 9; frame 1 100}
    method by_texts {} {sense where -1 100 texts copies; set n 9; frame 1 100}
    method by_nothing {} {sense where -1 100 nothing copies; set n 9; frame 1 100}
    method by_turns {} {sense where -1 100 turns copies; set n 9; frame 1 100}
    method by_wings {} {sense where -1 100 wings copies; set n 9; frame 1 100}
    method by_tile {} {sense where -1 100 tile copies; set n 9; frame 1 100}
    method by_hidden {} {sense where -1 100 hidden copies; set n 9; frame 1 100}
    method by_words {} {sense where -1 100 copies copies; set n 9; frame 1 100}
    method by_first {} {sense where -1 100 first copies; set n 9; frame 1 100}
    method by_sends {} {sense where -1 100 sends copies; set n 9; frame 1 100}
    method by_uses {} {sense where -1 100 uses copies; set n 9; frame 1 100}
    method sends {} {send hit; return 1}
    method uses {} {key use a; return 1}
    method moves {} {dx 1}
    method shows {} {frame 1 100}
    method seeks {} {sense find -1 100 copies}
    method writes {} {set hp 0; return 1}
    method scores {} {set ::game(score) 0; return 1}
    method divides {} {expr {1 / 0}}
    method texts {} {return far}
    method nothing {} {}
    method turns {} {while 1 {}}
    method wings {} {its wings}
    method tile {} {its tile}
    method hidden {} {return 1}
    unexport hidden
    method first {} {expr {[its hp] / ([its hp] - 5)}}
}

# a kind that tries every number as a button, and tells by a signal which the commands take: held from 0, fresh from 50,
# pressed from 100, use from 150
oo::class create BUTTONS {
    method asks {} {
        for {set b -2} {$b < 40} {incr b} {
            if {![catch {key held $b}]} {signal $b}
            if {![catch {key fresh $b}]} {signal [expr {50 + $b}]}
            if {![catch {key pressed $b}]} {signal [expr {100 + $b}]}
        }
        frame 1 100
        hold
    }
    method keys_asks {} {
        for {set b -2} {$b < 40} {incr b} {if {![catch {key use $b}]} {signal [expr {150 + $b}]}}
    }
}

# a kind with rules of keys, one method for each tick the test plays: waits is led by poke to steps, whose first step makes
# many of the things a step may, and by hit to turned; the rules look, send and use, some do what they may not
oo::class create KEYS {
    variable n m now x image
    method waits {} {frame 1 100; hold}
    method steps {} {
        incr n
        incr ::game(score)
        dx 5
        signal 4
        if {$m == 0} {sense find -1 100 takes}
        frame 2 100
        hold
    }
    method turned {} {flip; frame 3 100; hold}
    method takes {d dx dy} {set m $d}

    method keys_sends {} {send poke; if {$image == 2 && $n == 1 && $x == 5} {signal 7}}
    method keys_both {} {send poke; send hit; key use fwd; signal 8}
    method keys_through {} {if {[my presses]} {my pokes}}
    method presses {} {key pressed a}
    method pokes {} {send poke; signal 9}
    method keys_unmeant {} {send stop; key use a}
    method keys_nothing {} {}
    method keys_answers {} {return far}
    method keys_uses {} {key use arrows a}
    method keys_back {} {key use back}
    method keys_tries {} {
        catch {dx 1}
        catch {set n 5}
        catch {incr ::game(score)}
        catch {goto turned}
        catch {key use a tap}
        if {[key held a]} {send poke}
    }
    method keys_slips {} {send poke; signal 1; dx 1; send hit; signal 2}
    method keys_signals {} {signal 1; signal 2}

    method keys_leads {} {goto turned}
    method keys_shows {} {frame 9 100}
    method keys_moves {} {dx 1}
    method keys_flips {} {flip}
    method keys_goes {} {velocity 1 2}
    method keys_steers {} {steer wander 1 2 3 4}
    method keys_branches {} {branch}
    method keys_holds {} {hold}
    method keys_exits {} {go 1}
    method keys_sounds {} {sound 1}
    method keys_tells {} {tell holder hit}
    method keys_starts {} {timer start 1}
    method keys_plays {} {music play 1}
    method keys_draws {} {pocket draw 1 2}
    method keys_masks {} {masks 1}
    method keys_vanishes {} {vanish}
    method keys_paths {} {path keys_nothing keys_nothing}
    method keys_finds {} {sense find -1 100 takes}
    method keys_reads {} {its n}
    method keys_writes {} {set n 5}
    method keys_scores {} {set ::game(score) 5}
    method keys_no_event {} {send 3}
    method keys_none {} {send -1}
    method keys_nobody {} {send hit -to 255}
    method keys_two_ways {} {send hit -to 1 -held 1}
    method keys_no_point {} {send hit -held 256}
    method keys_below_point {} {send hit -held -1}
    method keys_held_no_event {} {send 3 -held 1}
    method keys_no_talk {} {talk 65535}
    method keys_taps {} {key use a tap}
    method keys_past {} {key use a 33}
    method keys_between {} {key use a 17}
    method keys_below {} {key use -1}
    method keys_empty {} {key use}
    method keys_far {} {signal 256}
    method keys_divides {} {expr {1 / 0}}
    method keys_endless {} {while 1 {}}
    method Keys_hidden {} {send poke}
}
