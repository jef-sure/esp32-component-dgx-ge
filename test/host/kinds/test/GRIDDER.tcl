# walked from cell to cell (dgx_ge_walk_bind_t): told the side it goes and standing, each script says so as it begins
enum event left right up down stop drift

oo::class create GRIDDER {
    variable speed way
    constructor {} {
        set speed 20480  ;# 80 points a second
        set way -1
    }

    method stand {} {
        frame ONE 1000
        hold
    }

    method left {} {
        signal 0
        frame ONE 1000
        hold
    }

    method right {} {
        signal 1
        frame ONE 1000
        hold
    }

    method up {} {
        signal 2
        frame ONE 1000
        hold
    }

    method down {} {
        signal 3
        frame ONE 1000
        hold
    }

    method still {} {
        signal 4
        frame ONE 1000
        hold
    }

    # moves itself: the binding moves it while bound
    method drift {} {
        velocity 0 50
        frame ONE 1000
        hold
    }
}

group any stand left right up down still drift
on left any left now
on right any right now
on up any up now
on down any down now
on stop any still now
on drift any drift now
