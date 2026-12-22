# The scripts of parity.anim as the methods of a class, each to do the same: the end of a method is the end of its
# script, which begins again. The events are in another order than there, so their numbers here are not the pack's.
enum event go stop hit
# the questions to the game, in the order of parity.anim
enum game strength depth far low

oo::class create PARITY {
    variable steps hurts x y amount image now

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

    method hands {} {
        release hand 50 60
        carry hand BLADE_1
        frame STAND 20
        carry hand BLADE_2
        carry off BLADE_1
        carry belt BLADE_1
        release belt 1 2
        frame WALK_1 20
        flip
        incr hurts
        release hand 120 -60
        release hand 7 7
        frame WALK_2 20
        rotate 90
        release off [expr {$hurts - 0.5}] [expr {0.5 - $hurts * 3}]
        carry belt BLADE_1
        carry belt -1
        release belt 3 4
        frame TURN 20
        carry off BLADE_2
        release off
        carry hand BLADE_1
        release hand -32767 32767
        frame STAND 20
    }

    method draws {} {
        set steps [pocket count WALKER]
        set hurts $amount
        pocket draw hand WALKER
        pocket draw hand WALKER
        frame [expr {$amount + 1}] 20
        set hurts [pocket count WALKER]
        carry hand BLADE_2
        pocket draw off WALKER
        pocket draw belt WALKER
        frame WALK_1 25
        flip
        rotate 90
        release hand 120 -60
        pocket stow off
        pocket stow off
        pocket stow hand
        set steps [pocket count WALKER]
        frame WALK_2 30
    }

    method shoots {} {
        set steps [pocket count 8]
        shoot hand 8 300 0
        set hurts [pocket count 8]
        frame STAND 20
        flip
        rotate 90
        shoot off WALKER [expr {$steps + 12.5}] -0.5
        set steps [pocket count WALKER]
        frame WALK_1 20
        shoot belt 8
        shoot belt WALKER -32767 32767
        frame WALK_2 20
    }

    method hurries {} {
        incr hurts
        dx 5
        incr steps
        flip
        frame STAND 20
        incr ::game(score)
        dy 3
        incr hurts
        rotate 90
        incr steps -1
        masks FEET
        frame WALK_1 20
    }

    method arms {} {
        incr hurts
        pocket draw hand WALKER
        frame STAND 20
        incr hurts
        pocket stow hand
        frame WALK_1 20
    }

    method holds {} {frame STAND 1000; hold}
    method stows {} {pocket stow hand; pocket draw hand WALKER; frame WALK_1 1000; hold}
    method throws {} {release hand 10 0; pocket draw hand WALKER; frame WALK_2 1000; hold}
    method stowed {} {tell holder hit; dx 50; frame TURN 1000; hold}
    method thrown {} {tell holder stop; dx 50; frame TURN 1000; hold}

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

    # a formula is given t, a float
    method paths {} {
        set steps 120
        dx 1
        set hurts 300
        frame STAND 15
        path thrown_x thrown_y
        frame WALK_1 95
        dx 7
        dy -2
        frame WALK_2 60
        incr steps -30
        incr hurts 45
        flip
        frame WALK_1 85
        velocity 10 -20
        frame TURN 35
        rotate 90
        path swung_x swung_y
        dx 4
        frame WALK_2 90
        accel 5 -60
        frame TURN 40
        rotate 0 -to
        flip
        path run_x none
        frame WALK_1 25
        path none sunk_y
        frame WALK_2 70
        accel 0 0
    }
    method thrown_x {t} {expr {40 * $t}}
    method thrown_y {t} {expr {0 - $steps * $t + $hurts * $t * $t / 2}}
    method swung_x {t} {expr {sin($t * 3) * 50 - 30 * $t}}
    method swung_y {t} {expr {exp($t) + sqrt($t + 1) * $steps}}
    method run_x {t} {expr {$t * $steps}}
    method sunk_y {t} {expr {min($t * 200, 9)}}
    method none {t} {return 0}

    method steers {} {
        steer seek 60 20 30 -40
        frame STAND 20
        steer flee 50 15 10 $hurts
        frame WALK_1 20
        steer arrive 60 25 100 20 5
        incr hurts 3
        frame WALK_2 20
        flip
        steer pursue 70 30 40 -10 5 15
        frame STAND 20
        rotate 90
        accel 40 30
        frame TURN 20
        steer evade 45.5 12.25 -7 30 $steps -20
        frame WALK_1 20
        path away_x away_y
        frame WALK_2 20
        steer arrive 60 500 10 0 -80
        frame STAND 20
        steer seek 60 1000 0 0
        frame TURN 20
        steer flee -5 10 3 4
        frame STAND 20
    }
    method away_x {t} {expr {30 * $t}}
    method away_y {t} {expr {10 * $t}}

    method wanders {} {
        incr steps 100
        set steps [steer wander 60 10 30 $steps]
        frame STAND 10
    }

    method senses {} {
        sense where WALKER 100 hurt_4 into_d_dx
        frame STAND 10
        sense find any [expr {30 + $hurts}] into_dx_dy
        frame WALK_1 10
        sense find any [expr {2 + $steps}] into_d_dx
        frame WALK_2 10
        sense where WALKER 100 hurt_more copies_steps
        frame STAND 10
        sense where WALKER 100 hurt_more adds_steps -seen
        frame WALK_1 10
        set hurts 90
        flip
        rotate 90
        sense where WALKER 100 turned_so into_dx_dy
        frame WALK_2 10
        sense where any 100 shows_so copies_speed
        frame STAND 10
        sense where cell 60 grown into_d_dx
        frame WALK_1 10
        sense where cell 60 -seen grown copies_cell
        frame WALK_2 10
        sense find cell [expr {$steps * $steps * 1000}] copies_tile
        frame STAND 10
        sense where cell 60 overgrown into_hurts
        frame WALK_1 10
        sense find WALKER [expr {$hurts * 1000}] copies_hurts
        frame WALK_2 10
        rotate 0 -to
        flip
    }
    method hurt_4 {} {expr {[its hurts] >= 4}}
    method hurt_more {} {expr {[its hurts] > 4}}
    method turned_so {} {expr {[its flip] && [its rotation] == $hurts}}
    method shows_so {} {expr {[its image] == 3 && [its script] == 1}}
    method grown {} {expr {[its mod] >= 2}}
    method overgrown {} {expr {[its mod] > 200}}
    method into_d_dx {d dx dy} {set steps $d; set hurts $dx}
    method into_dx_dy {d dx dy} {set steps $dx; set hurts $dy}
    method into_hurts {d dx dy} {set hurts $d}
    method copies_steps {d dx dy} {set steps $dx; if {$d >= 0} {set hurts [its steps]}}
    method adds_steps {d dx dy} {set steps $dy; if {$d >= 0} {set hurts [expr {[its steps] * 2 + $hurts}]}}
    method copies_speed {d dx dy} {if {$d >= 0} {set steps [expr {round([its vx] * 100)}]; set hurts [expr {round([its vy] * 100)}]}}
    method copies_cell {d dx dy} {set steps $dy; if {$d >= 0} {set hurts [its cell]}}
    method copies_tile {d dx dy} {set steps $d; if {$d >= 0} {set hurts [expr {[its tile] * 10 + [its mod]}]}}
    method copies_hurts {d dx dy} {set steps $d; set hurts $dy; if {$d >= 0} {set hurts [its hurts]}}

    method ready {} {frame WALK_1 40; frame WALK_2 40; frame STAND 20}
    method leaps {} {
        set steps [expr {[key held a] + [key fresh up] * 2}]
        signal 5
        dx 4
        frame TURN 60
        dy -3
        frame BLADE_1 25
        goto paces
    }
    method turns {} {flip; incr hurts; frame TURN 35; goto ready}
    method ducks {} {frame FALLEN 30; hold}
    method paces {} {frame WALK_1 30; dx 2; frame WALK_2 30; dx 2; branch}
    method crosses {} {
        velocity -333 -207
        while 1 {
            set steps $x
            set hurts $y
            if {$x <= -3} {signal 6; frame WALK_2 15} else {frame WALK_1 15}
        }
    }

    # the rules of the buttons, each of the script it is named by; what most of them begin with is a method of its own
    method alive {} {expr {$hurts <= 8}}
    method walks {} {expr {$image == 2 || $image == 3}}
    method keys_ready {} {
        if {![my alive]} return
        if {[key pressed select]} {signal 7}
        if {[key fresh fwd] && [key fresh up]} {send go; key use up fwd; return}
        if {[key held back]} {send hit; key use fwd a; return}
        if {[key pressed b]} {key use arrows}
        if {[key fresh down] && [my walks]} {send stop; signal 8; return}
        if {[key held start]} {send stop}
        if {$image == 5} {signal 9}
    }
    method keys_leaps {} {
        if {[key held down]} {send stop}
        if {[key held down]} {send go}
        if {[key pressed tap]} {signal 10}
    }
    method keys_ducks {} {if {![key held down]} {send go}}
    method keys_paces {} {
        if {![my alive]} return
        if {![key held fwd]} {send stop}
        if {[key held up]} {send go}
        if {[timer ms clock] % 3 == 1} {signal 11}
        if {$now > 0.303 && $now < 0.318} {signal 12}
        if {$steps == 3 || [key held back]} {send hit}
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

# a param changed, then each step of the actor there is: the game may answer the change with an event at once, before the
# step is made
oo::class create CHANGES {
    variable steps hurts
    method led {} {frame FALLEN 100; hold}
    method shows {} {incr hurts; frame STAND 200 -at {1 2}}
    method moves_x {} {incr hurts; dx 5; frame STAND 200}
    method moves_y {} {incr hurts; dy 5; frame STAND 200}
    method flips {} {incr hurts; flip; frame STAND 200}
    method rotates {} {incr hurts; rotate 90; frame STAND 200}
    method flies {} {incr hurts; velocity 5 6; frame STAND 200}
    method falls {} {incr hurts; accel 5 6; frame STAND 200}
    method masked {} {incr hurts; masks BODY; frame STAND 200}
    method carries {} {incr hurts; carry hand BLADE_1; frame STAND 200}
    method releases {} {incr hurts; release hand 5 6; frame STAND 200}
    method shoots {} {incr hurts; shoot hand WALKER 5 6; frame STAND 200}
    method signals {} {incr hurts; signal 1; frame STAND 200}
    method sounds {} {incr hurts; sound 1; frame STAND 200}
    method tints {} {incr hurts; tint 1 2 3; frame STAND 200}
    method contact_on {} {incr hurts; contact on hit; frame STAND 200}
    method contact_off {} {incr hurts; contact off; frame STAND 200}
    method watches {} {incr hurts; contact watch TIP below -on hit; frame STAND 200}
    method unwatches {} {incr hurts; contact unwatch FEET; frame STAND 200}
    method hits {} {incr hurts; hit TIP BODY; frame STAND 200}
    method draws {} {incr hurts; pocket draw off WALKER; frame STAND 200}
    method stows {} {incr hurts; pocket stow hand; frame STAND 200}
    method keeps {} {incr hurts; world keep; frame STAND 200}
    method tells {} {incr hurts; tell holder hit; frame STAND 200}
    method tells_cell {} {incr hurts; cell tell 1 hit; frame STAND 200}
    method presses {} {incr hurts; cell press 1; frame STAND 200}
    method clears {} {incr hurts; cell clear 1; frame STAND 200}
    method appears {} {incr hurts; appear WALKER go 1 2; frame STAND 200}
    method vanishes {} {incr hurts; vanish; frame STAND 200}
    method leads {} {incr hurts; goto signals}
    method branches {} {incr hurts; branch; frame STAND 200}
    method holds {} {incr hurts; hold}
    method leaves {} {incr hurts; go door; frame STAND 200}
    method plays {} {incr hurts; music play theme; frame STAND 200}
    method hushes {} {incr hurts; music stop; frame STAND 200}
    method loudens {} {incr hurts; music volume 50; frame STAND 200}
    method starts {} {incr hurts; timer start bomb; frame STAND 200}
    method stops {} {incr hurts; timer stop bomb; frame STAND 200}
    method waits {} {incr hurts; timer hold bomb; frame STAND 200}
    method goes {} {incr hurts; timer go bomb; frame STAND 200}
    method paths {} {incr hurts; path formula formula; frame STAND 200}
    method formula {t} {return $t}
    method seeks {} {incr hurts; steer seek 60 10 3 4; frame STAND 200}
    method flees {} {incr hurts; steer flee 60 10 3 4; frame STAND 200}
    method arrives {} {incr hurts; steer arrive 60 10 5 3 4; frame STAND 200}
    method pursues {} {incr hurts; steer pursue 60 10 3 4 5 6; frame STAND 200}
    method evades {} {incr hurts; steer evade 60 10 3 4 5 6; frame STAND 200}
    method wanders {} {incr hurts; steer wander 60 10 0 0; frame STAND 200}
    method finds {} {incr hurts; sense find WALKER 100 found; frame STAND 200}
    method finds_where {} {incr hurts; sense where WALKER 100 fits found; frame STAND 200}
    method fits {} {return 1}
    method found {d dx dy} {set steps 77}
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
    method kind_none {} {appear 65535 go 0 0; frame STAND 100}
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
    method held_between {} {key held 17; frame STAND 100}
    method fresh_between {} {key fresh 28; frame STAND 100}
    method pressed_between {} {key pressed 20; frame STAND 100}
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
    method watch_first_none {} {contact watch 1 below -off hit -first 0; frame STAND 100}
    method watch_first_below {} {contact watch 1 below -off hit -first -2; frame STAND 100}
    method watch_first_on {} {contact watch 1 below -on hit -first 8; frame STAND 100}
    method unwatch_past {} {contact unwatch 16; frame STAND 100}
    method carry_point {} {carry 256 BLADE_1; frame STAND 100}
    method carry_series {} {carry hand [expr {40000 | 1 << 16}]; frame STAND 100}
    method release_point {} {carry hand -1; release -1; frame STAND 100}
    method release_speed {} {release hand 32768 0; frame STAND 100}
    method release_least {} {release hand 0 -32769; frame STAND 100}
    method release_turned {} {flip; release hand -32768 0; frame STAND 100}
    method release_far {} {release hand 0 1e20; frame STAND 100}
    method shoot_point {} {shoot 256 WALKER; frame STAND 100}
    method shoot_kind {} {shoot hand 65535; frame STAND 100}
    method shoot_below {} {shoot hand -1; frame STAND 100}
    method shoot_speed {} {shoot hand WALKER -40000 0; frame STAND 100}
    method draw_point {} {pocket draw -1 WALKER; frame STAND 100}
    method draw_kind {} {pocket draw off 65535; frame STAND 100}
    method draw_below {} {pocket draw off -1; frame STAND 100}
    method stow_point {} {pocket stow 256; frame STAND 100}
    method picture_n {} {frame STAND 100 -n 0}
    method hidden_n {} {frame -1 100 -n 1}
    method series_first {} {frame [expr {40000 | 1 << 16}] 100}
    method series_last {} {frame [expr {32766 | 3 << 16}] 100 -n 0}
    method find_past {} {sense find 65535 100 found; frame STAND 100}
    method find_below {} {sense find -3 100 found; frame STAND 100}
    method where_past {} {sense where 70000 100 fits found; frame STAND 100}
    method its_outside {} {its image; frame STAND 100}
    method sends_itself {} {send hit; frame STAND 100}
    method uses {} {key use a; frame STAND 100}
    method found {d dx dy} {frame FALLEN 100}
    method fits {} {return 1}
}
