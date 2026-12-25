oo::class create LOOKOUT {
    variable d far hedge reach near
    constructor {} {
        set d -1
        set far -1
        set hedge -1
        set reach 20
        set near -1
    }

    method look {} {
        incr reach 10  ;# its nose: farther at every step (a radius worked out at the step)
        sense find MARKER $reach look_found
        sense find MARKER 100 look_found2 -seen
        sense find MARKER 60 look_found3 -seen
        sense find cell 100 look_found4 -seen
        frame SHEEPP 100
    }

    method look_found {found dx dy} {
        set near $found
    }

    method look_found2 {found dx dy} {
        set d $found
    }

    method look_found3 {found dx dy} {
        set far $found
    }

    method look_found4 {found dx dy} {
        set hedge $found
    }
}
