# watches what its masks touch as it goes: how many times it was told so into n, where it stood then into at
enum event falls goes rows met left again lists

oo::class create WATCHER {
    variable n at i q lost x y
    constructor {} {}

    method rest {} {
        frame BOX 1000
        hold
    }

    # down, till its feet touch something; only the tiles i and q if i is one
    method down {} {
        frame BOX 1
        if {$i} {contact watch FEET below -on met -only [list $i $q]} else {contact watch FEET below -on met}
        velocity 0 100
        frame BOX 1000
        hold
    }

    # to the right, till its body does; all but the tiles -i and q if i is below 0
    method right {} {
        frame BOX 1
        if {$i < 0} {
            contact watch BODY front -on met -off left -except [list [expr {-$i}] $q]
        } elseif {$i} {
            contact watch BODY front -on met -off left -only [list $i $q]
        } else {
            contact watch BODY front -on met -off left
        }
        velocity 100 0
        frame BOX 1000
        hold
    }

    # the same, by the tiles of the row it stands in
    method row {} {
        frame BOX 1
        contact watch BODY front -on met -row
        velocity 100 0
        frame BOX 1000
        hold
    }

    # the same watch said again and again changes nothing; of other tiles, it begins anew
    method same {} {
        contact watch BODY front -on met -only [list $i]
        frame BOX 10
        contact watch BODY front -on met -only [list $i]
        frame BOX 10
        contact watch BODY front -on met -only [list $q]
        frame BOX 10
        contact watch BODY front -on met
        frame BOX 1000
        hold
    }

    # one list after another, of a tile each: how many were taken
    method many {} {
        for {set i 1} {$i <= 40} {incr i} {
            contact watch BODY front -on met -only [list [expr {$i + 100}]]
            incr at
        }
        hold
    }

    method touched {} {
        incr n
        set at [expr {$x * 100 + $y}]
        velocity 0 0
        frame BOX 1000
        hold
    }

    method parted {} {
        incr lost
        frame BOX 1000
        hold
    }
}

group stood rest down right row same touched parted

on falls rest down now
on goes rest right now
on rows rest row now
on again rest same now
on lists rest many now
on met stood touched now
on left stood parted now
