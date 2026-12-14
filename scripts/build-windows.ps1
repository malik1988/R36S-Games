<#
.SYNOPSIS
  Build the native Windows (.exe) version of the R36S ports games.

.DESCRIPTION
  Uses CMake + vcpkg manifest mode (each game's vcpkg.json installs SDL2).
  No arguments  : build every game under src\.
  Game names    : build only those games, e.g.  build-windows.cmd tetris poker
  Paths         : a game folder, the repo root, or any file inside a game
                  (used when dragging items onto build-windows.cmd).

.EXAMPLE
  .\build-windows.ps1
  .\build-windows.ps1 tetris
  .\build-windows.ps1 -DryRun
#>
[CmdletBinding()]
param(
    [Parameter(ValueFromRemainingArguments = $true)]
    [string[]]$Inputs,
    [switch]$DryRun
)

$ErrorActionPreference = 'Stop'
$Root = (Resolve-Path (Join-Path $PSScriptRoot '..')).Path

function Write-Step([string]$Message) { Write-Host "==> $Message" -ForegroundColor Cyan }
function Write-Ok([string]$Message) { Write-Host "    $Message" -ForegroundColor Green }
function Write-Warn2([string]$Message) { Write-Host "    $Message" -ForegroundColor Yellow }

# --- Discover games ---------------------------------------------------------
$games = @()
Get-ChildItem -LiteralPath (Join-Path $Root 'src') -Directory | ForEach-Object {
    if (Test-Path (Join-Path $_.FullName 'vcpkg.json')) { $games += $_.Name }
}
if ($games.Count -eq 0) {
    Write-Host 'ERROR: no games with vcpkg.json found under src\' -ForegroundColor Red
    exit 1
}

$selected = New-Object System.Collections.Generic.List[string]
if (-not $Inputs -or $Inputs.Count -eq 0) {
    $selected.AddRange([string[]]$games)
} else {
    foreach ($raw in $Inputs) {
        if ([string]::IsNullOrWhiteSpace($raw)) { continue }
        $inputPath = $raw.Trim('"')
        $matched = $null
        if (Test-Path -LiteralPath $inputPath) {
            $full = (Resolve-Path -LiteralPath $inputPath).Path
            if ((Get-Item -LiteralPath $full).PSIsContainer -and (Test-Path (Join-Path $full 'vcpkg.json'))) {
                $matched = (Split-Path -Leaf $full)
            } else {
                foreach ($g in $games) {
                    $gdir = (Join-Path $Root "src\$g").ToLower()
                    if ($full.ToLower().StartsWith($gdir)) { $matched = $g; break }
                }
            }
        } else {
            foreach ($g in $games) {
                if ($g -ieq $inputPath) { $matched = $g; break }
            }
        }
        if ($matched) {
            if (-not $selected.Contains($matched)) { $selected.Add($matched) }
        } else {
            Write-Warn2 "Ignored (not a game folder or game name): $raw"
        }
    }
}
if ($selected.Count -eq 0) {
    Write-Host ("ERROR: nothing to build. Available games: " + ($games -join ', ')) -ForegroundColor Red
    exit 1
}

# --- Locate vcpkg -----------------------------------------------------------
$vcpkgRoot = $env:VCPKG_ROOT
if (-not $vcpkgRoot -or -not (Test-Path (Join-Path $vcpkgRoot 'scripts\buildsystems\vcpkg.cmake'))) {
    $vcpkgRoot = $null
    foreach ($candidate in @('D:\Projects\vcpkg', 'C:\vcpkg', (Join-Path $env:USERPROFILE 'vcpkg'))) {
        if (Test-Path (Join-Path $candidate 'scripts\buildsystems\vcpkg.cmake')) {
            $vcpkgRoot = $candidate
            break
        }
    }
}
if (-not $vcpkgRoot) {
    Write-Host 'ERROR: vcpkg not found. Set VCPKG_ROOT to your vcpkg checkout.' -ForegroundColor Red
    exit 1
}
$toolchain = Join-Path $vcpkgRoot 'scripts\buildsystems\vcpkg.cmake'

# --- Locate CMake -----------------------------------------------------------
$cmake = $env:CMAKE
if (-not $cmake -or -not (Test-Path $cmake)) {
    $cmd = Get-Command cmake -ErrorAction SilentlyContinue
    if ($cmd) { $cmake = $cmd.Source }
}
$vsInfo = $null
$vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
if (Test-Path $vswhere) {
    $vsJson = & $vswhere -all -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -format json 2>$null
    if ($vsJson) {
        $vsList = $vsJson | ConvertFrom-Json
        $vsInfo = $vsList | Sort-Object installationVersion -Descending | Select-Object -First 1
    }
}
if (-not $cmake -and $vsInfo) {
    $bundled = Join-Path $vsInfo.installationPath 'Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe'
    if (Test-Path $bundled) { $cmake = $bundled }
}
if (-not $cmake) {
    Write-Host 'ERROR: cmake not found (PATH or Visual Studio bundled CMake).' -ForegroundColor Red
    exit 1
}

# --- Generator / platform / triplet ----------------------------------------
$generator = $env:CMAKE_GENERATOR
if (-not $generator -and $vsInfo) {
    $major = [int]($vsInfo.installationVersion.Split('.')[0])
    if ($major -ge 18) { $generator = 'Visual Studio 18 2026' }
    elseif ($major -eq 17) { $generator = 'Visual Studio 17 2022' }
}
$arch = if ($env:CMAKE_GENERATOR_PLATFORM) { $env:CMAKE_GENERATOR_PLATFORM } else { 'x64' }
$triplet = if ($env:VCPKG_TARGET_TRIPLET) { $env:VCPKG_TARGET_TRIPLET } else { 'x64-windows' }

Write-Host "repo   : $Root"
Write-Host "vcpkg  : $vcpkgRoot"
Write-Host "cmake  : $cmake"
if ($generator) { Write-Host "gen    : $generator / $arch" } else { Write-Host "gen    : (cmake default) / $arch" }
Write-Host "triplet: $triplet"
if ($DryRun) { Write-Host '[dry-run] commands are printed only' -ForegroundColor Yellow }

$failed = @()
foreach ($game in $selected) {
    $srcDir = Join-Path $Root "src\$game"
    $buildDir = Join-Path $srcDir 'build-windows'
    Write-Step "building $game"
    $cfgArgs = @('-S', $srcDir, '-B', $buildDir)
    if ($generator) { $cfgArgs += @('-G', $generator) }
    $cfgArgs += @('-A', $arch,
                  "-DCMAKE_TOOLCHAIN_FILE=$toolchain",
                  '-DVCPKG_MANIFEST_INSTALL=ON',
                  "-DVCPKG_TARGET_TRIPLET=$triplet")
    # A previous configure with another Visual Studio generator would make
    # CMake refuse to reuse the cache; clear it so the build just works.
    $cacheFile = Join-Path $buildDir 'CMakeCache.txt'
    if ($generator -and (Test-Path -LiteralPath $cacheFile)) {
        $cachedGen = Select-String -LiteralPath $cacheFile -Pattern '^CMAKE_GENERATOR:INTERNAL=(.*)$' |
            Select-Object -First 1
        if ($cachedGen -and $cachedGen.Matches[0].Groups[1].Value.Trim() -ne $generator) {
            Write-Warn2 "generator changed ($($cachedGen.Matches[0].Groups[1].Value.Trim()) -> $generator); cleaning $buildDir"
            if (-not $DryRun) { Remove-Item -LiteralPath $buildDir -Recurse -Force }
        }
    }
    $bldArgs = @('--build', $buildDir, '--config', 'Release', '--parallel')
    if ($DryRun) {
        Write-Host ("  & `"$cmake`" " + (($cfgArgs | ForEach-Object { if ($_ -match '\s') { "`"$_`"" } else { $_ } }) -join ' '))
        Write-Host ("  & `"$cmake`" " + ($bldArgs -join ' '))
        continue
    }
    & $cmake @cfgArgs
    if ($LASTEXITCODE -ne 0) {
        Write-Host "ERROR: configure failed for $game (exit $LASTEXITCODE)" -ForegroundColor Red
        $failed += $game
        continue
    }
    & $cmake @bldArgs
    if ($LASTEXITCODE -ne 0) {
        Write-Host "ERROR: build failed for $game (exit $LASTEXITCODE)" -ForegroundColor Red
        $failed += $game
        continue
    }
    $exes = @(Get-ChildItem -Path (Join-Path $buildDir 'Release\*.exe') -ErrorAction SilentlyContinue)
    if ($exes.Count -eq 0) {
        Write-Warn2 "built, but no .exe in $buildDir\Release"
    } else {
        foreach ($exe in $exes) { Write-Ok "exe: $($exe.FullName)" }
    }
}

if ($failed.Count -gt 0) {
    Write-Host ("FAILED: " + ($failed -join ', ')) -ForegroundColor Red
    exit 1
}
Write-Host "build-windows: $($selected.Count) game(s) OK" -ForegroundColor Green
exit 0
