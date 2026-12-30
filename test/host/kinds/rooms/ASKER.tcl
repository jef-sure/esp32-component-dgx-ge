# asks of the cells of the map and changes them: each script writes what it has heard into its params
enum event cells beyond puts tells wrong keys
const GATE_TILE 3

oo::class create ASKER {
    variable a b c d e
    constructor {} {}

    method rest {} {
        hold
    }

    # the first cell of the room beside, of the room shown, and the ways from it
    method cells {} {
        set at [cell at [scene shown] 4 1]
        set a $at
        set b [cell tile $at]
        set c [cell mod $at]
        set d [scene beside [scene shown] right]
        set e [cell floor [cell at [scene shown] 0 2]]
        frame DOT 100
        hold
    }

    method beyond {} {
        set a [cell at [scene shown] -1 0]
        set b [cell tile -1]
        set c [cell mod 9999]
        set d [scene beside [scene shown] up]
        set e [cell floor -1]
        frame DOT 100
        hold
    }

    # heard at once
    method puts {} {
        set at [cell at 2 1 1]
        cell put $at $GATE_TILE 2
        set a [cell tile $at]
        set b [cell mod $at]
        frame DOT 100
        hold
    }

    # waits, and its rules of keys put a tile
    method waits {} {
        frame DOT 100
        hold
    }

    method buttons {} {
        if {[key fresh a]} {cell put [cell at 2 1 1] $GATE_TILE 1}
    }

    method wrong {} {
        set a [cell at 77 0 0]
        set b [scene beside 77 left]
        frame DOT 100
        hold
    }
}

on cells rest cells now
on beyond rest beyond now
on puts rest puts now
on wrong rest wrong now
on keys rest waits now
keys buttons waits
