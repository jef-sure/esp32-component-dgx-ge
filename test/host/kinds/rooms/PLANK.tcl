# the life of a plank: told to crumble it is gone, and a board falls from its place
enum event open crumble falls
const COLS 4
const ROWS 3
const ROOM 12

oo::class create PLANK {
    variable mod tile
    constructor {} {
        set mod 0
        set tile 0
    }

    method rest {} {
        hold
    }

    method breaks {} {
        frame none 100
        set at [expr {[cell here] % $ROOM}]
        set tile 0
        appear BOARD falls [expr {$at % $COLS * 8}] [expr {$at / $COLS * 8 + 8}] -with [list col [expr {$at % $COLS}] row [expr {$at / $COLS}]]
        hold
    }
}

on crumble rest breaks now
