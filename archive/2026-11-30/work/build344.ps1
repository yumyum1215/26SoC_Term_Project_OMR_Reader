param([switch]$Inspect,[switch]$Replay)
$ErrorActionPreference='Stop'
$arm='C:/Xilinx/SDK/2019.1/gnu/aarch32/nt/gcc-arm-none-eabi/bin'
$bsp='work/bsp32/ps7_cortexa9_0'
$source='work/release344/source/app/OMR_state_change/OMR_state_change.sdk/OMR_state_change_app/src'
$files=@(Get-ChildItem -Path "$source/*.c" | ForEach-Object FullName)
$out='work/release344/hardware/OMR_state_change_app.elf'
if ($Inspect) { $files=@('work/inspect.c'); $out='work/inspect.elf' }
if ($Replay) {
    $files=@('work/replay.c','work/old.c',"$source/omr_ink.c","$source/omr_fpga_back.c","$source/omr_cnn_accel.c","$source/omr_ocr_preprocess.c")
    $out='work/replay.elf'
}
& "$arm/arm-none-eabi-gcc.exe" -mcpu=cortex-a9 -mfpu=vfpv3 -mfloat-abi=hard "-specs=$source/Xilinx.spec" -Wall -Wextra -Werror -O2 "-I$source" "-I$bsp/include" "-L$bsp/lib" "-Wl,-T,$source/lscript.ld" '-Wl,--build-id=none' @files '-Wl,--start-group' -lxilffs -lxil -lgcc -lc '-Wl,--end-group' -o $out
if ($LASTEXITCODE -ne 0) { throw 'Compilation failed' }
& "$arm/arm-none-eabi-size.exe" $out



