# A door: a thing that opens, by a push or by a button
enum game near

oo::class create DOOR {
    superclass THING
    variable speed x y
    constructor {} {set speed -4}

    method shut {} {
        my hurt
        frame DOOR_SHUT [half 200]
        hold
    }

    method opens {} {
        incr ::game(score)
        foreach n {0 1 2} {frame DOOR_OPEN 100 -n $n}
        timer start bomb
        appear CAT hit $x $y
        goto swings
    }

    # a label: the actor stays in the script that goes to it
    method swings {} {
        if {[sense find CAT 40 seen] eq "" && [game near]} {go out}
        hold
    }
    unexport swings

    method seen {far dx dy} {set speed $far}

    method buttons {} {if {[key pressed a]} {send push}}
}
group closed stand shut
on push closed opens now
on hit opens shut branch
keys buttons closed
take hit pockets -draw hand -event purr -talk HELLO
