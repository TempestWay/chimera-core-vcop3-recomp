$ErrorActionPreference='Stop'
Push-Location $PSScriptRoot
try {
$cmake="${env:ProgramFiles(x86)}/Microsoft Visual Studio/2022/BuildTools/Common7/IDE/CommonExtensions/Microsoft/CMake/CMake/bin/cmake.exe"
$xbe=(Resolve-Path ../vcop3-recomp/work/fs/vc3.xbe).Path
if ((Get-FileHash $xbe).Hash -ne '32A68A2D2A218D4CB056C04E65E004F0513169DF5A641B8AD1035DAFB29766C8') {throw 'Unexpected XBE version'}
& $cmake -S . -B build/tools -G 'Visual Studio 17 2022' -A x64
if ($LASTEXITCODE) {throw 'CMake failed'}
& $cmake --build build/tools --config Release --parallel 4 --target vc3recomp
if ($LASTEXITCODE) {throw 'Build failed'}
& ./build/tools/Release/vc3recomp.exe $xbe build/generated --entries-file ../source/config/vc3_entries.txt --hooks-file ../source/config/vc3_hooks.txt
if ($LASTEXITCODE) {throw 'Recompiler failed'}
} finally {Pop-Location}
