# Uses the exact production ELF. A BTN3 event is delivered at the normal
# take_buttons exit; the read-only summary opens the real SD records.
proc regval {name} {
    set msg [rrd $name]
    if {![regexp -nocase {:\s*(?:0x)?([0-9a-f]+)} $msg match hex]} {error "Cannot read $name: $msg"}
    scan $hex %x value
    return $value
}
set breaks {}
set failed [catch {
    connect
    if {[regexp -all -line {^\s*[0-9]+\s+xc7z020\s} [jtag targets]]!=1} {error "Expected one board"}
    targets -set -nocase -filter {name =~ "*Cortex-A9*#0"}
    loadhw -hw [file normalize work/release342/hardware/omr_with_accel.hdf]
    # Match instruction words from this ELF before any event injection.
    if {[mrd -value 0x11fab0] != 0xe58a31ac || [mrd -value 0x11f9f8] != 0xe5813000} {error "Unexpected firmware"}
    stop
    set event [bpadd -addr 0x11fab0 -type hw]
    lappend breaks $event
    con -block -timeout 5
    if {[regval pc]!=0x11fab0 || [regval r11]!=0 || [regval r6]!=0} {error "Board not idle or another button is pending"}
    set initial_page [expr {[mrd -value 0x41220008] & 1}]
    rwr r6 4
    bpremove $event
    set breaks {}
    set timer [bpadd -addr 0x11f9f8 -type hw]
    lappend breaks $timer
    set started 0
    for {set expected 10} {$expected>=1} {incr expected -1} {
        con -block -timeout 4
        if {[regval pc]!=0x11f9f8} {error "Countdown interrupted"}
        set cmd [regval r3]
        if {(($cmd>>24)&7)!=6 || !(($cmd>>28)&1) || (($cmd>>20)&15)!=$expected} {
            error [format "Unexpected summary command %08x (wanted %d)" $cmd $expected]
        }
        set displayed [expr {[mrd -value 0x41220008] & 1}]
        if {$displayed!=(($cmd>>29)&1) || $displayed==$initial_page} {error "TFT did not acknowledge the new page"}
        if {!$started} {puts "TFT DISPLAY PAGE $initial_page -> $displayed"; set started [clock milliseconds]}
        puts [format "SUMMARY TIMER %2d  COMMAND=%08x" $expected $cmd]
    }
    bpremove $timer
    set breaks {}
    con
    after 1280
    stop
    set event [bpadd -addr 0x11fab0 -type hw]
    lappend breaks $event
    con -block -timeout 5
    if {[regval pc]!=0x11fab0 || [regval r11]!=0} {error "Summary did not return to idle"}
    puts "SUMMARY RETURNED TO FRONT IDLE; elapsed [expr {[clock milliseconds]-$started}] ms"
} problem]
foreach b $breaks {catch {bpremove $b}}
catch {con}
catch {disconnect}
if {$failed} {puts stderr $problem; exit 1}
exit 0
