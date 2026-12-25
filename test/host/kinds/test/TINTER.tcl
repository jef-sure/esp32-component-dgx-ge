# a script that tints the game's frame (tint): a color and a strength worked out at the step, then out of range (to the
# nearest), then none
oo::class create TINTER {
    variable k
    constructor {} {
        set k 3
    }

    method s {} {
        tint 1 0xFF40C0 [expr {$k * 10}]
        frame 0 100
        tint 2 [expr {$k - 8}] [expr {$k * 100}]
        frame 0 100
        tint 1 0 0
        hold
    }
}
