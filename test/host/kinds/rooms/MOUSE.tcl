# it runs right till a wall, and stays there
enum event runs bump clear swaps litters

oo::class create MOUSE {
    variable room bumps
    constructor {} {
        set room -5
        set bumps 0
    }

    method waits {} {
        frame BRICK 100
        hold
    }

    method running {} {
        contact on bump
        velocity 100 0
        while {1} {
            set room [scene here]
            frame BRICK 50
        }
    }

    method stopped {} {
        velocity 0 0
        incr bumps
        set room [scene here]
        frame BRICK 50
        hold
    }

    # one more in its place
    method swaps {} {
        vanish
        appear MOUSE bump 6 5
        hold
    }

    # another in another room, in the middle of its run
    method litters {} {
        contact on bump
        velocity 100 0
        frame BRICK 50
        appear MOUSE bump 9 9 -in 4
        while {1} {frame BRICK 50}
    }

    # asks the game to take the map away
    method ends {} {
        signal 1
        frame BRICK 50
        hold
    }
}

on runs waits running now
on bump running stopped now
on clear waits ends now
on swaps waits swaps now
on litters waits litters now
on bump litters stopped now
