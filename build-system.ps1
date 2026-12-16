#Requires -Version 7.0
param(
    [ValidateSet("quick", "standard", "dense")]
    [string]$Scale = "quick",
    [string]$WorldSeed = "0x484F4D45574F524C",
    [uint16]$SystemId = 1,
    [string]$OutDir = "",
    [switch]$SkipCompile,
    [switch]$EngineOnly,
    [string]$BinDir = ""
)

$ErrorActionPreference = "Stop"
$Scale = $Scale.ToLowerInvariant()

$RootDir = $PSScriptRoot
if (Test-Path (Join-Path $RootDir "src\ds_forge.c")) {
    $SrcDir = Join-Path $RootDir "src"
} elseif (Test-Path (Join-Path $RootDir "ds_forge.c")) {
    $SrcDir = $RootDir
} else {
    throw "Could not find ds_forge.c in '$RootDir' or '$RootDir\src'."
}

if (-not $BinDir) { $BinDir = Join-Path $RootDir "bin" }
if (-not $OutDir) { $OutDir = Join-Path $BinDir ("modules\s{0}" -f $SystemId) }
New-Item -ItemType Directory -Force -Path $BinDir | Out-Null
$BinDir = (Resolve-Path -LiteralPath $BinDir).Path

function Import-MsvcX64Env {
    if (Get-Command cl.exe -ErrorAction SilentlyContinue) { return }

    $vcvars = $null
    $vswhere = Join-Path ${env:ProgramFiles(x86)} "Microsoft Visual Studio\Installer\vswhere.exe"
    if (Test-Path $vswhere) {
        $inst = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath 2>$null
        if ($inst) {
            $cand = Join-Path $inst "VC\Auxiliary\Build\vcvars64.bat"
            if (Test-Path $cand) { $vcvars = $cand }
        }
    }

    if (-not $vcvars) {
        $roots = @(
            "${env:ProgramFiles}\Microsoft Visual Studio",
            "${env:ProgramFiles(x86)}\Microsoft Visual Studio"
        ) | Where-Object { $_ -and (Test-Path $_) }
        foreach ($r in $roots) {
            $found = Get-ChildItem -Path $r -Filter "vcvars64.bat" -Recurse -ErrorAction SilentlyContinue | Select-Object -First 1
            if ($found) { $vcvars = $found.FullName; break }
        }
    }

    if (-not $vcvars) {
        throw @"
MSVC C compiler (cl.exe) was not found on this PC.
Install Visual Studio Build Tools with C++ desktop workload, then re-run:
  winget install Microsoft.VisualStudio.2022.BuildTools --override "--quiet --wait --add Microsoft.VisualStudio.Workload.VCTools --includeRecommended"
"@
    }

    Write-Host "Loading MSVC x64 environment from $vcvars ..." -ForegroundColor DarkCyan
    $envLines = & cmd.exe /d /s /c "`"$vcvars`" >nul 2>nul && set"
    if ($LASTEXITCODE -ne 0) { throw "Failed to initialize vcvars64.bat" }
    foreach ($line in $envLines) {
        $eq = $line.IndexOf('=')
        if ($eq -gt 0) {
            $k = $line.Substring(0, $eq)
            $v = $line.Substring($eq + 1)
            [System.Environment]::SetEnvironmentVariable($k, $v, "Process")
        }
    }
}

if (-not $SkipCompile) {
    Import-MsvcX64Env
    Write-Host "=== Compiling C17 Win11 x64 Engine & Forge ===" -ForegroundColor Cyan

    $forgeSrc = @(
        (Join-Path $SrcDir "ds_forge.c"),
        (Join-Path $SrcDir "ds_routes.c"),
        (Join-Path $SrcDir "ds_bin.c"),
        (Join-Path $SrcDir "ds_datalog.c"),
        (Join-Path $SrcDir "coursetome_seed.c")
    )
    & cl.exe /nologo /utf-8 /std:c17 /W4 /WX /O2 /DDS_BIN_WITH_SEED `
        @forgeSrc /Fo:"$BinDir\" /Fe:"$BinDir\deepsky-forge.exe"
    if ($LASTEXITCODE -ne 0) { throw "deepsky-forge.exe build failed" }

    $iconSrc = Join-Path (Split-Path -Parent $SrcDir) 'tools\make_icon.c'
    $fontDir = Join-Path (Split-Path -Parent $SrcDir) 'third_party\homebrew-fonts'
    Push-Location -LiteralPath $BinDir
    try {
        & cl.exe /nologo /utf-8 /std:c17 /W4 /WX /O2 /MT $iconSrc /Fe:make_icon.exe
        if ($LASTEXITCODE) { throw 'Icon builder compilation failed' }
        & .\make_icon.exe
        if ($LASTEXITCODE) { throw 'Icon generation failed' }

        & rc.exe /nologo /i $SrcDir /i $BinDir /i $fontDir /fo DeepSky.res (Join-Path $SrcDir 'deepsky.rc')
        if ($LASTEXITCODE) { throw 'Windows resource compilation failed' }

        $hudSrc = @(
            (Join-Path $SrcDir "ds_hud_win32.c"),
            (Join-Path $SrcDir "ds_wireframe.c"),
            (Join-Path $SrcDir "ds_room3d.c"),
            (Join-Path $SrcDir "ds_world.c"),
            (Join-Path $SrcDir "ds_party.c"),
            (Join-Path $SrcDir "ds_routes.c"),
            (Join-Path $SrcDir "ds_bin.c"),
            (Join-Path $SrcDir "ds_vm.c"),
            (Join-Path $SrcDir "ds_datalog.c"),
            (Join-Path $SrcDir "coursetome_seed.c")
        )
        & cl.exe /nologo /utf-8 /std:c17 /W4 /WX /O2 /MT /DDS_BIN_WITH_SEED /DDS_HUD_MAIN `
            @hudSrc DeepSky.res user32.lib gdi32.lib opengl32.lib /Fe:DeepSky.exe
        if ($LASTEXITCODE) { throw 'DeepSky.exe build failed' }
    } finally {
        Pop-Location
    }
    Write-Host "Engine ready in $BinDir\DeepSky.exe" -ForegroundColor Green
}

if ($EngineOnly) { return }

New-Item -ItemType Directory -Force -Path $OutDir | Out-Null
$forge  = (Resolve-Path -LiteralPath (Join-Path $BinDir "deepsky-forge.exe")).Path
$absOut = (Resolve-Path -LiteralPath $OutDir).Path

Write-Host "`n=== Stage 0: Coursetome Ruleset ===" -ForegroundColor Cyan
& $forge build-core --out "$absOut\core.bin" --seed $WorldSeed
if ($LASTEXITCODE -ne 0) { throw "Stage 0 failed" }

Write-Host "`n=== Stage 1: Solar System Plan & Contracts ===" -ForegroundColor Cyan
& $forge plan-system --seed $WorldSeed --system $SystemId --out $absOut
if ($LASTEXITCODE -ne 0) { throw "Stage 1 failed" }

Write-Host "`n=== Stage 2: Parallel Planet Forge (Scale: $Scale) ===" -ForegroundColor Cyan
$contracts = Get-ChildItem -LiteralPath "$absOut\contracts" -Filter '*.contract.bin' -File
if (-not $contracts) { throw "Stage 2 found no contracts" }
$failed = $contracts | ForEach-Object -Parallel {
    $c = $_.FullName
    $slug = $_.BaseName -replace '\.contract$', ''
    $dest = Join-Path $using:absOut "$slug.bin"
    try {
        $log = & $using:forge build-planet --contract $c --out $dest --scale $using:Scale 2>&1
        if ($LASTEXITCODE -ne 0) { "$slug ($log)" }
        else { Write-Host $log }
    } catch {
        "$slug ($_)"
    }
} -ThrottleLimit ([Environment]::ProcessorCount)
if ($failed) { throw "Stage 2 failed for $($failed -join ', ')" }

Write-Host "`n=== Stage 3: Cross-Planet Verification & Hash Lock ===" -ForegroundColor Cyan
& $forge verify-system --dir $absOut --system $SystemId
if ($LASTEXITCODE -ne 0) { throw "Stage 3 verification failed" }

$sharedCore = Join-Path $BinDir "core.bin"
if (-not (Test-Path -LiteralPath $sharedCore)) {
    Copy-Item -LiteralPath (Join-Path $absOut "core.bin") -Destination $sharedCore -Force
}

Write-Host ("`nSolar system module S{0} ready in {1}" -f $SystemId,$absOut) -ForegroundColor Green