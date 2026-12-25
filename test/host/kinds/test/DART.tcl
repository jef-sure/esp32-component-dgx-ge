# a kind of shot: its first script says what it is (a picture, a fall, its mask, what it does on meeting)
enum event hit

oo::class create DART {
    method fly {} {
        masks 2
        hit 2 -damage 3 -event hit 1
        accel 0 100
        frame EIGHT 1000
        hold
    }
}
