# timers: a clock of the game, going from its start, every second; a bomb once in 5 s whatever one does (its event boom);
# an alarm every 500 ms no longer than 2 s, stopped as one leaves the scene (its event ring); a watch reads the clock
enum event ring

oo::class create WATCH {
    variable left lost
    constructor {} {
        set left 0
        set lost 0
    }

    method look {} {
        set left [expr {round(60 - [timer ms clock] / 1000.0)}]
        if {[timer ms clock] >= 3000} {goto Over}
        hold
    }

    method Over {} {
        set lost 1
        hold
    }

    method rang {} {
        set left [timer ms alarm]
        hold
    }
}

on ring look rang now
