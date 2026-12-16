#Requires -Version 7.0
param()
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$tempRoot = [IO.Path]::GetFullPath([IO.Path]::GetTempPath())
$scratch = Join-Path $tempRoot ("deepsky-tests-" + [guid]::NewGuid().ToString('N'))
$bin = Join-Path $scratch 'bin'
$world = Join-Path $scratch 'test world'
$mods = Join-Path $scratch 'modules'

function Invoke-SelfTest([string]$Name, [string[]]$Sources, [string[]]$Defines = @(), [string[]]$RunArgs = @()) {
    $files = @($Sources | ForEach-Object { Join-Path $root $_ })
    & cl.exe /nologo /std:c17 /utf-8 /W4 /WX /O2 /I"$root\src" @Defines @files /Fe:"$Name.exe"
    if ($LASTEXITCODE) { throw "Compilation failed for $Name" }
    & ".\$Name.exe" @RunArgs
    if ($LASTEXITCODE) { throw "$Name failed" }
}

New-Item -ItemType Directory -Path $scratch | Out-Null
$prevModEnv = $env:DEEPSKY_MODULES_DIR
Push-Location -LiteralPath $scratch
try {
    & "$root\build-system.ps1" -SystemId 7 -BinDir $bin -OutDir $world
    New-Item -ItemType Directory -Force -Path $mods | Out-Null
    Copy-Item -LiteralPath $world -Destination (Join-Path $mods 's7') -Recurse -Force
    & "$root\build-system.ps1" -SystemId 8 -WorldSeed '0x534F4C4152303038' -SkipCompile -BinDir $bin -OutDir (Join-Path $mods 's8')
    $env:DEEPSKY_MODULES_DIR = $mods

    Invoke-SelfTest 'bin_test' @('src/ds_bin.c', 'src/coursetome_seed.c') @('/DDS_BIN_SELFTEST', '/DDS_BIN_WITH_SEED')
    Invoke-SelfTest 'datalog_test' @('src/ds_datalog.c') @('/DDS_DATALOG_SELFTEST')
    Invoke-SelfTest 'vm_test' @('src/ds_vm.c', 'src/ds_datalog.c', 'src/coursetome_seed.c') @('/DDS_VM_SELFTEST')
    $runtime = @('src/ds_world.c', 'src/ds_party.c', 'src/ds_routes.c', 'src/ds_bin.c', 'src/ds_datalog.c', 'src/ds_vm.c', 'src/coursetome_seed.c')
    Invoke-SelfTest 'view_test' (@('tests/view_test.c', 'src/ds_wireframe.c', 'src/ds_room3d.c') + $runtime) @('/DDS_BIN_WITH_SEED', 'user32.lib', 'gdi32.lib', 'opengl32.lib', (Join-Path $bin 'DeepSky.res'))
    Invoke-SelfTest 'world_test' (@('tests/world_test.c') + $runtime) @('/DDS_BIN_WITH_SEED', (Join-Path $bin 'DeepSky.res'))
    Invoke-SelfTest 'codes_test' (@('tests/codes_test.c') + $runtime) @('/DDS_BIN_WITH_SEED') @($mods)

    New-Item -ItemType Directory -Path 'portable copy' | Out-Null
    Copy-Item -LiteralPath "$bin\DeepSky.exe" -Destination 'portable copy\Renamed game.exe'
    Invoke-SelfTest 'portable_test' @('tests/portable_test.c') @('user32.lib')
    if (@(Get-ChildItem -LiteralPath 'portable copy' -Force).Count -ne 1) {
        throw 'Standalone game wrote files beside the executable'
    }

    $forge = Join-Path $bin 'deepsky-forge.exe'
    $manifest = Join-Path $world 'system-007.bin'
    $original = (Get-FileHash -LiteralPath $manifest).Hash
    $PSNativeCommandUseErrorActionPreference = $false # The next checks require nonzero native exit codes.
    Copy-Item -LiteralPath "$world\p1.bin" -Destination "$world\p2.bin" -Force
    & $forge verify-system --dir $world --system 7 2>&1 | Out-Null
    if (!$LASTEXITCODE -or (Get-FileHash -LiteralPath $manifest).Hash -ne $original) {
        throw 'Verification accepted a substituted planet or replaced the good manifest'
    }
    & $forge plan-system --out $world --system 65536 2>&1 | Out-Null
    if (!$LASTEXITCODE) { throw 'Out-of-range system ID accepted' }
    & $forge build-core --out bad.bin --seed 0x12zz 2>&1 | Out-Null
    if (!$LASTEXITCODE) { throw 'Malformed seed accepted' }
    'bad-contract' | Set-Content -LiteralPath "$world\contracts\bad.contract.bin"
    try {
        & "$root\build-system.ps1" -SystemId 7 -SkipCompile -BinDir $bin -OutDir $world | Out-Null
        throw 'A failed parallel planet build was ignored'
    } catch {
        if ($_.Exception.Message -notlike 'Stage 2 failed for bad *') { throw }
    }
    Write-Host 'All DeepSky tests passed.'
} finally {
    if ($null -eq $prevModEnv) { Remove-Item Env:DEEPSKY_MODULES_DIR -ErrorAction SilentlyContinue }
    else { $env:DEEPSKY_MODULES_DIR = $prevModEnv }
    Pop-Location
    $resolved = (Resolve-Path -LiteralPath $scratch).Path
    if ($resolved -eq $scratch -and [IO.Path]::GetRelativePath($tempRoot, $resolved) -match '^deepsky-tests-[0-9a-f]{32}$') {
        Remove-Item -LiteralPath $resolved -Recurse -Force
    }
}
