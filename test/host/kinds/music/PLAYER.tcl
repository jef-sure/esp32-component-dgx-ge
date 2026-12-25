# the script names its music before the music has notes: the number is the name's, the notes come after
oo::class create PLAYER {
    method go {} {
        music play theme
        tailcall my Waiting
    }

    method Waiting {} {
        frame DOT 10
        if {[music playing] >= 0} {goto Waiting}
        signal 1
        music stop
        hold
    }

    method quiet {} {
        music stop
        hold
    }

    method change {} {
        music play noise -fade 100
        hold
    }

    method dim {} {
        music volume 50 -fade 100
        hold
    }
}
