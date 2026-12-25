# a button, the life of its cell: pressed, its tile down (7) and a timer of the cell started; the timer's event, up (6)
enum event press release

oo::class create BUTTON {
    variable mod tile
    constructor {} {
        set mod 0
        set tile 0
    }

    method rest {} {
        hold
    }

    method pressed {} {
        set tile 7
        timer start down
        sound 1
        hold
    }

    method up {} {
        set tile 6
        hold
    }
}

on press rest pressed now
on release rest up now
