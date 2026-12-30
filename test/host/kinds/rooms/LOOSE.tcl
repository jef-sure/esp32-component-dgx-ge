# the life of a loose floor: told to crumble it is gone in 200 ms
enum event open crumble

oo::class create LOOSE {
    variable mod tile
    constructor {} {
        set mod 0
        set tile 0
    }

    method rest {} {
        hold
    }

    method shaking {} {
        frame none 200
        set tile 0
        set mod 9
        sound 0
        hold
    }
}

on crumble rest shaking now
