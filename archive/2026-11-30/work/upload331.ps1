$ErrorActionPreference='Stop'
$uart=[IO.Ports.SerialPort]::new('COM3',115200,[IO.Ports.Parity]::None,8,[IO.Ports.StopBits]::One)
$log=Join-Path $PSScriptRoot ('v331-uart-'+(Get-Date -Format 'HHmmss')+'.log')
try {
    $uart.Open()
    & 'C:/Xilinx/SDK/2019.1/bin/xsct.bat' work/release331/run_jtag.tcl *> work/v331-upload.log
    if ($LASTEXITCODE -ne 0 -or !(Select-String -Path work/v331-upload.log -SimpleMatch 'Successfully downloaded')) {
        throw (Get-Content work/v331-upload.log -Tail 12 | Out-String)
    }
    $end=(Get-Date).AddSeconds(240)
    while ((Get-Date) -lt $end) {
        $s=$uart.ReadExisting()
        if ($s) { [IO.File]::AppendAllText($log,$s); [Console]::Write($s) }
        Start-Sleep -Milliseconds 100
    }
} finally { $uart.Dispose() }
