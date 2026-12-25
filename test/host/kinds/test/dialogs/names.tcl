enum role game

oo::class create names {
    method start {} {
        field "Name" name
        field "Motto" motto
        answer "Back" Back
        silence 5000 Back
        choose game
    }

    method Back {} {}
}
