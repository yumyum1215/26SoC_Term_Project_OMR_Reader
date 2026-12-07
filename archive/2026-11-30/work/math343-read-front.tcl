connect
if {[regexp -all -line {^\s*[0-9]+\s+xc7z020\s} [jtag targets]] != 1} {error "Expected one board"}
targets -set -nocase -filter {name =~ "*Cortex-A9*#0"}
puts "SUBJECT [mrd 0x0013c1e0 1]"
mrd -bin -file work/math343-last-front.bin 0x0017bf1c 65280
mrd -bin -file work/math343-last-answers.bin 0x0013c184 20
mrd -bin -file work/math343-last-exam.bin 0x0013c03c 64
disconnect
exit 0
