# A cat that knows the door: it senses it and reads its params, and one appears by it
enum event hit purr push

oo::class create CAT {
    variable naps speed
    constructor {} {set naps 2; set speed 0}

    method sit {} {frame CAT_SIT 100; hold}

    method purrs {} {
        frame CAT_SIT 200
        sense where DOOR 60 whole found
        appear DOOR push 10 20 -with [list speed [expr {$speed + 1}]]
        hold
    }

    method whole {} {expr {[its hp] > 0}}
    method found {far dx dy} {if {$far >= 0} {set speed [its speed]}}
}
on purr sit purrs now
