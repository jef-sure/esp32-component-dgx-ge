enum event death end

oo::class create HALL {
    variable deaths
    constructor {} {
        set deaths 0
    }

    method rest {} {
        hold
    }

    method died {} {
        incr deaths 1
        if {$deaths <= 2} {goto Mark}
        set deaths 0
        go start
        goto rest
    }

    method Mark {} {
        go checkpoint
        goto rest
    }

    method ended {} {
        cell press 9
        go next
        goto rest
    }
}

on death rest died now
on end rest ended now
