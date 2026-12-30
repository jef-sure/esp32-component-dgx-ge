# a thing on a floor: with the floor gone from under it, it falls, and lies where it lands
enum event unfloored landed pushed

oo::class create POT {
    variable falls
    constructor {} {set falls 0}

    method lying {} {
        contact off
        velocity 0 0
        accel 0 0
        frame DOT 1000
        hold
    }

    method falling {} {
        incr falls
        contact on landed
        accel 0 400
        while {1} {frame DOT 40}
    }

    # over the edge to the right
    method rolls {} {
        velocity 100 0
        frame DOT 150
        velocity 0 0
        hold
    }
}

on unfloored lying falling now
on landed falling lying now
on pushed lying rolls now
