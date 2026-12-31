# the rules of a map
enum event begins came left died end bomb press_lamp wipes lit falls

oo::class create LEVEL {
    variable maps came left deaths bombs roll beats
    constructor {} {
        set maps 0
        set came 0
        set left 0
        set deaths 0
        set bombs 0
        set roll -1
        set beats 0
    }
    method rest {} {
        while {1} {
            incr beats
            frame none 1000
        }
    }
    method laid {} {
        incr maps
        set roll [rnd 60000]
        goto rest
    }
    method comes {} {
        incr came
        goto rest
    }
    method leaves {} {
        incr left
        goto rest
    }
    method dies {} {
        incr deaths
        go start
        goto rest
    }
    method over {} {
        go end
        goto rest
    }
    method blown {} {
        incr bombs
        goto rest
    }
    # the cells of its rooms, and one that appears
    method presses {} {
        cell press 4
        cell tell 9 lit 7
        appear PLATE falls 5 6
        goto rest
    }
    method clears {} {
        cell clear 5
        goto rest
    }
}

on begins rest laid now
on came rest comes now
on left rest leaves now
on died rest dies now
on end rest over now
on bomb rest blown now
on press_lamp rest presses now
on wipes rest clears now
