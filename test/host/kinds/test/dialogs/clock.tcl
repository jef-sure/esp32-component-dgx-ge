# lines of a number: a param of the one saying it, its forms in the language of the pack (three in test.po), one without
enum role game

oo::class create clock {
    method start {} {
        say game "{volume} minute left" "{volume} minutes left" -ms 1000
        say game "Volume {volume}." -ms 1000
        say game "Sound {sound}, volume {volume}." -ms 1000
    }
}

cast game SETTINGS
