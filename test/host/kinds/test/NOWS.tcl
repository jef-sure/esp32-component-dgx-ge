# events at once from its own say (test_now.c): the game answers signal 1 of s0 with as many as the test asks, each
# taken in the script the one before led to; every script says its sound as it begins, so the way gone is heard
enum event next eat halt rest sleep late spin

oo::class create NOWS {
    method s0 {} {
        signal 1
        sound 90  ;# the rest of the step: not made once an event at once came
        frame ONE 100
        branch
        frame FOUR 100
        hold
    }

    method s1 {} {
        sound 1
        sound 11  ;# all of s1 before its frame is made, then the next event in turn
        frame ONE 100
        branch
        frame FOUR 100
        hold
    }

    method s2 {} {
        sound 2
        frame ONE 100
        hold
    }

    method s3 {} {
        sound 3
        frame ONE 100
        hold
    }

    method s4 {} {
        sound 4
        frame ONE 100
        hold
    }

    method s5 {} {
        sound 5
        frame ONE 100
        hold
    }

    # eat means something in s1 only
    method ate {} {
        sound 20
        frame EIGHT 100
        hold
    }

    method h1 {} {
        sound 31
        frame EIGHT 100
        hold
    }

    method h2 {} {
        sound 32
        frame EIGHT 100
        hold
    }

    # holds at once, no frame: late waits for its end
    method holder {} {
        sound 40
        hold
    }

    method after {} {
        sound 41
        frame ONE 100
        hold
    }

    # never a frame: it stops where it is, the events still waiting passed by
    method spinning {} {
        goto spinning
    }
}

on next s0 s1 now
on next s1 s2 now
on next s2 s3 now
on next s3 s4 now
on next s4 s5 now
on eat s1 ate now
on halt s0 h1 branch
on rest s0 h2 branch
on halt s1 h1 branch
on sleep s0 holder now
on late holder after end
on spin s0 spinning now
on next spinning s1 now
