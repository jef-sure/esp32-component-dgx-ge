enum event activate

oo::class create SWITCH {
    variable value least most step
    constructor {} {
        set value 0
        set least 0
        set most 1
        set step 1
    }

    method rest {} {
        frame [expr {$ONE + $value}] 1000
        hold
    }

    method flip {} {
        set value [expr {1 - $value}]
        goto rest
    }
}

on activate rest flip now
