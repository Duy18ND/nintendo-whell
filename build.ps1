# Build wheel.nro bằng devkitPro trong C:\devkitPro (không cần mở shell MSYS2).
# Dùng: powershell -ExecutionPolicy Bypass -File build.ps1 [clean]
$env:MSYSTEM = 'MSYS'
$env:CHERE_INVOKING = '1'
$bash = 'C:\devkitPro\msys2\usr\bin\bash.exe'
$proj = (& 'C:\devkitPro\msys2\usr\bin\cygpath.exe' -u "$PSScriptRoot").Trim()
& $bash -lc "cd '$proj' && make $args"
exit $LASTEXITCODE
