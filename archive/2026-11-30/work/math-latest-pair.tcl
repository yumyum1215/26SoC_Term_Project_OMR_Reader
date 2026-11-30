if {[catch {
    connect
    if {[regexp -all -line {^\s*[0-9]+\s+xc7z020\s} [jtag targets]] != 1} {error "Expected one board"}
    targets -set -nocase -filter {name =~ "*Cortex-A9*#0"}
    puts "Subject: [mrd 0x12c228]"
    puts "Layout and SD: [mrd 0x12c2a8 3]"
    mrd -bin -file work/math-latest-front.bin 0x16bf08 65280
    mrd -bin -file work/math-latest-back.bin 0x12c308 65280
    disconnect
} e]} {puts stderr $e; exit 1}
exit 0

