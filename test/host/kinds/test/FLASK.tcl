enum event picked drink

oo::class create FLASK {
    method lying {} {
        frame EIGHT 1000
        hold
    }

    method held {} {
        frame EIGHT 1000
        hold
    }
}

take picked hand hand -event drink
on picked lying held now
