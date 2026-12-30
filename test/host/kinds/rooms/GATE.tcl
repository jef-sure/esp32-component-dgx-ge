# the life of a gate: told to open it goes up a point every 100 ms, says so at the top, and stays there
enum event open crumble

oo::class create GATE {
    variable mod tile by
    constructor {} {
        set mod 0
        set tile 0
        set by 1
    }

    method rest {} {
        hold
    }

    method opening {} {
        while {$mod < 4} {
            frame none 100
            incr mod $by
        }
        signal 1
        hold
    }
}

on open rest opening now
