# a chest that is searched, and what is gone after a while
enum event picked

oo::class create CHESTNUT {
    method closed {} {
        world keep
        masks 1
        frame ONE 1000
        hold
    }

    method open {} {
        world keep
        frame ONE 1000
        hold
    }

    method dust {} {
        frame EIGHT 200
        vanish
        frame EIGHT 1000
        hold
    }
}

take picked search
on picked closed open now
