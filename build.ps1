# build.ps1 - сборка компилятора Zhar и программ на нём.
#   .\build.ps1                      -> только build\zhar.exe
#   .\build.ps1 examples\fib.zhar    -> build\fib.asm + build\fib.exe
#   .\build.ps1 examples\fib.zhar -Run
param(
    [string]$Source = "",
    [switch]$Run
)

$ErrorActionPreference = "Stop"
$root  = Split-Path -Parent $MyInvocation.MyCommand.Path
$fasm  = Join-Path $root "tools\fasm\FASM.EXE"
$build = Join-Path $root "build"
$zhar  = Join-Path $build "zhar.exe"

if (-not (Test-Path $fasm)) { throw "FASM not found: $fasm" }
New-Item -ItemType Directory -Force -Path $build | Out-Null

& $fasm (Join-Path $root "src\zhar.asm") $zhar
if ($LASTEXITCODE -ne 0) { throw "zhar.asm failed to assemble" }

if (-not $Source) {
    Write-Host "zhar.exe built: $zhar"
    exit 0
}

$src  = (Resolve-Path $Source).Path
$name = [IO.Path]::GetFileNameWithoutExtension($src)
$asm  = Join-Path $build "$name.asm"
$exe  = Join-Path $build "$name.exe"

& $zhar $src $asm
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

& $fasm $asm $exe
if ($LASTEXITCODE -ne 0) { throw "fasm failed on $asm" }

Write-Host "built $exe"
if ($Run) { & $exe }
