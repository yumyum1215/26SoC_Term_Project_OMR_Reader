$ErrorActionPreference = 'Stop'
$root = 'E:\'
$volume = Get-CimInstance Win32_LogicalDisk -Filter "DeviceID='E:'"
$partition = @(Get-CimAssociatedInstance -InputObject $volume -Association Win32_LogicalDiskToPartition)
$disk = @(Get-CimAssociatedInstance -InputObject $partition[0] -Association Win32_DiskDriveToDiskPartition)
if ($volume.VolumeName -ne 'BOOT' -or $volume.FileSystem -ne 'FAT32' -or $partition.Count -ne 1 -or $partition[0].Index -ne 0 -or $disk.Count -ne 1 -or $disk[0].PNPDeviceID -ne 'USBSTOR\DISK&VEN_GENERIC-&PROD_MULTIPLE_READER&REV_1.11\058F63666479&00' -or $disk[0].Size -ne 7945620480) {
    throw 'The expected SD card is no longer mounted as E:.'
}
$source = Join-Path $PWD 'OMR_Hyeonseo_6c35af4_CNN_Back_Test\sd-test'
$demoNames = @(0..13 | ForEach-Object { '{0:D2}.bin' -f $_ }) + @(
    'MAZE1.bin','MAZE2.bin','MAZE3.bin','player.bin','players.bin','player1.bin','player2.bin',
    'gray.bin','color.bin','table.bin','image.bin','hotel.bin','table2.bin','maker.bin',
    'output_image.bin','output1_image.bin','table12.bin','table3.bin','text1.bin','text2.bin',
    'text3.bin','text3.txt','seat.bin','seat1.bin','lenna.bin'
)
$demoFiles = @(Get-ChildItem -LiteralPath $root -File -Force | Where-Object { $_.Name -in $demoNames })
$keyPath = Join-Path $root 'KEY.TXT'
$keyHash = (Get-FileHash -LiteralPath $keyPath).Hash
$key10Path = Join-Path $root 'KEY10.TXT'
$modelPath = Join-Path $root 'OMRCNN.BIN'
$backup = Join-Path $PWD ('outputs\SD-card-backup-' + (Get-Date -Format 'yyyyMMdd-HHmmss-fff'))
New-Item -ItemType Directory -Path $backup | Out-Null
$backupFiles = $demoFiles + @(Get-Item -LiteralPath $key10Path)
if (Test-Path -LiteralPath $modelPath) { $backupFiles += Get-Item -LiteralPath $modelPath }
foreach ($file in $backupFiles) {
    $backupPath = Join-Path $backup $file.Name
    Copy-Item -LiteralPath $file.FullName -Destination $backupPath
    if ((Get-FileHash -LiteralPath $file.FullName).Hash -ne (Get-FileHash -LiteralPath $backupPath).Hash) {
        throw "Backup verification failed for $($file.Name)"
    }
}
foreach ($name in 'OMRCNN.BIN','KEY10.TXT') {
    $packageFile = Join-Path $source $name
    $cardFile = Join-Path $root $name
    Copy-Item -LiteralPath $packageFile -Destination $cardFile
    if ((Get-FileHash -LiteralPath $packageFile).Hash -ne (Get-FileHash -LiteralPath $cardFile).Hash) {
        throw "SD card verification failed for $name"
    }
}
if ((Get-FileHash -LiteralPath $keyPath).Hash -ne $keyHash) { throw 'KEY.TXT changed unexpectedly.' }
foreach ($file in $demoFiles) {
    if ($file.DirectoryName -ne $root -or $file.Name -notin $demoNames) {
        throw "Unexpected deletion path: $($file.FullName)"
    }
    if ((Get-FileHash -LiteralPath $file.FullName).Hash -ne (Get-FileHash -LiteralPath (Join-Path $backup $file.Name)).Hash) {
        throw "File changed after backup: $($file.Name)"
    }
    Remove-Item -LiteralPath $file.FullName
}
"Backup: $backup"
"Removed demo files: $($demoFiles.Count)"
"Free before: $($volume.FreeSpace)"
"Free after: $((Get-CimInstance Win32_LogicalDisk -Filter "DeviceID='E:'").FreeSpace)"
Get-ChildItem -LiteralPath $root -Force | Format-Table Name,Length -AutoSize
