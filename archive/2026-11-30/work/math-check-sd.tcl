connect
targets -set -nocase -filter {name =~ "*Cortex-A9*#0"}
puts "sd_ready: [mrd 0x0012c2b0]"
disconnect
exit
