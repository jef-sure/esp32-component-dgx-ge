enum event born

oo::class create MOTHER {
    variable gene
    variable x y
    constructor {} {
        set gene 7
    }

    method bear {} {
        frame SHEEPP 500
        appear SHEEP born [expr {$x + 10}] $y -left -with [list gene [expr {$gene * 2}]]
        appear SHEEP born [expr {$x - 10}] $y -with [list gene [expr {$gene * 3}]]
        frame SHEEPP 1000
        hold
    }
}
