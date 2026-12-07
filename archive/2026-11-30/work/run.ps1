$ErrorActionPreference = 'Stop'
$port = [IO.Ports.SerialPort]::new('COM3',115200,[IO.Ports.Parity]::None,8,[IO.Ports.StopBits]::One)
$log = Join-Path $PSScriptRoot 'live-uart.log'
$trace = Join-Path $PSScriptRoot 'final-xsct.log'
try {
    $port.Open()
    & 'C:\Xilinx\SDK\2019.1\bin\xsct.bat' outputs/OMR-board/run_jtag.tcl *> $trace
    if ($LASTEXITCODE -ne 0) { throw (Get-Content -Raw $trace) }
    $deadline = (Get-Date).AddSeconds(110)
    $rx = ''
    while ((Get-Date) -lt $deadline) {
        $chunk = $port.ReadExisting()
        if ($chunk) {
            [IO.File]::AppendAllText($log,$chunk)
            [Console]::Write($chunk)
            $rx += $chunk
            if ($rx -match '(?m)^TOTAL [0-9]+[\r\n]') { break }
        }
        Start-Sleep -Milliseconds 100
    }
} finally { $port.Dispose() }
