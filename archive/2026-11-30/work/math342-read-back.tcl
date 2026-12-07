connect
if {[regexp -all -line {^\s*[0-9]+\s+xc7z020\s} [jtag targets]] != 1} {error "Expected one board"}
targets -set -nocase -filter {name =~ "*Cortex-A9*#0"}
if {[mrd -value 0x11f9f8] != 0xe5813000} {error "Unexpected firmware"}
mrd -bin -file work/math342-last-back.bin 0x0013c31c 65280
puts "SUBJECT [mrd 0x0013c1e0 1]"
puts "LAYOUT [mrd 0x0013c03c 4]"
disconnect
exit 0
