# a page of settings: the game's actor (SETTINGS: params only) and controls of its params: a switch (its picture by
# its value), a slider 0..3 (more, less)
oo::class create SETTINGS {
    variable sound volume
    constructor {} {
        set sound 1
        set volume 2
    }

    method rest {} {
        hold
    }
}
