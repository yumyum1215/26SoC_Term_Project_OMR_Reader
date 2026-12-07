set prev [file normalize [lindex $argv 0]]
set out [file normalize [lindex $argv 1]]
file mkdir $out
open_checkpoint [file join $prev vivado omr_with_accel.runs impl_1 system_wrapper_routed.dcp]
proc pin_buffer_in {port} {
    set buf [get_cells -of_objects [get_nets -of_objects [get_ports $port]] -filter {REF_NAME == OBUF}]
    if {[llength $buf]!=1} {error "Expected one output buffer on $port"}
    return [get_pins -of_objects $buf -filter {REF_PIN_NAME == I}]
}
proc drivers {pin} {
    return [get_cells -of_objects [get_pins -leaf -of_objects [get_nets -segments -of_objects $pin] -filter {DIRECTION == OUT}]]
}
set enable [pin_buffer_in TFTLCD_DE_out]
set power [pin_buffer_in TFTLCD_Tpower]
set tclk [pin_buffer_in TFTLCD_TCLK]
if {![string match "FD*" [get_property REF_NAME [drivers $enable]]]} {error "Expected gated enable in 3.4.1"}
if {[get_property REF_NAME [drivers $power]] ne "VCC"} {error "Power input is not tied high"}
set oldnet [get_nets -of_objects $enable]
set highnet [get_nets -of_objects $power]
disconnect_net -net $oldnet -objects $enable
connect_net -net $highnet -objects $enable
route_design -preserve
if {[get_property REF_NAME [drivers $enable]] ne "VCC"} {error "Panel enable not held high"}
set clkreg [drivers $tclk]
if {![string match "FD*" [get_property REF_NAME $clkreg]] || ![string match "OLOGIC*" [get_property LOC $clkreg]]} {error "Pixel clock output register lost"}
puts "PANEL ENABLE ALWAYS HIGH; REGISTERED CLOCK [get_property LOC $clkreg]"
report_route_status -file [file join $out routed_status.rpt]
report_timing_summary -file [file join $out integrated_timing.rpt]
report_utilization -file [file join $out integrated_utilization.rpt]
set bit [file join $out omr_with_accel.bit]
write_checkpoint -force [file join $out system_wrapper_routed.dcp]
write_bitstream -force $bit
write_sysdef -hwdef [file join $prev omr_with_accel.hwdef] -bitfile $bit -file [file join $out omr_with_accel.hdf]
puts "TFT342 EXPORT COMPLETE"
close_design
