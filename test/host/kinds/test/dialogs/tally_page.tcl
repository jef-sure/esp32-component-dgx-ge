enum role game

oo::class create tally_page {
    method start {} {
        setting "Light" SLIDER light
        if {$::game(score) >= 30} {answer "Rich" Rich}
        answer "Back" Back
        choose game
    }

    method Rich {} {
        say game "{game_var.score} of {game_var.light}" -ms 1000
        goto Back
    }

    method Back {} {}
}
