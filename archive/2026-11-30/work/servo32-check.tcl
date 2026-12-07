# One round trip through the ordinary servo GPIO. Always restore the home position.
proc pulse_us {} {
    set line [mrd 0x41220008]
    if {[scan [lindex [split $line ":"] 1] %x value] != 1} {error "Cannot read PWM monitor"}
    return [expr {(($value >> 21) & 0x7ff)*2}]
}
if {[catch {
    connect
    if {[regexp -all -line {^\s*[0-9]+\s+xc7z020\s} [jtag targets]]!=1} {error "Expected one board"}
    targets -set -nocase -filter {name =~ "*Cortex-A9*#0"}
    loadhw -hw [file normalize outputs/OMR-six-3.2/hardware/omr_with_accel.hdf]
    set initial [pulse_us]
    puts "HOME BEFORE: $initial us"
    if {$initial!=544} {error "Servo is not currently at the idle command"}
    set status [catch {
        mwr 0x41210000 2400
        after 1400
        set back [pulse_us]
        puts "BACK: $back us"
        if {$back!=2400} {error "Back pulse mismatch"}
        after 1500
    } result]
    mwr 0x41210000 544
    after 800
    set home [pulse_us]
    puts "HOME AFTER: $home us"
    if {$status} {error $result}
    if {$home!=544} {error "Home pulse mismatch"}
    disconnect
} problem]} {puts stderr $problem; exit 1}
exit 0
