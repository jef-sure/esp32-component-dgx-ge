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

# a kind of transitions: rules taken at the end of a method and at a branch point, events at once from its own signal
# and from another's, a hold, a goto to a label that keeps the script
oo::class create GO {
    method walk {} {frame 1 100; dx 2; frame 2 100; dx 2}
    method stand {} {frame 9 1000}
    method stride {} {frame 1 80; dx 4; frame 2 80; branch; dx 4; frame 3 80}
    method hop {} {signal 1; dx 5; frame 1 100}
    method fall {} {frame 3 100}
    method shout {} {signal 2; frame 1 100}
    method rest {} {frame 5 100}
    method stay {} {frame 4 100; hold}
    method loop {} {frame 1 100; goto round}
    method round {} {dx 1; frame 2 100; goto round}
    unexport round
}

# a kind of frames out of range: a time below 1 ms and above 65535, a picture below -1 and above 32767, moves of more
# than -128..127
oo::class create CLAMP {
    method quick {} {frame 70000 0; frame -5 70000}
    method far {} {frame 1 100; dx 200}
    method deep {} {frame 1 100; dy -129}
}
