# The bot of hello (examples/hello/game_data/BOT.anim) with its scripts as methods: the end of a method is the end of
# its script, which goes on again from its start; a stride is a walk round with a branch point at its end. What the
# buttons do is in keys_stand and keys_walk, run once a tick while it stands and while it walks.
enum event walk stop hop turn

# it stops so far from a side of the screen that a hop on the way still lands on it
const WIDTH 320
const SIDE 22

oo::class create BOT {
    variable x

    # an arrow turns it that way and it walks on, unless the side of the screen is ahead
    method keys_stand {} {
        if {![my at_side]} {
            if {[key held back]} {send turn}
            if {[key held fwd]} {send walk}
        }
        my hops
    }

    # it stops after the stride it is in
    method keys_walk {} {
        if {![key held fwd] || [my at_side]} {send stop}
        my hops
    }

    method hops {} {if {[key pressed a] || [key pressed b] || [key pressed tap]} {send hop}}

    # the arrow held leads out by the side it is at
    method at_side {} {expr {([key held left] && $x <= $SIDE) || ([key held right] && $x >= $WIDTH - $SIDE)}}

    method stand {} {frame BOT_STAND 1000}

    # turned round where it stands, and standing again at once
    method turn {} {flip; goto stand}

    # a stride: two pictures, 2 points forward each; a stop is taken between strides
    method walk {} {frame BOT_WALK_1 100; dx 2; frame BOT_WALK_2 100; dx 2; branch}

    # a hop: up 21 points and down again
    method hop {} {
        sound 0
        signal 1
        foreach d {-6 -5 -4 -3 -2 -1 1 2 3 4 5 6} {frame BOT_HOP 35; dy $d}
        goto stand
    }

    # a hop on the way: the same arc, a point forward a picture
    method leap {} {
        sound 0
        signal 1
        foreach d {-6 -5 -4 -3 -2 -1 1 2 3 4 5 6} {frame BOT_HOP 35; dx 1; dy $d}
        goto stand
    }
}
