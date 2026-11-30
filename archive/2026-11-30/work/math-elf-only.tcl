if {[catch {
    connect
    if {[regexp -all -line {^\s*[0-9]+\s+xc7z020\s} [jtag targets]] != 1} {error "Expected one board"}
    targets -set -nocase -filter {name =~ "*Cortex-A9*#0"}
    stop
    rst -processor
    dow outputs/OMR-six/hardware/OMR_state_change_app.elf
    con
    disconnect
} problem]} {puts stderr $problem; exit 1}
exit 0
