# What the things of the test share: they stand, they are hit and pushed, and they count so
enum event hit push

proc half {n} {expr {$n / 2}}

oo::class create THING {
    variable hp
    constructor {} {set hp 6}

    method stand {} {frame DOOR_SHUT $WAIT}

    # no script: the class does not export it
    method hurt {} {incr hp -1}
    unexport hurt
}
