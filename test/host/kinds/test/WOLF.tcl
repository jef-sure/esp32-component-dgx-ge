enum event ate eaten

oo::class create WOLF {
    variable d dx dy tvx tvy angle food seen
    constructor {} {
        set d -1
        set dx 0
        set dy 0
        set tvx 0
        set tvy 0
        set angle 0
        set food 0
        set seen 0
    }

    method hunt {} {
        masks 1 2
        hit 2 -damage 2 -event eaten -recoil ate 1
        sense find SHEEP 300 hunt_found
        if {$d < 0} {goto roam}
        steer pursue 60 30 $dx $dy $tvx $tvy
        frame WOLFP 100
    }

    method roam {} {
        set angle [steer wander 25 8 20 $angle]
        frame WOLFP 100
        goto hunt
    }

    method fed {} {
        incr food 1
        goto hunt
    }

    method hunt_found {found dx_ dy_} {
        set d $found
        set dx $dx_
        set dy $dy_
        if {$found >= 0} {
            set tvx [expr {round([its vx])}]
            set tvy [expr {round([its vy])}]
            set seen [its hp]
        }
    }
}

group hungry hunt roam
on ate hungry fed now
