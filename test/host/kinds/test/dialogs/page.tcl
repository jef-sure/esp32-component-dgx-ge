# a page of settings: a switch (its picture by its value) and a slider 0..3 (more, less) of variables of the game, the
# switch twice
enum role game

oo::class create page {
    method start {} {
        setting "Sound" SWITCH sound
        if {$::game(volume) > 2} {answer "Loud" Loud}  ;# shown before the slider that shows it
        setting "Volume" SLIDER volume
        setting "Quiet" SWITCH sound
        answer "Back" Back
        choose game
    }

    method Loud {} {
        say game "Loud."
    }

    method Back {} {}
}
