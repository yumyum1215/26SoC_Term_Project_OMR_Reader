connect
if {[regexp -all -line {^\s*[0-9]+\s+xc7z020\s} [jtag targets]] != 1} {error "Expected one xc7z020"}
targets -set -nocase -filter {name =~ "*Cortex-A9*#0"}
rst -processor
namespace eval xsdb [list source [file normalize outputs/OMR-board/hardware/ps7_init.tcl]]
namespace eval xsdb {ps7_init; ps7_post_config}
dow work/inspect.elf
con
set done 0
for {set i 0} {$i < 40} {incr i} {
    after 250
    if {[expr "0x[mrd -value 0x158c74]"] == 0x4f4d5258} {set done 1; break}
}
if {!$done} {error "SD read did not finish"}
mrd -bin -file work/record.bin 0x158874 256
set n [expr "0x[mrd -value 0x158870]"]
if {$n>0 && $n<=261188} {mrd -bin -file work/sample.bmp 0x118c2c [expr {($n+3)/4}]}
disconnect
exit
