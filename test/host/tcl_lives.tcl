# The lives of cells: the scripts of tcl_spike.anim and tcl_gate.anim as methods. The first two params of a life are the
# modifier of the cell and the tile in it, its own follow. A life ends where its script holds.

oo::class create SPIKE {
    variable mod tile

    method rest {} {hold}

    # trodden on: in, they come out; out, they stay so anew; on their way or out for good, nothing
    method start {} {
        if {$mod == 0} {
            sound 49
        } elseif {$mod != 255 && $mod & 0x80} {
            set mod 0x8F
        } else {
            hold
        }
        goto ticks
    }

    # trodden on again while they live
    method again {} {
        if {$mod != 255 && $mod & 0x80} {set mod 0x8F}
        goto ticks
    }

    method running {} {goto ticks}

    # out, a while there, in again
    method ticks {} {
        while {$mod != 9} {
            frame 0 83
            if {$mod == 255} continue
            if {$mod & 0x80} {
                incr mod -1
                if {!($mod & 0x7F)} {set mod 6}
            } elseif {[incr mod] == 5} {
                set mod 0x8F
            }
        }
        set mod 0
        hold
    }
    unexport ticks
}

oo::class create GATE {
    variable mod tile up opened

    method rest {} {signal 1; frame 0 50; hold}

    method opens {} {
        foreach high {4 9 12} {frame 0 100; set mod $high}
        incr opened
        signal 7
        frame 0 100
        while {$up > 0} {incr up -100; frame 0 100}
        goto shuts
    }

    method shuts {} {
        frame 0 70
        while {$mod > 0} {incr mod -3; branch; frame 0 70}
        branch
        set tile 8
        sound 2
        hold
    }

    method blinks {} {frame 0 50; set mod [expr {1 - $mod}]}
}
