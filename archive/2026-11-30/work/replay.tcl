connect
if {[regexp -all -line {^\s*[0-9]+\s+xc7z020\s} [jtag targets]] != 1} {error "Expected one xc7z020"}
targets -set -nocase -filter {name =~ "xc7z020*"}
fpga -file outputs/OMR-board/hardware/omr_with_accel.bit
targets -set -nocase -filter {name =~ "*Cortex-A9*#0"}
rst -processor
namespace eval xsdb [list source [file normalize outputs/OMR-board/hardware/ps7_init.tcl]]
namespace eval xsdb {ps7_init; ps7_post_config}
dow work/replay.elf
dow -data work/frame.bin 0x800000
con
set done 0
for {set i 0} {$i<120} {incr i} {
    after 500
    if {[mrd -value 0x24f04c] == 0x4f4d5258} {set done 1; break}
}
if {!$done} {error "replay timeout"}
mrd -bin -file work/replay-result.bin 0x24ee4c 128
disconnect
exit
