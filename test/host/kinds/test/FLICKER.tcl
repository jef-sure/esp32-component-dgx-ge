# a flicker: every 100 ms a frame 0..8 by the dice of the game, the remainder of 23 by 5 kept in its own param
enum event light

oo::class create FLICKER {
    variable mod tile left
    constructor {} {
        set mod 0
        set tile 0
        set left 0
    }

    method rest {} {
        hold
    }

    method burning {} {
        set left [expr {23 % 5}]
        tailcall my Tick
    }

    method Tick {} {
        frame 0 100
        set mod [rnd 8]
        goto Tick
    }
}

on light rest burning now
