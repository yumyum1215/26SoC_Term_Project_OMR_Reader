open_checkpoint [lindex $argv 0]
set pad [lindex [get_cells -of_objects [get_nets -of_objects [get_ports TFTLCD_TCLK]] -filter {REF_NAME == OBUF}] 0]
if {$pad eq ""} {error "Cannot find TFT pixel clock output buffer"}
set p [get_pins -of_objects $pad -filter {REF_PIN_NAME == I}]
set q [get_pins -leaf -of_objects [get_nets -segments -of_objects $p] -filter {DIRECTION == OUT}]
set driver [get_cells -of_objects $q]
set ref [get_property REF_NAME $driver]
puts "TFT_CLOCK_DRIVER $driver $ref [get_property LOC $driver] [get_property BEL $driver]"
if {[lindex $argv 1] eq "fixed"} {
    if {![string match "FD*" $ref] || ![string match "OLOGIC*" [get_property LOC $driver]]} {error "Pixel clock not driven by output flip-flop"}
} else {
    if {$ref ne "LUT3"} {error "Unexpected earlier clock driver"}
    foreach pin [lsort [get_pins -of_objects $driver -filter {DIRECTION == IN}]] {
        set sources [get_pins -leaf -of_objects [get_nets -segments -of_objects $pin] -filter {DIRECTION == OUT}]
        puts "CLOCK_INPUT [get_property REF_PIN_NAME $pin] $sources"
    }
}
close_design
