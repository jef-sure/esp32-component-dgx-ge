enum event got drink

oo::class create TAKER {
    variable glad
    constructor {} {
        set glad 0
    }

    method idle {} {
        frame FOUR 100
        hold
    }

    method glad {} {
        incr glad 1
        goto idle
    }

    method drinking {} {
        frame FOUR 100
        hold
    }
}

pockets 3
on got idle glad now
on drink idle drinking now
