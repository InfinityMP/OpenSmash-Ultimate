<#
.SYNOPSIS
RecompLauncher's setup step (recomplauncher.json "prepare"): the whole install, unattended.

.DESCRIPTION
RecompLauncher (https://recomplauncher.com) runs this without a window after the player picked their copy of the game
and their Switch keys. It runs tools\install_opensmash.ps1 -NoWizard with those folders, never asks anything, and
turns its steps ("[N/10] ...") and the build's percentages into the lines RecompLauncher reads:
    progress <0..1> <text>
Exit 0 when the game is built. A second run with nothing changed is quick (install_opensmash.ps1 skips the build
when nothing that goes into the game changed) and ends with "progress 1 Already built".

.PARAMETER Game
The folder with the game's files (the game, its 13.0.5 update, DLC), RecompLauncher's {input:game}.
.PARAMETER ProdKeys
.PARAMETER TitleKeys
The prod.keys and title.keys files the player picked for this game in RecompLauncher, or a folder holding both.
.PARAMETER AcceptLicense
The player ticked Microsoft's license terms for the C runtime and Windows SDK in RecompLauncher (the compiler download
needs them; RecompLauncher never ticks it for the player).
.PARAMETER DryRun
Say what would run, run nothing (tests).

.NOTES
Without -Game's folder (the launcher's rebuild after an update: recomplauncher.json "keeps_copy" leaves out the paths
and keeps the bare -Game, -ProdKeys and -TitleKeys) it builds from what dump\ already holds from the game files
(install_opensmash.ps1 -BuildAfterUpdate). The arguments are read here, not by a param block, since a flag may come
without its value.
#>
$ErrorActionPreference = 'Stop'
$Root = Split-Path -Parent $PSScriptRoot

$Game = ''; $ProdKeys = ''; $TitleKeys = ''; $AcceptLicense = $false; $DryRun = $false
$flags = @('-Game', '-ProdKeys', '-TitleKeys', '-AcceptLicense', '-DryRun')
for ($i = 0; $i -lt $args.Count; $i++) {
    $arg = [string]$args[$i]
    # (a flag's value, unless the launcher left it out: then the next is a flag, or there is none)
    $value = $null
    if ($i + 1 -lt $args.Count -and $flags -notcontains [string]$args[$i + 1]) { $value = [string]$args[$i + 1] }
    switch ($arg) {
        '-Game' { if ($null -ne $value) { $Game = $value; $i++ } }
        '-ProdKeys' { if ($null -ne $value) { $ProdKeys = $value; $i++ } }
        '-TitleKeys' { if ($null -ne $value) { $TitleKeys = $value; $i++ } }
        '-AcceptLicense' { $AcceptLicense = $true }
        '-DryRun' { $DryRun = $true }
        default { [Console]::Error.WriteLine("recomplauncher_prepare.ps1: unknown argument $arg"); exit 2 }
    }
}
$rebuild = -not $Game
if (-not $rebuild -and -not $ProdKeys) { [Console]::Error.WriteLine('recomplauncher_prepare.ps1: -Game needs -ProdKeys'); exit 2 }

function Test-GameRead {
    <# What install_opensmash.ps1's Test-GamePrepared checks: the game files were read into dump\ already. #>
    $dump = Join-Path $Root 'dump'
    foreach ($f in @('exefs\main', 'exefs\main.npdm', 'exefs\rtld', 'exefs\sdk', 'exefs\subsdk0', 'modules\romfs.cfg')) {
        if (-not (Test-Path -LiteralPath (Join-Path $dump $f) -PathType Leaf)) { return $false }
    }
    return ((Test-Path -LiteralPath (Join-Path $dump 'modules\aoc.cfg')) -or (Test-Path -LiteralPath (Join-Path $dump 'modules\aoc.none')))
}
$again = 'The game could not be rebuilt from what it read before. Press Set up again in Infinity Launcher and choose the game files.'

function Say([double]$Fraction, [string]$Text) {
    $f = [Math]::Min(1.0, [Math]::Max(0.0, $Fraction))
    [Console]::Out.WriteLine(('progress {0} {1}' -f $f.ToString('0.###', [Globalization.CultureInfo]::InvariantCulture), $Text))
    [Console]::Out.Flush()
}

# install_opensmash.ps1 wants one folder with prod.keys and title.keys: RecompLauncher may give two files.
$keys = $ProdKeys
if ($ProdKeys -and (Test-Path -LiteralPath $ProdKeys -PathType Leaf)) {
    $keys = Join-Path $Root 'dump\recomplauncher_keys'
    New-Item -ItemType Directory -Force -Path $keys | Out-Null
    Copy-Item -LiteralPath $ProdKeys -Destination (Join-Path $keys 'prod.keys') -Force
    if ($TitleKeys) {
        $title = if (Test-Path -LiteralPath $TitleKeys -PathType Leaf) { $TitleKeys } else { Join-Path $TitleKeys 'title.keys' }
        if (Test-Path -LiteralPath $title) { Copy-Item -LiteralPath $title -Destination (Join-Path $keys 'title.keys') -Force }
    }
}

$install = @('-NoProfile', '-ExecutionPolicy', 'Bypass', '-File', (Join-Path $Root 'tools\install_opensmash.ps1'))
if ($rebuild) { $install += @('-NoWizard', '-BuildAfterUpdate') }
else { $install += @('-NoWizard', '-NoUpdate', '-Game', $Game, '-Keys', $keys, '-NoFirmware') }
if ($AcceptLicense) { $install += '-AcceptLicense' }
if ($DryRun) { $install += '-DryRun' }

# The launcher counts the game as set up once build\infinity_ready.txt is there (recomplauncher.json "done", the same
# on Linux): gone until this build succeeds.
$ready = Join-Path $Root 'build\infinity_ready.txt'
if (-not $DryRun) { Remove-Item -LiteralPath $ready -Force -ErrorAction SilentlyContinue }
if ($rebuild -and -not (Test-GameRead)) { [Console]::Error.WriteLine($again); exit 3 }

# Each install step's share of the whole (the build, step 9, is most of the time).
$start = @{ 1 = 0.0; 2 = 0.01; 3 = 0.02; 4 = 0.05; 5 = 0.12; 6 = 0.13; 7 = 0.14; 8 = 0.25; 9 = 0.26; 10 = 0.99 }
$step = 0; $built = $false; $nothing = $false
Say 0 'Starting the OpenSmash setup'
$env:PYTHONUNBUFFERED = '1'
$ErrorActionPreference = 'Continue'   # (the install's stderr lines must not stop this script: PowerShell 5.1 wraps them as errors)
& powershell.exe @install 2>&1 | ForEach-Object {
    $line = [string]$_
    if ($line -match '^\[(\d+)/10\]\s*(.+)$') {
        $step = [int]$Matches[1]
        Say $start[$step] $Matches[2].Trim()
    } elseif ($step -eq 9 -and $line -match '(\d{1,3})%') {
        $pct = [int]$Matches[1]
        if ($pct -le 100) { Say (0.26 + 0.72 * $pct / 100) ('Building the game: ' + $line.Trim()) }
    }
    if ($line -match 'nothing that goes into the game changed') { $nothing = $true }
    # (everything else goes to the launcher's log, unchanged)
    [Console]::Error.WriteLine($line)
}
$code = $LASTEXITCODE
if ($code -ne 0) {
    if ($rebuild) { [Console]::Error.WriteLine($again) }   # (with the marker gone, Set up asks for the game files)
    exit $code
}
if (-not $DryRun) {
    New-Item -ItemType Directory -Force -Path (Split-Path -Parent $ready) | Out-Null
    [IO.File]::WriteAllText($ready, (Get-Date).ToUniversalTime().ToString('yyyy-MM-ddTHH:mm:ssZ') + "`n")
}
Say 1 $(if ($nothing) { 'Already built' } else { 'Done' })
exit 0
