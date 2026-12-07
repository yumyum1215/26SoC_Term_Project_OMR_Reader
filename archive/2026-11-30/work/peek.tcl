connect
targets -set -nocase -filter {name =~ "*Cortex-A9*#0"}
puts [targets]
puts [mrd 0x158c74]
puts [mrd 0x158874 8]
stop
puts [rrd pc]
puts [rrd lr]
con
disconnect
exit
