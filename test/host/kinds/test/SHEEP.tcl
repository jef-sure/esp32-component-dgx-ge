enum event eaten born bumped

oo::class create SHEEP {
    variable d dx dy wvx wvy angle gene hp
    constructor {} {
        set d -1
        set dx 0
        set dy 0
        set wvx 0
        set wvy 0
        set angle 0
        set gene 0
        set hp 5
    }

    method live {} {
        masks 1
        sense find WOLF 60 live_found
        if {$d >= 0} {goto run}
        set angle [steer wander 20 10 30 $angle]
        frame SHEEPP 100
    }

    method run {} {
        sense find WOLF 60 live_found
        if {$d < 0} {goto live}
        steer evade 40 20 $dx $dy $wvx $wvy
        frame SHEEPP 100
    }

    method dead {} {
        velocity 0 0
        frame SHEEPP 200
        vanish
        frame none 100
        hold
    }

    method live_found {found dx_ dy_} {
        set d $found
        set dx $dx_
        set dy $dy_
        if {$found >= 0} {
            set wvx [expr {round([its vx])}]
            set wvy [expr {round([its vy])}]
        }
    }
}

group alive live run
on eaten alive dead now
