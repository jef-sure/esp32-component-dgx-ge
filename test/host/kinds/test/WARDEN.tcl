# the world of a map acted on by a script (rules, mostly): a cell told an event with a value, a button pressed, a cell
# cleared; the game does them
enum event loose fell

oo::class create WARDEN {
    variable n
    variable x y
    constructor {} {
        set n 3
    }

    method rest {} {
        hold
    }

    method act {} {
        cell tell [expr {31 + $n}] loose [expr {$n * 2}]
        cell press 7
        cell clear [expr {40 + 1}]
        goto rest
    }

    # where it is: on past the line, it calls one of the HERO kind and is gone
    method walk {} {
        frame 0 100
        dx 10
        if {$x < 120} {goto walk}
        appear HERO loose [expr {$x + 5}] $y -left
        vanish
        hold
    }

    # standing needs a floor: begun with nothing within 8 points below, it falls at once
    method stand {} {
        frame 0 100
        contact watch 1 below -within 1 -off fell -first 8
        frame 0 1000
        hold
    }
}

on loose rest act now
on fell stand rest now
