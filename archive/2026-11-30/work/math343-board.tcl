set status [catch {
    connect
    if {[regexp -all -line {^\s*[0-9]+\s+xc7z020\s} [jtag targets]]!=1} {error "Expected one board"}
    targets -set -nocase -filter {name =~ "*Cortex-A9*#0"}
    if {[mrd -value 0x11f9f8]!=0xe5813000} {error "Unexpected running 3.4.2 firmware"}
    stop
    set pass [expr {![catch {
        rst -processor
        dow work/math343-board-test.elf
        dow -data work/math342-last-back.bin 0xb00000
        dow -data work/math343-shifted.bin 0xb40000
        dow -data work/v324-back.bin 0xb80000
        mwr 0xa00400 0
        con
        set ready 0
        for {set i 0} {$i<50} {incr i} {
            after 350
            if {[mrd -value 0xa00400]==0x34334f4b} {set ready 1; break}
        }
        if {!$ready} {error "Timeout"}
        mrd -bin -file work/math343-board-report.bin 0xa00000 128
        set f [open work/math343-board-report.bin rb]
        set msg [lindex [split [read $f] \x00] 0]
        close $f
        puts $msg
        foreach msgpart {"MODEL AND MATH KEY 1" "FRAME 0 FORM 1: 17 105 707 12 15" "FRAME 1 FORM 1: 17 105 707 12 15" "FRAME 2 FORM 1: 17 101 707 42 8" "CONSENSUS 0"} {
            if {[string first $msgpart $msg]<0} {error "OCR replay mismatch: $msgpart"}
        }
    } why]}]
    catch {stop}
    rst -processor
    set release [expr {$pass ? "release343" : "release342"}]
    dow [file normalize work/$release/hardware/OMR_state_change_app.elf]
    con
    puts "NORMAL FIRMWARE STARTED $release"
    if {!$pass} {error $why}
} problem]
catch {disconnect}
if {$status} {puts stderr $problem;exit 1}
exit 0
