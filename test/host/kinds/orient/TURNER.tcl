enum event touched go

oo::class create TURNER {
    variable deg got d dx
    variable rotation vx vy
    constructor {} {
        set deg 0
        set got 0
        set d 0
        set dx 0
    }

    method stand {} {
        frame ARROW 100
        hold
    }

    # turned by a number, rounded to a quarter turn: each from no turn
    method c45 {} {
        rotate 45
        hold
    }

    method c44 {} {
        rotate 44
        hold
    }

    method cm45 {} {
        rotate -45
        hold
    }

    method c135 {} {
        rotate 135
        hold
    }

    method cm90 {} {
        rotate -90
        hold
    }

    method c450 {} {
        rotate 450
        hold
    }

    method cm135 {} {
        rotate -135
        hold
    }

    method c225 {} {
        rotate 225
        hold
    }

    # the same by a param and by a variable of the game
    method by_param {} {
        rotate $deg
        hold
    }

    method by_var {} {
        rotate $::game(facing)
        hold
    }

    # into a turn: a number, an expression
    method to_180 {} {
        rotate 90
        rotate 180 -to
        hold
    }

    method to_expr {} {
        rotate 90
        rotate [expr {$deg * 90}] -to
        hold
    }

    method twice {} {
        rotate 90
        rotate 90
        rotate -270
        hold
    }

    # what is said in its axes, turned: velocity, accel, dx, dy, the picture's offset, a release
    method moves {} {
        rotate 90 -to
        velocity 40 0
        accel 0 300
        set got [expr {round($vx)}]
        set d [expr {round($vy)}]
        dx 3
        dy 2
        carry hand HILT
        frame ARROW 100 -at {2 1}
        release hand 120 -60
        shoot hand TURNER 300 0
        hold
    }

    # a path is of the axes it began in
    method walk {} {
        rotate 90 -to
        path walk_x walk_y
        frame ARROW 1000
        rotate 0 -to
        frame ARROW 1000
        hold
    }

    # the turn read: rotation, degrees
    method reads {} {
        rotate 270 -to
        set got $rotation
        if {$rotation == 270} {goto Up}
        set d 1
        hold
    }

    method Up {} {
        set d 2
        hold
    }

    # the one sensed: its turn, and where it is from here in this one's axes
    method looks {} {
        rotate 90 -to
        sense where any 100 looks_fits looks_found
        hold
    }

    # a mask watched in front: as it faces
    method watches {} {
        contact watch FEET front -on touched
        frame ARROW 100
        frame ARROW 100
        frame ARROW 100
        hold
    }

    method watches_down {} {
        rotate 90 -to
        contact watch FEET front -on touched
        frame ARROW 100
        frame ARROW 100
        frame ARROW 100
        hold
    }

    method got_touched {} {
        set got 1
        hold
    }

    # steered in its axes: the target down of its pictures is on its left in the scene
    method steers {} {
        rotate 90 -to
        steer seek 10 100 0 50
        hold
    }

    method walk_x {t} {expr {$t * 10}}
    method walk_y {t} {expr {0}}

    method looks_fits {} {expr {[its rotation] == 180}}

    method looks_found {found dx_ dy} {
        set d $found
        set dx $dx_
        if {$found >= 0} {
            set got [its rotation]
        }
    }
}

on touched watches got_touched now
on touched watches_down got_touched now
