# a thing that is gone with the floor it lies on
enum event unfloored

oo::class create SHARD {
    method lying {} {
        frame DOT 1000
        hold
    }

    method gone {} {
        vanish
        hold
    }
}

on unfloored lying gone now
