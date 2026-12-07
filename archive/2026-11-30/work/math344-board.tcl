set status [catch {
    connect
    if {[regexp -all -line {^\s*[0-9]+\s+xc7z020\s} [jtag targets]]!=1} {error "Expected one board"}
    targets -set -nocase -filter {name =~ "*Cortex-A9*#0"}
    if {[mrd -value 0x13361c]!=0x342e3376} {error "Unexpected running 3.4.3 firmware"}
    stop
    set pass [expr {![catch {
        rst -processor
        dow work/math344-board-test.elf
        dow -data work/math343-last-front.bin 0xb00000
        dow -data work/math344-live-double.bin 0xb40000
        dow -data work/math344-live-blank.bin 0xb80000
        dow -data work/math343-last-answers.bin 0xc00000
        mwr 0xa00400 0
        con
        set ready 0
        for {set i 0} {$i<50} {incr i} {
            after 350
            if {[mrd -value 0xa00400]==0x3434524f} {set ready 1; break}
        }
        if {!$ready} {error "Timeout"}
        mrd -bin -file work/math344-board-report.bin 0xa00000 128
        set f [open work/math344-board-report.bin rb]
        set msg [lindex [split [read $f] \x00] 0]
        close $f
        puts $msg
        foreach msgpart {"FRAME 0 Q9=1 Q10=5 OBJ=48 WR=16 TOTAL=64 MULTI=0 REVIEW=0" "FRAME 1 Q9=-2 Q10=5 OBJ=44 WR=16 TOTAL=60 MULTI=100 REVIEW=100" "FRAME 2 Q9=1 Q10=-1 OBJ=44 WR=16 TOTAL=60 MULTI=0 REVIEW=0"} {
            if {[string first $msgpart $msg]<0} {error "OCR replay mismatch: $msgpart"}
        }
    } why]}]
    catch {stop}
    rst -processor
    set release [expr {$pass ? "release344" : "release343"}]
    dow [file normalize work/$release/hardware/OMR_state_change_app.elf]
    con
    puts "NORMAL FIRMWARE STARTED $release"
    if {!$pass} {error $why}
} problem]
catch {disconnect}
if {$status} {puts stderr $problem;exit 1}
exit 0
