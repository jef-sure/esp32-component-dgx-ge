# a board that falls a row every 100 ms, through the rooms, till a floor stops it; a plank on its way goes down with it
enum event open crumble falls
const FLOOR_TILE 2
const PLANK_TILE 10
const ROWS 3
const HEIGHT 24
const LIMIT 60

oo::class create BOARD {
    variable x y col row room at
    constructor {} {
        set col 0
        set row 0
        set room 0
        set at -5
    }

    method rest {} {
        frame SLAB 100
        goto Passes
    }

    method Passes {} {
        dy 8
        incr row
        if {[scene here] >= 0 && $row >= $ROWS} {
            scene enter [scene beside [scene here] down] 0 [expr {-$HEIGHT}]
            set row 0
        }
        set room [scene here]
        if {$room < 0} {
            if {$y > $LIMIT} vanish
            goto rest
        }
        set at [cell at $room $col $row]
        if {[cell tile $at] == $PLANK_TILE} {
            cell put $at 0
            if {$row < $ROWS - 1} {
                appear BOARD falls $x [expr {$y + 8}] -left -with [list col $col row [expr {$row + 1}]]
            } else {
                appear BOARD falls $x [expr {$y + 8 - $HEIGHT}] -with [list col $col row 0] -in [scene beside $room down]
            }
        } elseif {[cell tile $at] != 0} {
            sound 0
            cell put $at $FLOOR_TILE
            vanish
            hold
        }
        goto rest
    }
}
