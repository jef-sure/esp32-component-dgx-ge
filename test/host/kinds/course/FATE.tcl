# what becomes of the hero, begun with every map; its timers are the game's
enum event stop go_on tells_level died bomb

oo::class create FATE {
    variable begun placed bombs
    constructor {} {
        set begun 0
        set placed 0
        set bombs 0
    }
    # its first step is when the hero is there
    method arrived {} {
        incr begun
        set placed $::game(placed)
        goto lives
    }
    method lives {} {
        hold
    }
    method stops {} {
        timer hold clock
        goto lives
    }
    method goes {} {
        timer go clock
        goto lives
    }
    method ends {} {
        send died -to level
        goto lives
    }
    method booms {} {
        incr bombs
        goto lives
    }
}

on stop lives stops now
on go_on lives goes now
on tells_level lives ends now
on bomb lives booms now
