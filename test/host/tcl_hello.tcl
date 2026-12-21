# The bot of hello (examples/hello/game_data/BOT.anim) with its scripts as methods: the end of a method is the end of
# its script, which goes on again from its start; a stride is a walk round with a branch point at its end.
oo::class create BOT {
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
