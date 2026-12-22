$ErrorActionPreference='Stop'
Set-Location $PSScriptRoot/..
$vs="${env:ProgramFiles(x86)}/Microsoft Visual Studio/2022/BuildTools"
$vc=(Get-ChildItem "$vs/VC/Tools/MSVC" -Directory | Sort-Object Name -Descending | Select-Object -First 1).FullName
$sdk="${env:ProgramFiles(x86)}/Windows Kits/10"
$version='10.0.22621.0'
$env:INCLUDE="$vc/include;$sdk/Include/$version/ucrt;$sdk/Include/$version/shared;$sdk/Include/$version/um;$sdk/Include/$version/winrt"
$env:LIB="$vc/lib/x64;$sdk/Lib/$version/ucrt/x64;$sdk/Lib/$version/um/x64"
$env:Path="$vs/VC/Tools/Llvm/x64/bin;$vc/bin/HostX64/x64;$sdk/bin/$version/x64;$vs/Common7/IDE/CommonExtensions/Microsoft/CMake/CMake/bin;$vs/Common7/IDE/CommonExtensions/Microsoft/CMake/Ninja;$env:Path"
$env:CC='clang-cl'
$env:CXX='clang-cl'
