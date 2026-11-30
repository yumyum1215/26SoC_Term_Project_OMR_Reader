from pathlib import Path
root=Path("work/release34")
upload=(root/"run_jtag.tcl").read_text()
upload=upload.replace('set hardware [file join [file dirname [file normalize [info script]]] hardware]',
                      'set hardware [file normalize work/release34/hardware]')
test='''dow [file normalize work/ui34-probe.elf]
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
dow [file join $hardware OMR_state_change_app.elf]'''
assert upload.count("dow [file join $hardware OMR_state_change_app.elf]")==1
upload=upload.replace("dow [file join $hardware OMR_state_change_app.elf]",test)
Path("work/deploy34.tcl").write_text(upload,encoding="ascii")
p=Path("work/upload34.ps1")
ps=p.read_text().replace("work/release34/run_jtag.tcl","work/deploy34.tcl").replace("AddSeconds(240)","AddSeconds(75)")
Path("work/deploy34.ps1").write_text(ps,encoding="utf-8")
