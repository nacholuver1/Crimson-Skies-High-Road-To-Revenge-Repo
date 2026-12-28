# Builds tools/test_campaign_save.cpp with src/common/campaign_save.cpp and campaign_hooks.cpp (clang, 32-bit, no game) into
# work\test_campaign_save.exe. Needs Visual Studio's x86 libraries.
# clang++ from PATH (a Visual Studio "x64 Native Tools" prompt with C++ Clang tools), or LLVM's own install.
$root = Split-Path $PSScriptRoot
$clang = Get-Command clang++ -ErrorAction SilentlyContinue
$clang = if ($clang) { $clang.Source } else { 'C:\Program Files\LLVM\bin\clang++.exe' }
New-Item -ItemType Directory -Force "$root\work" | Out-Null
$includes = "-I$root\tools\test_stubs", "-I$root\src\common", "-I$root\sdk\runtime"
$sources = "$root\tools\test_campaign_save.cpp", "$root\src\common\campaign_save.cpp", "$root\src\common\campaign_hooks.cpp"
# away from the game's addresses; with Windows' random addresses, or it always has some of the game's in use
& $clang -m32 -std=c++20 -O1 -fms-extensions -D_CRT_SECURE_NO_WARNINGS -Wall -Wextra @includes -o "$root\work\test_campaign_save.exe" @sources `
    '-Wl,/base:0x60000000' '-Wl,/dynamicbase'
exit $LASTEXITCODE
