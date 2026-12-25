# the clock of the scripts: slow motion however the calls come, an event from its own say, one in its past, a long absence
enum event go

oo::class create TIMING {
    variable n speed
    constructor {} {
        set n 0
        set speed 100  ;# ms a step of stepper
    }

    # an eighth of a point a second: 12.5 points in 100 s
    method creep {} {
        velocity [expr {1 / 8.0}] 0
        frame ONE 60000
        frame ONE 60000
        hold
    }

    # an eighth of a point a second a second from rest: 6.25 points and 1.25 a second at 10 s
    method slow {} {
        accel [expr {1 / 8.0}] 0
        frame ONE 60000
        hold
    }

    # tells the game, which answers go at once: the rest of the step is not made
    method caller {} {
        signal 1
        dx 7
        frame ONE 100
        hold
    }

    method gone {} {
        set n 5
        frame EIGHT 50
        dx 10
        frame ONE 50
        hold
    }

    # 20 points a second
    method runner {} {
        velocity 20 0
        frame ONE 1000
        hold
    }

    # a frame of 166 ms for ever: half an hour is 10843 of them, all lived through
    method tick {} {
        incr n 1
        frame ONE 166
    }

    # a step every speed ms, the speed read as each frame begins (the game changes it)
    method stepper {} {
        signal 2
        frame none $speed
    }

    # a time below 1 is 1 ms, above 65535 is 65535; the picture an expression too, or moved
    method bounds {} {
        frame [expr {$ONE + $n}] [expr {$speed - 1000}]
        frame ONE [expr {$speed * 1000}] -at {2 -1}
        hold
    }
}

on go caller gone now
on go runner gone now
