# a choice gone back to with other answers as many (a knife taken, then given back): shown anew; a long answer, in two
# lines of the style talk
enum role game guard kid

oo::class create swap {
    method start {} {
        style talk
        answer "Leave." Out
        if {[role count kid KNIFE] == 0} {answer "Take the knife." Take}
        if {[role count kid KNIFE] > 0} {answer "Give back the knife you took from the guard a moment ago." Back}
        answer "Wait." start
        choose kid
    }

    method Take {} {
        role give guard KNIFE 1 kid
        goto start
    }

    method Back {} {
        role give kid KNIFE 1 guard
        goto start
    }

    method Out {} {}
}

cast guard CARRIER -name "Guard"
cast kid CARRIER -name "Kid"
