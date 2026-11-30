$ErrorActionPreference='Stop'
$bin='C:/Xilinx/SDK/2019.1/bin/xsct.bat'
$uart=[IO.Ports.SerialPort]::new('COM3',115200,[IO.Ports.Parity]::None,8,[IO.Ports.StopBits]::One)
$uartLog=(Join-Path (Get-Location) 'work/tft341-boot.log')
try {
    $uart.Open()
    $uart.DiscardInBuffer()
    & $bin work/release341/run_jtag.tcl *> work/tft341-upload.log
    if ($LASTEXITCODE -ne 0 -or !(Select-String -Path work/tft341-upload.log -SimpleMatch 'Successfully downloaded' -Quiet)) {
        throw (Get-Content work/tft341-upload.log -Tail 16 | Out-String)
    }
    $all=''
    $end=(Get-Date).AddSeconds(18)
    while ((Get-Date) -lt $end -and $all -notmatch 'CAMERA FRAME OK') {
        $all+=$uart.ReadExisting()
        Start-Sleep -Milliseconds 80
    }
    [IO.File]::WriteAllText($uartLog,$all)
    if ($all -notmatch 'v3\.4\.1 / FRAME-SYNCED TFT' -or $all -notmatch 'CAMERA FRAME OK') {throw "Board boot: $all"}
    Write-Output $all
    & $bin work/tft341-summary.tcl *> work/tft341-summary.log
    $testExit=$LASTEXITCODE
    Start-Sleep -Milliseconds 200
    $summary=$uart.ReadExisting()
    [IO.File]::AppendAllText($uartLog,$summary)
    Write-Output $summary
    Get-Content work/tft341-summary.log -Tail 13
    if ($testExit -ne 0 -or $summary -notmatch 'SUMMARY S06' -or ($all+$summary) -match 'TFT PAGE SYNC TIMEOUT') {throw 'TFT summary check failed'}
} finally {$uart.Dispose()}
