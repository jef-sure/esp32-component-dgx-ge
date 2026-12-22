# The scripts of parity.anim as the methods of a class, each to do the same: the end of a method is the end of its
# script, which begins again. The events are in another order than there, so their numbers here are not the pack's.
enum event go stop hit
# the questions to the game, in the order of parity.anim
enum game strength depth far low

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

    method dice {} {set steps [rnd 100]; set hurts [rnd $steps]; frame STAND 10}

    method edges {} {set steps [rnd 0]; set hurts [rnd -3]; frame STAND 10; set steps [rnd 100000]; frame WALK_1 10}

    method asks {} {
        set hurts [expr {round([game depth] * 100)}]
        set steps [game strength]
        frame STAND 7
        set steps [expr {round([game far] / 1000000)}]
        set hurts [game low]
        frame WALK_1 7
        set hurts 0
    }

    method keys {} {
        set steps [expr {[key held a] + [key held fwd] * 2 + [key held back] * 4 + [key held tap] * 8 + [key held r3] * 16}]
        set hurts [expr {[key fresh a] + [key fresh fwd] * 2 + [key pressed b] * 4 + [key pressed tap] * 8 + [key pressed back] * 16}]
        flip
        frame STAND 7
        set steps [expr {round([key axis lx] * 1000)}]
        set hurts [expr {round([key axis rt] * 1000 + [key axis ry] * 100000)}]
        rotate 90
        frame WALK_1 7
    }

    method waits {} {set steps [timer ms clock]; set hurts [expr {[timer ms bomb] * 10 + [music playing]}]; frame STAND 7}

    method bag {} {set steps [pocket count WALKER]; set hurts [pocket count 8]; frame STAND 7}

    method scores {} {
        set ::game(score) 5
        signal 1
        incr ::game(lives)
        incr steps
        incr ::game(score) $steps
        incr ::game(score)
        frame STAND 50
        set hurts [expr {$::game(score) + $::game(lives)}]
        set ::game(light) [expr {$::game(lives) % 3}]
        set ::game(light) $::game(light)
        frame WALK_1 50
        incr ::game(lives)
    }

    method strikes {} {
        masks BODY TIP
        hit TIP -damage 3 -event hit BODY 15
        hit TIP -damage -32768 -recoil stop BODY FEET
        frame STAND 20
        frame WALK_1 20
        hit BODY -damage 32767 -event go -recoil hit FEET TIP
        frame WALK_2 20
        masks FEET
        frame STAND 20
        hit FEET BODY
        masks 15 FEET BODY
        hit 15 -event stop TIP
        frame TURN 20
        masks
        frame STAND 20
    }

    method watches {} {
        contact watch BODY inside -within 0 -on hit
        contact watch FEET below -within 255 -on go -off stop
        contact watch TIP any -on go
        frame STAND 10
        contact watch BODY above -on hit -off go -first 1
        contact watch FEET left -off stop -first 255
        frame WALK_1 10
        contact watch BODY right -within 3 -on stop
        contact watch FEET beside -on go
        frame WALK_2 10
        contact watch BODY front -off hit
        contact watch FEET back -within 7 -on stop -off go
        frame TURN 10
        contact unwatch BODY
        contact watch TIP any -on go
        contact unwatch FEET
        contact unwatch BODY
        frame STAND 10
        contact unwatch TIP
        contact on stop
        frame WALK_1 10
        contact on
        frame WALK_2 10
        contact off
    }

    method touches {} {
        contact watch TIP inside -on hit
        contact watch FEET below -within 2 -on go -off stop
        accel 0 200
        frame FALLEN 100
        frame STAND 900
        hold
    }

    method soaked {} {
        contact unwatch TIP
        contact watch FEET below -on go
        frame TURN 60
        contact watch FEET below -on go -off stop
        frame STAND 900
        hold
    }

    method landed {} {
        velocity 60 0
        accel 0 0
        contact watch FEET below -off stop
        frame WALK_1 100
        frame WALK_2 2000
        hold
    }

    method dives {} {
        rotate 90
        contact unwatch FEET
        contact watch BODY front -within 3 -on hit -off go
        velocity 100 -30
        frame TURN 2000
        hold
    }

    method ashore {} {
        rotate 0 -to
        contact on
        contact watch BODY beside -on go
        velocity 80 0
        frame WALK_1 2000
        hold
    }

    method drops {} {
        contact off
        contact unwatch BODY
        velocity 0 0
        contact watch FEET below -off stop -first 2
        frame FALLEN 500
        hold
    }

    method rests {} {
        contact unwatch FEET
        contact watch FEET below -off stop -first 8
        contact on hit
        frame TURN 100
        velocity 0 40
        frame STAND 500
        hold
    }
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
    method held_arrows {} {key held arrows; frame STAND 100}
    method fresh_arrows {} {key fresh arrows; frame STAND 100}
    method pressed_arrows {} {key pressed arrows; frame STAND 100}
    method held_past {} {key held 64; frame STAND 100}
    method held_below {} {key held -1; frame STAND 100}
    method game_past {} {game 256; frame STAND 100}
    method game_below {} {game -1; frame STAND 100}
    method count_past {} {pocket count 65535; frame STAND 100}
    method count_below {} {pocket count -1; frame STAND 100}
    method ms_past {} {timer ms 255; frame STAND 100}
    method ms_below {} {timer ms -1; frame STAND 100}
    method masks_past {} {masks 1 16; frame STAND 100}
    method masks_below {} {masks -1; frame STAND 100}
    method hit_mask {} {hit 16 1; frame STAND 100}
    method hit_nothing {} {hit 1 -damage 3; frame STAND 100}
    method hit_other {} {hit 1 2 16; frame STAND 100}
    method hit_damage {} {hit 1 -damage 32768 2; frame STAND 100}
    method hit_heals {} {hit 1 -damage -32769 2; frame STAND 100}
    method hit_event {} {hit 1 -event 3 2; frame STAND 100}
    method hit_recoil {} {hit 1 -recoil -2 2; frame STAND 100}
    method hit_fifth {} {hit 1 2; hit 1 3; hit 1 4; hit 1 5; hit 1 6; frame STAND 100}
    method contact_past {} {contact on 3; frame STAND 100}
    method watch_mask {} {contact watch 16 below -on hit; frame STAND 100}
    method watch_no_event {} {contact watch 1 below -within 2; frame STAND 100}
    method watch_far {} {contact watch 1 below -within 256 -on hit; frame STAND 100}
    method watch_near {} {contact watch 1 below -within -1 -on hit; frame STAND 100}
    method watch_on {} {contact watch 1 below -on 3; frame STAND 100}
    method watch_off {} {contact watch 1 below -off -2; frame STAND 100}
    method watch_first {} {contact watch 1 below -off hit -first 256; frame STAND 100}
    method watch_first_below {} {contact watch 1 below -off hit -first -1; frame STAND 100}
    method watch_first_on {} {contact watch 1 below -on hit -first 8; frame STAND 100}
    method unwatch_past {} {contact unwatch 16; frame STAND 100}
}
