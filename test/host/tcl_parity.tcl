# The scripts of parity.anim as the methods of a class, each to do the same: the end of a method is the end of its
# script, which begins again. The events are in another order than there, so their numbers here are not the pack's.
enum event go stop hit

oo::class create PARITY {
    variable steps hurts x y

    method stand {} {frame STAND 120; frame STAND 80 -at {1 -2}}

    method walk {} {
        incr steps
        incr steps
        sound 3
        frame WALK_1 100
        dx 2
        incr hurts
        frame WALK_2 100 -at {-1 3}
        dx 2
        dy -1
        signal 1
        incr hurts -1
        branch
        incr steps -1
    }

    method turned {} {
        rotate 90
        velocity 40 10
        accel 0 30
        frame TURN 70
        dx 5
        flip
        accel -12 7
        frame TURN 90 -at {3 4}
        rotate 180 -to
        dx -3
        velocity -25 0
        frame STAND 45
        rotate -90
        accel 0 0
    }

    method fallen {} {
        velocity 0 0
        accel 0 0
        incr hurts
        signal 2
        frame FALLEN 150
        hold
    }

    method tints {} {
        tint 1 0xFF40C0 70
        frame STAND 50
        tint 2 [expr {-$steps}] [expr {$steps * 200}]
        tint 0 [expr {$steps * 16777215}] [expr {-$steps}]
        frame WALK_1 50
    }

    method tells {} {tell holder hit; frame STAND 50; tell holder go; frame WALK_1 50}

    method cells {} {
        cell tell 451 hit 3
        cell tell [expr {$steps + 7}] stop
        frame STAND 50
        cell press 720
        cell clear [expr {$steps * 100}]
        frame WALK_1 50
    }

    method appears {} {
        appear WALKER go 200 55 -left
        frame STAND 50
        dx 3
        appear WALKER stop [expr {$x - 10.6}] [expr {$y + 0.5}]
        frame WALK_1 50
    }

    method gifts {} {
        incr steps
        appear WALKER go 10 20 -with [list hurts [expr {$steps * 3}] steps 100000]
        frame STAND 50
        appear WALKER hit 30 40 -left -with [list steps [expr {-$steps}]]
        appear WALKER go 50 60
        frame WALK_1 50
    }

    method kept {} {world keep; frame STAND 50; vanish; frame FALLEN 50; hold}

    method timers {} {
        timer start bomb
        timer start clock
        frame STAND 50
        timer hold clock
        timer go clock
        timer stop bomb
        frame WALK_1 50
    }

    method musics {} {
        music play theme
        music volume 30 -fade 500
        frame STAND 50
        music play boss -fade 65535
        music volume 100
        frame WALK_1 50
        music volume 0
        music stop
        music stop -fade 1000
        frame WALK_2 50
    }

    method leaves {} {go lift; frame STAND 50; go door; frame WALK_1 50}
}

# messages for the tests that listen to one of them closely: an event of the file, others appearing with params, one
# of them of a name the kind that appears has not, a tint said while another speaks
oo::class create SAYS {
    method told {} {tell holder go; frame STAND 100}
    method bears {} {appear WALKER go 200 55 -with {hurts 6 steps 5}; frame STAND 100}
    method bears_other {} {appear WALKER stop 1 2 -left -with {hurts 9}; frame STAND 100}
    method bears_strange {} {appear WALKER go 1 2 -with {steps 4 wings 2 hurts 6}; frame STAND 100}
    method dyes {} {tint 1 10 20; frame STAND 100}
}

# words out of range, each an error of its command the game hears nothing of
oo::class create WRONG {
    method layer_past {} {tint 3 0 0; frame STAND 100}
    method layer_below {} {tint -1 0 0; frame STAND 100}
    method holder_past {} {tell holder 3; frame STAND 100}
    method holder_none {} {tell holder -1; frame STAND 100}
    method cell_past {} {cell tell 5 3; frame STAND 100}
    method cell_none {} {cell tell 5 -1; frame STAND 100}
    method appear_past {} {appear WALKER 3 0 0; frame STAND 100}
    method appear_none {} {appear WALKER -1 0 0; frame STAND 100}
    method kind_past {} {appear 65536 go 0 0; frame STAND 100}
    method kind_below {} {appear -1 go 0 0; frame STAND 100}
    method place_past {} {appear WALKER go 3e9 0; frame STAND 100}
    method with_odd {} {appear WALKER go 0 0 -with {steps 1 hurts}; frame STAND 100}
    method with_word {} {appear WALKER go 0 0 -with {steps 1 hurts many}; frame STAND 100}
    method exit_past {} {go 256; frame STAND 100}
    method timer_past {} {timer start 255; frame STAND 100}
    method timer_below {} {timer go -1; frame STAND 100}
    method music_past {} {music play 255; frame STAND 100}
    method play_fade {} {music play theme -fade 65536; frame STAND 100}
    method stop_fade {} {music stop -fade -1; frame STAND 100}
    method level_past {} {music volume 101; frame STAND 100}
    method level_below {} {music volume -1; frame STAND 100}
    method level_fade {} {music volume 50 -fade 65536; frame STAND 100}
}
