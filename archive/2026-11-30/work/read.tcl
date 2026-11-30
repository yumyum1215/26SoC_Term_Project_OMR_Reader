connect
targets -set -nocase -filter {name =~ "*Cortex-A9*#0"}
mrd -bin -file work/record.bin 0x158874 256
puts [mrd 0x158870]
set n [expr {[mrd -value 0x158870]+0}]
if {$n>0 && $n<=261188} {mrd -bin -file work/sample.bmp 0x118c2c [expr {($n+3)/4}]}
disconnect
exit
