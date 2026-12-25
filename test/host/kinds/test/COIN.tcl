# things taken, as their kinds say (take on): coins into pockets, as many of a stack as go, a talk said (the dialog
# tale, added before); a sabre into pockets and drawn into the hand; a flask held in the hand, the taker told to drink;
# a crate searched; venom not to be taken (no take). One who takes: pockets of 3 places, glad when it gets, drinking
enum event picked got

oo::class create COIN {
    method lying {} {
        world keep
        frame EIGHT 1000
        hold
    }
}

stack 5
take picked pockets -event got -talk TALE
