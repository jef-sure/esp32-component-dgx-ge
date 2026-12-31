# the life of a lamp
enum event lit pressed flicker

oo::class create LAMP {
    variable mod tile value
    constructor {} {
        set mod 0
        set tile 0
        set value 0
    }
    method off {} {
        hold
    }
    method on {} {
        set mod $value
        timer start flicker
        while {1} {frame none 5000}
    }
    method pushed {} {
        set mod 1
        while {1} {frame none 5000}
    }
    method flickers {} {
        set mod 9
        while {1} {frame none 5000}
    }
}

on lit off on now
on pressed off pushed now
on flicker on flickers now
