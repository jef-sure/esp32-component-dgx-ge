enum event bumped

oo::class create WALKER {
    method go {} {
        masks 1
        velocity 50 0
        contact watch 1 front -on bumped
        tailcall my Going
    }

    method Going {} {
        frame SHEEPP 1000
        goto Going
    }

    method turn {} {
        flip
        goto go
    }
}

on bumped go turn now
