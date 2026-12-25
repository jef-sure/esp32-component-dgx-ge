# a show: a backdrop of FOUR, two actors who wave when the cues tell them (the second facing the other way), the end
enum event wave

oo::class create WAVE {
    method still {} {
        frame ONE 1000
        hold
    }

    method waving {} {
        frame FOUR 100
        frame EIGHT 100
    }
}

on wave still waving now
