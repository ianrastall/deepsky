#Requires -Version 7.0
param(
    [ValidateSet("quick", "standard", "dense")]
    [string]$Scale = "quick",
    [string]$WorldSeed = "0x484F4D45574F524C",
    [uint16]$SystemId = 1,
    [string]$OutDir = "",
    [switch]$SkipCompile,
    [string]$BinDir = ""
)

$ErrorActionPreference = "Stop"
$Scale = $Scale.ToLowerInvariant()

# Work cleanly whether script is in project root (with .\src\) or inside .\src\ itself
$RootDir = $PSScriptRoot
if (Test-Path (Join-Path $RootDir "src\ds_forge.c")) {
    $SrcDir = Join-Path $RootDir "src"
} elseif (Test-Path (Join-Path $RootDir "ds_forge.c")) {
    $SrcDir = $RootDir
} else {
    throw "Could not find ds_forge.c in '$RootDir' or '$RootDir\src'."
}

if (-not $BinDir) { $BinDir = Join-Path $RootDir "bin" }
if (-not $OutDir) { $OutDir = Join-Path $RootDir ("build\sys-{0:D3}" -f $SystemId) }
New-Item -ItemType Directory -Force -Path $BinDir, $OutDir | Out-Null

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
    $envLines = & cmd.exe /d /s /c "`"$vcvars`" >nul && set"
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
    Write-Host "=== Compiling C17 Win11 x64 Binaries ===" -ForegroundColor Cyan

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
}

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
if ($LASTEXITCODE -ne 0) { throw "Stage 3 failed" }

Write-Host "`n=== Container Inspection ===" -ForegroundColor Cyan
foreach ($file in 'core.bin', ("system-{0:D3}.bin" -f $SystemId), 'body-000-homeworld.bin') {
    & $forge inspect (Join-Path $absOut $file)
    if ($LASTEXITCODE -ne 0) { throw "Inspection failed for $file" }
}

if ($SkipCompile) {
    Write-Host "Verified external world in $absOut. Run without -SkipCompile to embed it." -ForegroundColor Green
    return
}

Write-Host "=== Stage 4: Standalone game and Windows icon ===" -ForegroundColor Cyan
$BinDir = (Resolve-Path -LiteralPath $BinDir).Path
$iconSrc = Join-Path (Split-Path -Parent $SrcDir) 'tools\make_icon.c'
$extra = @(
    @{ Id = 2; Seed = '0x454D4245524C414E'; Scale = 'quick' }
    @{ Id = 3; Seed = '0x544944454D41524B'; Scale = 'standard' }
    @{ Id = 4; Seed = '0x4641525245414348'; Scale = 'standard' }
)
$worldIds = @([int]$SystemId)
$extraResources = for ($slot = 0; $slot -lt $extra.Count; $slot++) {
    $spec = $extra[$slot]
    $id = $spec.Id
    if ($id -eq $SystemId) { $id += 100 }
    $worldIds += $id
    $packDir = Join-Path $absOut ('extra-{0:D3}' -f $id)
    & $PSCommandPath -SkipCompile -SystemId $id -Scale $spec.Scale -WorldSeed $spec.Seed -BinDir $BinDir -OutDir $packDir | Out-Host
    # Keep these blocks aligned with DS_EXTRA_WORLD_BASE and DS_EXTRA_WORLD_STRIDE.
    $first = 1000 + 16 * $slot
    $files = @(
        ('system-{0:D3}.bin' -f $id)
        'body-000-homeworld.bin', 'body-001-silt-moon.bin', 'body-002-cinder-belt.bin'
        'body-003-hulk-vesper.bin', 'body-004-otherworld.bin'
    )
    for ($i=0; $i -lt $files.Count; $i++) {
        $packFile=(Join-Path $packDir $files[$i]).Replace('\','/')
        '{0} RCDATA "{1}"' -f ($first+$i),$packFile
    }
}
Push-Location -LiteralPath $BinDir
try {
    & cl.exe /nologo /utf-8 /std:c17 /W4 /WX /O2 /MT $iconSrc /Fe:make_icon.exe
    if ($LASTEXITCODE) { throw 'Icon builder compilation failed' }
    & .\make_icon.exe
    if ($LASTEXITCODE) { throw 'Icon generation failed' }

    # RC resolves the icon here and the verified pack files in the world directory.
    @(
        ('#define DS_SYSTEM_FILE "system-{0:D3}.bin"' -f $SystemId)
        '#include "deepsky.rc"'
        ('DS_WORLD_INDEX RCDATA BEGIN {0} END' -f ($worldIds -join ', '))
        $extraResources
    ) | Set-Content -LiteralPath 'world.rc' -Encoding ascii
    $fontDir = Join-Path $RootDir 'third_party\homebrew-fonts'
    & rc.exe /nologo /i $SrcDir /i $absOut /i $fontDir /fo DeepSky.res world.rc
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

Write-Host "Standalone game ready in $BinDir\DeepSky.exe" -ForegroundColor Green
