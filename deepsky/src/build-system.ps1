#Requires -Version 7.0
param(
    [ValidateSet("quick", "standard", "dense")]
    [string]$Scale = "quick",
    [string]$WorldSeed = "0x484F4D45574F524C",
    [uint16]$SystemId = 1,
    [string]$OutDir = ".\build\sys-001",
    [switch]$SkipCompile
)

$ErrorActionPreference = "Stop"
New-Item -ItemType Directory -Force -Path ".\bin", $OutDir | Out-Null

if (-not $SkipCompile) {
    Write-Host "=== Compiling C17 Win11 x64 Binaries ===" -ForegroundColor Cyan
    & cl /nologo /std:c17 /W4 /WX /O2 /DDS_BIN_WITH_SEED `
        src\ds_forge.c src\ds_bin.c src\ds_datalog.c src\coursetome_seed.c `
        /Fo:.\bin\ /Fe:.\bin\deepsky-forge.exe
    if ($LASTEXITCODE -ne 0) { throw "deepsky-forge.exe build failed" }

    & cl /nologo /std:c17 /W4 /WX /O2 /DDS_BIN_WITH_SEED /DDS_HUD_MAIN `
        src\ds_hud_win32.c src\ds_bin.c src\ds_vm.c src\ds_datalog.c src\coursetome_seed.c `
        user32.lib gdi32.lib /Fo:.\bin\ /Fe:.\bin\deepsky.exe
    if ($LASTEXITCODE -ne 0) { throw "deepsky.exe build failed" }
}

$forge = (Resolve-Path ".\bin\deepsky-forge.exe").Path
$absOut = (Resolve-Path $OutDir).Path

Write-Host "`n=== Stage 0: Coursetome Ruleset ===" -ForegroundColor Cyan
& $forge build-core --out "$absOut\core.bin" --seed $WorldSeed
if ($LASTEXITCODE -ne 0) { throw "Stage 0 failed" }

Write-Host "`n=== Stage 1: Solar System Plan & Contracts ===" -ForegroundColor Cyan
& $forge plan-system --seed $WorldSeed --system $SystemId --out $absOut
if ($LASTEXITCODE -ne 0) { throw "Stage 1 failed" }

Write-Host "`n=== Stage 2: Parallel Planet Forge (Scale: $Scale) ===" -ForegroundColor Cyan
$contracts = Get-ChildItem "$absOut\contracts\*.contract.bin"
$contracts | ForEach-Object -Parallel {
    $c = $_.FullName
    $slug = $_.BaseName -replace '\.contract$', ''
    $dest = Join-Path $using:absOut "$slug.bin"
    & $using:forge build-planet --contract $c --out $dest --scale $using:Scale
    if ($LASTEXITCODE -ne 0) { throw "Stage 2 failed for $slug" }
} -ThrottleLimit ([Environment]::ProcessorCount)

Write-Host "`n=== Stage 3: Cross-Planet Verification & Hash Lock ===" -ForegroundColor Cyan
& $forge verify-system --dir $absOut --system $SystemId
if ($LASTEXITCODE -ne 0) { throw "Stage 3 failed" }

Write-Host "`n=== Container Inspection ===" -ForegroundColor Cyan
& $forge inspect "$absOut\core.bin"
& $forge inspect ("$absOut\system-{0:D3}.bin" -f $SystemId)
& $forge inspect "$absOut\body-000-homeworld.bin"
