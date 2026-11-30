if {[catch {
    connect
    if {[regexp -all -line {^\s*[0-9]+\s+xc7z020\s} [jtag targets]] != 1} {error "Expected one board"}
    targets -set -nocase -filter {name =~ "*Cortex-A9*#0"}
    stop
    rst -processor
    dow work/review332-replay.elf
    dow -data work/review331-front.bin 0xb00000
    dow -data work/grade33-front.bin 0xb40000
    dow -data work/math-front-retest.bin 0xb80000
    dow -data work/review332-random.bin 0xbc0000
    dow -data work/review332-double.bin 0xc00000
    dow -data work/review332-empty.bin 0xc40000
    mwr 0xa00400 0
    con
    set done 0
    for {set i 0} {$i<60} {incr i} {
        after 450
        if {[mrd -value 0xa00400] == 0x4f4d5258} {set done 1; break}
    }
    if {!$done} {error "Replay timeout"}
    mrd -bin -file work/review332-replay-result.bin 0xa00000 256
    disconnect
} problem]} {puts stderr $problem; exit 1}
exit 0
