enum event tally top

oo::class create TALLY {
    variable seen
    constructor {} {
        set seen 0
    }

    method rest {} {
        frame 0 100
        hold
    }

    method counting {} {
        incr ::game(score) 10
        set seen $::game(score)
        if {$::game(score) < 30} {goto rest}
        set ::game(light) [expr {$::game(light) - 1}]
        goto rest
    }

    method topping {} {
        incr ::game(big) 1000
        goto rest
    }
}

on tally rest counting now
on top rest topping now
