enum role game guard kid

oo::class create faces {
    method start {} {
        style faced
        say guard "Hi."
        answer "Bye." Out
        choose kid
    }

    method Out {} {}
}

cast guard CARRIER -name "Guard" -face FACE
cast kid CARRIER -name "Kid"
