# a kind of the test: two methods, a frame each
oo::class create HOP {
    method stand {} {frame 1 100}
    method leap {} {frame 2 100}
}

# a kind that steps: two frames and two moves a round, a turn with no frame, an error after a frame
oo::class create STEP {
    method walk {} {frame 1 100; dx 2; frame 2 100; dx 2}
    method turn {} {flip}
    method bad {} {frame 1 100; dx [expr {1/0}]}
}
