# the rules of the whole game
enum event second show_over bomb

oo::class create GAMER {
    variable seconds shows bombs steps
    constructor {} {
        set seconds 0
        set shows 0
        set bombs 0
        set steps 0
    }
    method first {} {
        set ::game(lives) 3
        goto rest
    }
    method rest {} {
        while {1} {
            incr steps
            frame none 1000
        }
    }
    method counts {} {
        incr seconds
        goto rest
    }
    method after {} {
        incr shows
        goto rest
    }
    method booms {} {
        incr bombs
        goto rest
    }
}

on second rest counts now
on show_over rest after now
on bomb rest booms now
