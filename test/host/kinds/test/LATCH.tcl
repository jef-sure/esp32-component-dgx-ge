# lives of cells: a latch (its modifier: 0 shut .. 12 up) goes up a step of 4 every 100 ms when told to open, signals at
# the top, stays up as long as its own param stay says (a link may say), comes down and rests; broken, its tile is
# another and its modifier keeps its low bits with bit 7 set
enum event open break

oo::class create LATCH {
    variable mod tile stay ups
    constructor {} {
        set mod 0
        set tile 0
        set stay 300
        set ups 0
    }

    method rest {} {
        hold
    }

    method opening {} {
        tailcall my Up
    }

    method Up {} {
        frame 0 100
        set mod [expr {$mod + 4}]
        if {$mod < 12} {goto Up}
        signal 7
        incr ups 1
        tailcall my staying
    }

    method staying {} {
        tailcall my Wait
    }

    method Wait {} {
        frame 0 100
        set stay [expr {$stay - 100}]
        if {$stay > 0} {goto Wait}
        tailcall my closing
    }

    method closing {} {
        tailcall my Down
    }

    method Down {} {
        frame 0 100
        set mod [expr {$mod - 4}]
        if {$mod > 0} {goto Down}
        hold
    }

    method broken {} {
        set tile 0
        set mod [expr {($mod & 0x0F) | 0x80}]
        hold
    }
}

on open rest opening now
on break rest broken now
on break staying broken now
