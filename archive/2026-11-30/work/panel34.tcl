# Incremental rebuild of the freshly built v3.4 video design with the board's
# active-high digit commons and active-low segments.
set src [file normalize [lindex $argv 0]]
set out [file normalize [lindex $argv 1]]
open_project [file join $out vivado omr_with_accel.xpr]
set imported [get_files -all -filter {NAME =~ */imports/new/omr_panel.v}]
if {[llength $imported] != 1} {error "Expected one imported panel source: $imported"}
file copy -force $src [get_property NAME $imported]
reset_run system_omr_panel_0_0_synth_1
reset_run synth_1
launch_runs impl_1 -to_step write_bitstream -jobs 4
wait_on_run impl_1
if {[get_property STATUS [get_runs impl_1]] ne {write_bitstream Complete!}} {
    error [get_property STATUS [get_runs impl_1]]
}
open_run impl_1
report_timing_summary -file [file join $out integrated_timing.rpt]
report_utilization -file [file join $out integrated_utilization.rpt]
set bit [file join [get_property DIRECTORY [get_runs impl_1]] system_wrapper.bit]
file copy -force $bit [file join $out omr_with_accel.bit]
write_hwdef -force -file [file join $out omr_with_accel.hwdef]
write_sysdef -hwdef [file join $out omr_with_accel.hwdef] -bitfile $bit -file [file join $out omr_with_accel.hdf]
puts "VERIFIED PANEL BUILD COMPLETE"
close_project
