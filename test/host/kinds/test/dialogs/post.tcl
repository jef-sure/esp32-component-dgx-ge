enum role game guard kid hero
enum event hit

oo::class create post {
    method start {} {
        style talk
        goto Start_
    }

    method Start_ {} {
        say guard "Halt! Who goes there?"
        say guard "Read this." -important  ;# important
        answer "A friend." Friend
        if {[role count kid KNIFE] > 0} {answer "Have a knife." Gift}
        if {[role count kid KNIFE] > 5} {answer "Nobody." Nobody}
        choose kid
    }

    method Friend {} {
        style alert
        say game "You may pass."
    }

    method Gift {} {
        role give kid KNIFE 2 guard
        role tell hero hit
        say guard "Thanks."
        goto Start_
    }

    method Nobody {} {}
}

cast guard CARRIER -name "Guard"
cast kid CARRIER -name "Kid"
cast hero HERO
