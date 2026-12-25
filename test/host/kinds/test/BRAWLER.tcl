# two that bite each other (dgx_ge_collisions_hits): the jaws of one on the body of the other, damage, an event to it, a
# recoil to itself; each tells the game what it got (signal 1 struck, 2 bounced)
enum event struck bounced

oo::class create BRAWLER {
    variable hp
    constructor {} {
        set hp 10
    }

    method stand {} {
        masks 1 2
        hit 2 -damage 3 -event struck -recoil bounced 1
        frame WOLFP 1000
    }

    method hurt {} {
        signal 1
        goto stand
    }

    method back {} {
        signal 2
        goto stand
    }
}

on struck stand hurt now
on bounced stand back now
