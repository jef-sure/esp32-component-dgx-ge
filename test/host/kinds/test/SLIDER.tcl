enum event more less

oo::class create SLIDER {
    variable value least most step
    constructor {} {
        set value 0
        set least 0
        set most 3
        set step 1
    }

    method rest {} {
        frame [expr {$ONE + min($value, 2)}] 1000
        hold
    }

    method up {} {
        set value [expr {min($value + 1, 3)}]
        goto rest
    }

    method down {} {
        set value [expr {max($value - 1, 0)}]
        goto rest
    }
}

on more rest up now
on less rest down now
