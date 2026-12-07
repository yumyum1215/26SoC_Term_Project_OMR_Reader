if {[catch {
    connect
    if {[regexp -all -line {^\s*[0-9]+\s+xc7z020\s} [jtag targets]] != 1} {error "Expected one board"}
    targets -set -nocase -filter {name =~ "*Cortex-A9*#0"}
    loadhw -hw [file normalize work/bsp32-import/omr_with_accel.hdf]
    set line [mrd 0x41220008]
    if {[scan [lindex [split $line ":"] 1] %x value] != 1} {error "Invalid video status"}
    puts [format "Camera=%d Aligned=%d Held=%d Servo=%d us" [expr {($value>>17)&1}] [expr {($value>>19)&1}] [expr {($value>>16)&1}] [expr {(($value>>21)&0x7ff)*2}]]
    disconnect
} problem]} {puts stderr $problem; exit 1}
exit 0
