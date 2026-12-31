# one that falls through the rooms
enum event falls

oo::class create PLATE {
    method falls {} {
        signal 7
        while {1} {frame none 1000}
    }
}
