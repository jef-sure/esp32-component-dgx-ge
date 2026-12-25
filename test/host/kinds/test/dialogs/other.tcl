enum role game

oo::class create other {
    method start {} {
        say game "Thanks." -ms 2000  ;# information: on by itself
        say game "Long news." -ms 1000 -important  ;# important: its time runs once it is seen whole
        answer "Again." start
        silence 3000 Late
        choose game  ;# no answer: late
    }

    method Late {} {
        say game "Too late."
    }
}
