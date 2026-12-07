if {[catch {
    connect
    if {[regexp -all -line {^\s*[0-9]+\s+xc7z020\s} [jtag targets]] != 1} {error "Expected one board"}
    targets -set -nocase -filter {name =~ "*Cortex-A9*#0"}
    stop
    rst -processor
    dow work/replay33.elf
    dow -data work/v322-repeated-number-front.bin 0x800000
    dow -data work/v323-92-back.bin 0xb00000
    dow -data work/v321-real-back.bin 0xb40000
    dow -data work/v324-back.bin 0xb80000
    dow -data work/back33-pair0.bin 0xbc0000
    dow -data work/back33-pair1.bin 0xc00000
    mwr 0xa00400 0
    con
    set done 0
    for {set i 0} {$i<60} {incr i} {
        after 450
        if {[mrd -value 0xa00400] == 0x4f4d5258} {set done 1; break}
    }
    if {!$done} {error "Replay timeout"}
    mrd -bin -file work/replay33-result.bin 0xa00000 256
    disconnect
} problem]} {puts stderr $problem; exit 1}
exit 0
