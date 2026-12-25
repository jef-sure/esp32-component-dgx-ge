# a thing of pockets: five go into one place; dropped, it lies, kept by the world
enum event dropped picked

oo::class create KNIFE {
    variable poison
    variable amount
    constructor {} {
        set poison 0
    }

    method held {} {
        masks 2
        frame EIGHT 1000
        hold
    }

    method lying {} {
        world keep  ;# lying, the world keeps it; in a hand it is no object of the world
        masks 1
        frame [expr {$EIGHT + $amount - 1}] 1000  ;# a stack lying shows so many
        hold
    }

    method poisoned {} {
        set poison 1
        goto held
    }
}

stack 5
on dropped held lying now
on picked lying held now
