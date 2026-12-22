# A kind that hits as BITER of tcl_hop.tcl does, of a file of its own, which numbers its events in another order.
enum event hit poke stop
oo::class create BITTEN {
    variable picture hp
    method stand {} {masks 1 2; hit 2 -damage 2 -event poke -recoil hit 1; frame $picture 1000}
    method stopped {} {frame $picture 1000}
    method struck {} {frame $picture 1000}
    method poked {} {frame $picture 1000}
}
