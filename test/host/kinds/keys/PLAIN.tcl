enum event go

oo::class create PLAIN {
    method stand {} {
        frame STAND 100
        hold
    }

    method went {} {
        frame LEAP 100
        hold
    }
}

on go stand went now
