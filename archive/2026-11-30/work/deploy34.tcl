# Run the integrated Hyeonseo OMR application with SDK 2019.1.
set hardware [file normalize work/release34/hardware]
foreach filename {omr_with_accel.bit ps7_init.tcl OMR_state_change_app.elf} {
    if {![file isfile [file join $hardware $filename]]} { error "Missing $filename" }
}
if {[catch {
connect
if {[regexp -all -line {^\s*[0-9]+\s+xc7z020\s} [jtag targets]] != 1} {error "Expected one xc7z020"}
targets -set -nocase -filter {name =~ "*Cortex-A9*#0"}
rst -system
after 1500
targets -set -nocase -filter {name =~ "*Cortex-A9*#0"}
catch {stop}
targets -set -nocase -filter {name =~ "xc7z020*"}
fpga -file [file join $hardware omr_with_accel.bit]
targets -set -nocase -filter {name =~ "*Cortex-A9*#0"}
rst -processor
namespace eval xsdb [list source [file join $hardware ps7_init.tcl]]
namespace eval xsdb {ps7_init; ps7_post_config}
dow [file normalize work/ui34-probe.elf]
mwr 0xa00400 0
con
set result [catch {
    set ready 0
    for {set i 0} {$i<50} {incr i} {
        after 150
        if {[mrd -value 0xa00400]==0x34304450} {set ready 1; break}
    }
    if {!$ready} {error "Bench fixture did not finish"}
    set p0 [mrd -value 0xa00404]
    set p1 [mrd -value 0xa00408]
    set w0 [mrd -value 0xa0040c]
    set w1 [mrd -value 0xa00410]
    puts [format "DISPLAY TEST FRONT %08x, FINAL %08x, WRONG MASKS %05x/%05x, AXI READBACK %08x/%08x" $p0 $p1 $w0 $w1 [mrd -value 0xa00414] [mrd -value 0xa00418]]
    if {$p0!=0xff56ffff || $p1!=0xff56ff24 || $w0!=4 || $w1!=0x50004} {error "Unexpected math score output"}
} detail]
if {$result} {puts stderr "DISPLAY TEST ERROR: $detail"}
stop
rst -processor
dow [file join $hardware OMR_state_change_app.elf]
con
disconnect
} problem]} {puts stderr $problem; exit 1}
exit 0
