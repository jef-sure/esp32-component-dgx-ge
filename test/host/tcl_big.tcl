# a class with more variables than an actor holds: compiled against an owner of more, it is not loaded by the actor's own
oo::class create BIG {
    variable v1 v2 v3 v4 v5 v6 v7 v8 v9 v10
    method run {} {set v10 1; frame 1 100}
}
