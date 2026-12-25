# a show whose actors speak all the time, each step a signal, and when its cue tells one (signal 2)
enum event call

oo::class create CALLER {
    method calling {} {
        signal 1
        frame ONE 100
    }

    method called {} {
        signal 2
        frame FOUR 100
        goto calling
    }
}

on call calling called now
