# a thing of a room: lying, taken into the hand, let go to fly; a wall drops it down along itself, a floor breaks it
enum event picked thrown landed bumped knocked drained crushed sated

oo::class create BOTTLE {
    variable vx vy fill
    constructor {} {set fill 0}

    method lying {} {
        world keep
        masks 1
        frame ONE 1000
        hold
    }

    method held {} {
        masks 1
        frame ONE 1000
        hold
    }

    method flying {} {
        masks
        contact on landed -beside bumped
        accel 0 400
        while {1} {frame ONE 40}
    }

    method drops {} {
        velocity 0 $vy
        while {1} {frame ONE 40}
    }

    method broken {} {
        contact off
        velocity 0 0
        accel 0 0
        frame EIGHT 100
        frame FOUR 1000
        hold
    }

    # knocked by a wind: it goes off, a thing that lay
    method slides {} {
        contact off
        velocity 100 0
        while {1} {frame ONE 40}
    }

    # rolls 100 points on in a second, and stops
    method rolls {} {
        velocity 100 0
        frame ONE 1000
        velocity 0 0
        frame ONE 1000
        hold
    }

    # drunk of in the hand: the holder is told, and it is gone a little later
    method empty {} {
        incr fill -1
        send sated -to holder
        frame EIGHT 100
        vanish
        hold
    }

    method crumbs {} {
        vanish
        hold
    }
}

take picked hand hand -event drink
on picked lying held now
on thrown held flying now
on bumped flying drops now
group in_air flying drops
on landed in_air broken now
on knocked lying slides now
on drained held empty now
on crushed held crumbs now
