# questions to the game: game.far 0, game.near 1
enum event hit stop jump landed fell drank_wine
enum game far near
const g 432
const steps {5 -7 300}  ;# constant numbers, read by index (0 outside)

oo::class create HERO {
    variable action hp power
    variable now
    constructor {} {
        set action 0
        set hp 3
        set power 120
    }

    method stand {} {
        set action 0
        frame ONE 100
    }

    method run {} {
        set action 1
        frame FOUR 50
        dx 2
        frame EIGHT 50 -at {1 -1}
        signal 7
        dx 2
        branch
        tailcall my Run_cycle
    }

    method Run_cycle {} {
        frame ONE 50
        dx 3
        sound 2
        goto Run_cycle
    }

    method strike {} {
        masks 1 2
        carry hand EIGHT  ;# what is in the hand
        frame ONE 100
        hit 2 -damage 4 -event hit 1 3  ;# the blade on a body or a shield
        hit 2 -recoil stop 2  ;# on a blade: this one stops
        frame FOUR 100
        masks 1
        carry hand none
        frame ONE 100
        hold
    }

    method fall {} {
        set action 2
        accel 0 200
        frame ONE 1000
        hold
    }

    method walker {} {
        velocity 40 0
        contact watch 1 below -on landed -off fell
        tailcall my Walking
    }

    method Walking {} {
        frame ONE 1000
        goto Walking
    }

    method edge_stand {} {
        velocity 0 0
        contact unwatch 1
        frame ONE 1000
        hold
    }

    method hurt {} {
        incr hp -5
        flip
        dx 4
        masks 0 3
        frame FOUR 100
        dx 5
        hold
    }

    method ease {} {
        path ease_x ease_y  ;# 80 points in half a second, starting and stopping smoothly
        frame ONE 1000
        hold
    }

    method hop {} {
        velocity 0 0
        contact watch 1 below -off fell
        frame ONE 50
        dx 120
        contact watch 1 below -off hit  ;# the same watch, another event: the floor lost by the hop is told with the new one
        frame ONE 50
        hold
    }

    method plunge {} {
        velocity 0 3000  ;# 3 points a ms: a step goes from over the slab to inside it, past its top row
        contact watch 1 below -within 1 -on landed
        tailcall my Plunging
    }

    method Plunging {} {
        frame ONE 1000
        goto Plunging
    }

    method walkwall {} {
        velocity 40 0
        contact watch 1 beside -within 1 -on hit  ;# a wall met at either side: hit, at the moment
        tailcall my Walkwall_on
    }

    method Walkwall_on {} {
        frame ONE 1000
        goto Walkwall_on
    }

    method arc {} {
        path arc_x arc_y  ;# a throw: forward, up, and down again
        frame ONE 1000
        velocity 10 [expr {$power / 2.0}]  ;# off the path, by numbers worked out now
        incr hp [expr {$power - 100}]
        frame FOUR 1000
        hold
    }

    method throw {} {
        carry hand EIGHT
        frame ONE 100
        release hand [expr {$power / 2.0}] -30  ;# 60 forward, 30 up
        frame FOUR 100
        release hand 5 5  ;# nothing held any more: nothing let go
        hold
    }

    method tipsy {} {
        set hp 3  ;# as it is: no change, nothing told
        set hp [expr {round($now + 10)}]  ;# the moment of the step, seconds of the clock, and 10 more: told
        tell holder drank_wine  ;# an event of the pack for whoever holds it
        frame ONE 100
        incr hp 0
        hold
    }

    method gunner {} {
        frame ONE 100
        shoot hand DART 50 -20  ;# a dart from the hand: 50 forward, 20 up
        frame FOUR 100
        hold
    }

    method glass {} {
        contact on landed  ;# a contact: the event, the matrix says what follows
        accel 0 $g
        tailcall my Glass_falling
    }

    method Glass_falling {} {
        frame ONE 300  ;# steps on the way: a contact is found between them too
        goto Glass_falling
    }

    method broken {} {
        velocity 0 0
        accel 0 0
        frame FOUR 1000
        hold
    }

    method drop {} {
        contact on
        accel 0 $g
        frame ONE 3000
        hold
    }

    # the nearest hero with 3 lives or more: how far, how far forward; its lives * 10
    method look {} {
        sense where HERO 100 look_fits look_found
        frame ONE 100
        flip  ;# facing the other way: forward is the other way too
        sense where HERO 100 look_fits look_found2
        frame ONE 100
        sense find HERO 10 look_found3  ;# nobody that near: -1
        frame ONE 100
        hold
    }

    # the nearest cell of grass grown 2 or more: how far, forward, its number
    method graze {} {
        sense where cell 30 graze_fits graze_found
        frame ONE 100
        hold
    }

    # steering: the target 30 forward, 40 down, 50 off
    method chase {} {
        set action 30
        set power 40
        steer seek 100 1000 $action $power  ;# 100 toward it at once: 60, 80
        frame ONE 100
        steer flee 100 20 $action $power  ;# away: the velocity changes by 20 only: 48, 64
        frame ONE 100
        steer arrive 100 1000 100 $action $power  ;# within 100 of it: as fast as it is far, 50: 30, 40
        frame ONE 100
        steer pursue 50 1000 100 0 0 25  ;# 100 ahead going down 25 a second: reached in 2 s, where it will be: 100, 50
        frame ONE 100
        set action 90
        set action [steer wander 10 1000 0 $action]  ;# the angle 90 (down), no spread: 0, 10
        frame ONE 100
        hold
    }

    # a calf where it stands, given lives of half its power and one more, and action 7
    method breed {} {
        appear HERO hit 5 6 -with [list hp [expr {round($power / 2.0 + 1)}] action 7]
        frame ONE 100
        hold
    }

    # worked out by the runtime: hp and power are params
    method bitwork {} {
        set action [expr {($hp ^ (1 << 3)) + bits($power) + (($power >>> 3) & 0xf)}]  ;# 3 ^ 8 = 11, 120 has 4 ones, (120 >> 3) & 15 = 15
        set power [expr {($hp - 2 >= 0 && $hp - 2 <= 2 ? [lindex $steps [expr {$hp - 2}]] : 0) + ($hp - 4 >= 0 && $hp - 4 <= 2 ? [lindex $steps [expr {$hp - 4}]] : 0) + ($hp + 5 >= 0 && $hp + 5 <= 2 ? [lindex $steps [expr {$hp + 5}]] : 0)}]  ;# steps[1] -7, steps[-1] 0, steps[8] 0
        set hp [expr {$action - 30 >= 0 && $action - 30 <= 2 ? [lindex $steps [expr {$action - 30}]] : 0}]  ;# steps[0]
        frame ONE 100
        hold
    }

    # the game's answers, by number; the dice cast only on the way taken
    method ask {} {
        if {[game near] > 2} {goto Asked}
        set power [rnd 1000]
        tailcall my Asked
    }

    method Asked {} {
        set action [expr {round([game far] * 2)}]
        hold
    }

    # and, or, ?: lazy: the dice cast only for the part worked out
    method lazy {} {
        set action [expr {[game near] > 2 && [rnd 1000] >= 0}]
        set hp [expr {[game near] > 2 || [rnd 1000] >= 0}]
        set power [expr {[game near] > 2 ? 7 : [rnd 1000]}]
        hold
    }

    # each asks of itself; between, a signal: the game may tell another meanwhile
    method whoami {} {
        set action [expr {round([game near])}]
        signal 9
        set hp [expr {round([game near])}]
        hold
    }

    # told from inside another's signal, it asks of itself too
    method told {} {
        set power [expr {round([game near])}]
        hold
    }

    # the pad of the game's input: the sticks -1..1, a trigger 0..1
    method stick {} {
        set action [expr {round([key axis lx] * 100)}]
        set hp [expr {round([key axis ly] * 100)}]
        set power [expr {round([key axis rt] * 100)}]
        hold
    }

    # a moment kept in a param and waited for, hours into the clock (32 bits)
    method sober {} {
        set hp [expr {round($now + 10)}]
        tailcall my Sober_wait
    }

    method Sober_wait {} {
        frame ONE 1000
        if {$now < $hp} {goto Sober_wait}
        set action 7
        hold
    }

    method ease_x {t} {expr {smoothstep($t / 0.5) * 80}}
    method ease_y {t} {expr {0}}

    method arc_x {t} {expr {40 * $t}}
    method arc_y {t} {expr {-$power * $t + $g * $t * $t / 2}}

    method look_fits {} {expr {[its hp] >= 3}}

    method look_found {found dx dy} {
        set action $found
        set power $dx
        if {$found >= 0} {
            set hp [expr {[its hp] * 10}]
        }
    }

    method look_found2 {found dx dy} {
        set action $found
        set power $dx
    }

    method look_found3 {found dx dy} {
        set action $found
    }

    method graze_fits {} {expr {[its mod] >= 2}}

    method graze_found {found dx dy} {
        set action $found
        set power $dx
        if {$found >= 0} {
            set hp [its cell]
        }
    }
}

group alive stand run fall hop walkwall
on hit alive hurt now
on stop run stand branch
on jump stand run end
on hit hurt fall now
on landed glass broken now
on fell walker fall now
on landed walker edge_stand now
on landed plunge edge_stand now
on jump whoami told now
