# The scripts of parity.anim as the methods of a class, each to do the same: the end of a method is the end of its
# script, which begins again. The events are in another order than there, so their numbers here are not the pack's.
enum event go stop hit

oo::class create PARITY {
    variable steps hurts

    method stand {} {frame STAND 120; frame STAND 80 -at {1 -2}}

    method walk {} {
        incr steps
        incr steps
        sound 3
        frame WALK_1 100
        dx 2
        incr hurts
        frame WALK_2 100 -at {-1 3}
        dx 2
        dy -1
        signal 1
        incr hurts -1
        branch
        incr steps -1
    }

    method turned {} {
        rotate 90
        velocity 40 10
        accel 0 30
        frame TURN 70
        dx 5
        flip
        accel -12 7
        frame TURN 90 -at {3 4}
        rotate 180 -to
        dx -3
        velocity -25 0
        frame STAND 45
        rotate -90
        accel 0 0
    }

    method fallen {} {
        velocity 0 0
        accel 0 0
        incr hurts
        signal 2
        frame FALLEN 150
        hold
    }
}
