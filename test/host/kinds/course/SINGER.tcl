# an actor of a show
enum event sings

oo::class create SINGER {
    method waits {} {
        frame DOT 100
        hold
    }
    method song {} {
        sound 0
        signal 3
        frame DOT 100
        hold
    }
}

on sings waits song now
