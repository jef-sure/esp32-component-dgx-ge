enum event jump turn crouch go ran
const stands {0 1}  ;# STAND, STAND_2: the pictures a crouch begins from

oo::class create HERO {
    variable dead seen went
    variable image
    constructor {} {
        set dead 0
        set seen 0
        set went 0
    }

    method stand {} {
        frame STAND 100
        frame STAND_2 100
    }

    method leap {} {
        frame LEAP 100
        hold
    }

    method turned {} {
        flip
        frame TURNED 100
        hold
    }

    method down_turned {} {
        rotate 90 -to
        frame TURNED 100
        hold
    }

    method crouch {} {
        frame CROUCH 100
        hold
    }

    method running {} {
        frame STAND 100
        hold
    }

    method ran {} {
        frame RUN 100
        hold
    }

    method went {} {
        set went 1
        frame STAND 100
        hold
    }

    # a button read by a step of the script itself: the game's input (dgx_ge_expr_input)
    method waits {} {
        frame STAND 100
        if {[key held a]} {goto Waits_on}
    }

    method Waits_on {} {
        set seen 1
        hold
    }

    # a piece: what every row of buttons begins with
    method Keys_alive {} {
        if {$dead} {return 1}
        return 0
    }

    method keys_stand {} {
        if {[my Keys_alive]} {return}
        if {[key pressed select]} {signal 7}  ;# the game is told and goes on
        if {[key fresh fwd] && [key fresh up]} {send jump; key use up fwd; return}
        if {[key held back]} {send turn; key use arrows; return}
        if {[key fresh down] && $image in $stands} {send crouch; return}
        if {[key held fwd]} {send go; return}
    }

    method keys_turned {} {
        if {[my Keys_alive]} {return}
        if {[key held fwd]} {send go}
    }

    method keys_running {} {
        if {[key held a]} {send ran}  ;# goes on: the next line reads it in the script the event led to
        if {$image == 5} {signal 9}  ;# RUN
        if {[key pressed tap]} {signal 11}  ;# a finger on the display, just now
    }
}

group movers stand turned down_turned

on jump stand leap now
on turn stand turned now
on crouch stand crouch now
on go movers went now
on ran running ran now
keys keys_stand stand
keys keys_turned turned down_turned
keys keys_running running
