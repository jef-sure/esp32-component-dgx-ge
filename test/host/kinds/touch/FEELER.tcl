# feels what is solid about the masks of its picture: the test writes what to ask into its params, and reads the answers there
enum event asks plain named edges late bared stands
const SIDE 4

oo::class create FEELER {
    variable m within ahead down s i q r
    constructor {} {}

    method rest {} {
        frame BOX 1000
        hold
    }

    # how many touches, into m; and of the one numbered i what q is the number of, into r
    method look {} {
        set m [touch look $m -within $within -dx $ahead -dy $down $s]
        set r -1
        if {$i < $m} {
            if {$q != $SIDE} {
                set r [touch get $i [lindex {column row cell tile side left right top bottom solid_left solid_right solid_top solid_bottom} $q]]
            } else {
                set side [touch get $i side]
                if {$side eq "inside"} {set r 1}
                if {$side eq "below"} {set r 2}
                if {$side eq "above"} {set r 4}
                if {$side eq "left"} {set r 8}
                if {$side eq "right"} {set r 16}
            }
        }
        goto rest
    }

    # with no options, in words
    method plain {} {
        set m [touch look FEET below]
        set within [touch look BODY]
        set ahead [touch look BODY above left right]
        set down [touch look BODY -within 9 front]
        goto rest
    }

    method named {} {
        touch look FEET below
        set m [touch get 0 column]
        set within [touch get 0 row]
        set ahead [touch get 0 cell]
        set down [touch get 0 tile]
        set s [touch get 0 left]
        set i [touch get 0 solid_right]
        goto rest
    }

    # where the mask m itself is
    method edges {} {
        set within [touch mask $m left]
        set ahead [touch mask $m right]
        set down [touch mask $m top]
        set s [touch mask $m bottom]
        goto rest
    }

    # of a touch looked for before, by this one or by another
    method late {} {
        set r [touch get $i tile]
        goto rest
    }

    # of a picture with no masks
    method bared {} {
        frame BARE 1000
        hold
    }

    # its picture beside the point it stands at
    method stands {} {
        frame BOX 1000 -at {3 -1}
        hold
    }
}

group stood rest bared stands

on asks stood look now
on plain stood plain now
on named stood named now
on edges stood edges now
on late stood late now
on bared stood bared now
on stands stood stands now
