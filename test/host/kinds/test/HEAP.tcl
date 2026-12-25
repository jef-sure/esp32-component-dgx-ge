# a heap: one picture for what lies in it (its box)
oo::class create HEAP {
    method lying {} {
        world keep
        masks 1
        frame FOUR 1000
        hold
    }
}
