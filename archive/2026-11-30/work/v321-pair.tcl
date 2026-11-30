if {[catch {
    connect
    if {[regexp -all -line {^\s*[0-9]+\s+xc7z020\s} [jtag targets]] != 1} {error "Expected one board"}
    targets -set -nocase -filter {name =~ "*Cortex-A9*#0"}
    mrd -bin -file work/v321-number-front.bin 0x16bf1c 65280
    mrd -bin -file work/v321-real-back.bin 0x12c31c 65280
    puts "LAYOUT [mrd 0x12c2a8 2]"
    disconnect
} problem]} {puts stderr $problem; exit 1}
exit 0
