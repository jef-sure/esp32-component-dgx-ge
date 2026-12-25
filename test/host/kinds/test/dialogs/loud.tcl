# a control that shows another answer for one, as many (too loud, fine); answers longer together than 511 bytes (once
# the most a choice was laid in): all of them
enum role game

oo::class create loud {
    method start {} {
        setting "Volume" SLIDER volume
        if {$::game(volume) > 2} {answer "Too loud." Out}
        if {$::game(volume) <= 2} {answer "Fine." Out}
        choose game
    }

    method Out {} {}
}
