if {[catch {
    connect
    if {[regexp -all -line {^\s*[0-9]+\s+xc7z020\s} [jtag targets]] != 1} {error "Expected one board"}
    targets -set -nocase -filter {name =~ "*Cortex-A9*#0"}
    mrd -bin -file work/review331-front.bin 0x177f1c 65280
    puts "LAYOUT [mrd 0x1382bc 2]"
    puts "EXAM [mrd 0x138080 4]"
    puts "SUBJECT [mrd 0x13822c]"
    mrd -bin -file work/review331-answers.bin 0x138180 20
    disconnect
} problem]} {puts stderr $problem; exit 1}
exit 0
