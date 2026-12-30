# one who reaches for things: its hand finds them by its mask; it holds one at its hand, and has two pockets
enum event got drink picked reach throw drank sip crush drained crushed sated

oo::class create REACHER {
    variable glad
    constructor {} {set glad 0}

    method idle {} {
        masks
        frame FOUR 100
        hold
    }

    method reaching {} {
        masks 1
        hit 1 -event picked 1
        frame FOUR 100
        hold
    }

    method glad {} {
        incr glad
        goto idle
    }

    method throwing {} {
        release hand 60 -40
        frame FOUR 100
        hold
    }

    method sips {} {
        send drained -held hand
        frame FOUR 100
        hold
    }

    method crushes {} {
        send crushed -held hand
        frame FOUR 100
        hold
    }
}

pockets 1
on reach idle reaching now
on got reaching glad now
on drink reaching glad now
on throw idle throwing now
on sip idle sips now
on sated sips glad now
on crush idle crushes now
