$ErrorActionPreference='Stop'
$project=(Resolve-Path 'work/v32').Path
$out=(Resolve-Path 'outputs/OMR-six-3.2').Path
$timing=Join-Path $project 'build/integrated_timing.rpt'
if (!(Select-String -Path $timing -SimpleMatch 'All user specified timing constraints are met.')) {
    throw 'Integrated timing has not passed'
}
Copy-Item -LiteralPath "$project/build/omr_with_accel.bit","$project/build/omr_with_accel.hdf" -Destination "$out/hardware"
$init=@(Get-ChildItem "$project/build/vivado" -Filter ps7_init.tcl -Recurse)
if ($init.Count -ne 1) {throw 'Missing or ambiguous PS initialization'}
Copy-Item -LiteralPath $init[0].FullName -Destination "$out/hardware/ps7_init.tcl"
New-Item -ItemType Directory -Force "$out/reports",'work/bsp32-import' | Out-Null
Copy-Item -LiteralPath $timing,"$project/build/integrated_utilization.rpt" -Destination "$out/reports"
Copy-Item -LiteralPath "$project/build/omr_with_accel.hdf" -Destination 'work/bsp32-import'
& 'C:/Xilinx/SDK/2019.1/bin/xsct.bat' "$project/source/app/OMR_state_change/build_bsp.tcl" "$PWD/work/bsp32" "$PWD/work/bsp32-import/omr_with_accel.hdf"
if ($LASTEXITCODE -ne 0) {throw 'BSP generation failed'}
$env:Path='C:\Xilinx\SDK\2019.1\gnuwin\bin;C:\Xilinx\SDK\2019.1\gnu\aarch32\nt\gcc-arm-none-eabi\bin;'+$env:Path
$env:RDI_PLATFORM='win64'
& 'C:/Xilinx/SDK/2019.1/gnuwin/bin/make.exe' -C work/bsp32 *> work/bsp32-build.log
if ($LASTEXITCODE -ne 0) {throw 'BSP build failed'}
& "$PSScriptRoot/build32.ps1"
if ($LASTEXITCODE -ne 0) {throw 'ELF build failed'}
