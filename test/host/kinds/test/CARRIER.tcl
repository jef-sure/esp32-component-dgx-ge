# one who has pockets: three places; draws a knife, puts it away, throws knives while he has any
oo::class create CARRIER {
    method idle {} {
        frame FOUR 100
        hold
    }

    method arm {} {
        pocket draw hand KNIFE
        frame FOUR 100
        frame FOUR 100
        pocket stow hand
        frame FOUR 100
        hold
    }

    method throw {} {
        tailcall my Again
    }

    method Again {} {
        if {[pocket count KNIFE] == 0} {goto idle}
        shoot hand KNIFE 40 0
        frame FOUR 100
        goto Again
    }

    method twice {} {
        pocket draw hand KNIFE
        pocket draw hand KNIFE  ;# the hand holds one: nothing
        frame FOUR 100
        hold
    }
}

pockets 3
