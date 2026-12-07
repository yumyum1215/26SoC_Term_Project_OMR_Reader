if {[catch {connect -url tcp:127.0.0.1:3121} result]} {puts stderr $result; exit 1}
puts "Connected: $result"
puts "XSCT targets: <[targets]>"
puts "xc7z020 target count: [llength [targets -nocase -filter {name =~ "xc7z020*"}]]"
puts "JTAG targets: <[jtag targets]>"
disconnect
exit
