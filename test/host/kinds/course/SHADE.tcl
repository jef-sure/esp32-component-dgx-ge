# rules of a map whose timers are the map's
enum event arm bomb

oo::class create SHADE {
    variable bombs
    constructor {} {
        set bombs 0
    }
    method waits {} {
        hold
    }
    method arms {} {
        timer start bomb
        sound 0
        goto waits
    }
    method booms {} {
        incr bombs
        goto waits
    }
}

on arm waits arms now
on bomb waits booms now
