# a thing of a room that is thrown, back off the walls and the floor until it lies; taken into the pockets
enum event picked landed bumped

oo::class create PEBBLE {
    variable vx vy bumps
    constructor {} {set bumps 0}

    method lying {} {
        world keep
        contact off
        masks 1
        velocity 0 0
        accel 0 0
        frame ONE 1000
        hold
    }

    method flying {} {
        contact on landed -beside bumped
        while {1} {frame ONE 40}
    }

    method back {} {
        incr bumps
        velocity [expr {-$vx * 0.5}] $vy
        while {1} {frame ONE 40}
    }

    # a contact at a side is told only by the event of a side
    method sides {} {
        contact on -beside bumped
        while {1} {frame ONE 40}
    }

    # nothing follows the event: it goes into the wall
    method heedless {} {
        contact on landed -beside bumped
        while {1} {frame ONE 40}
    }
}

stack 2
take picked pockets -event got
group off_walls flying back sides
group thrown flying back
on bumped off_walls back now
on landed thrown lying now
