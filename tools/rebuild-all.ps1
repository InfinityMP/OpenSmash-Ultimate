param(
    [int]$Jobs = 0
)
# Builds the game again (build\ssbu.exe) from the folders the last build saved. (It also rebuilt OpenSmash's launcher,
# OpenSmash.exe: not in this fork, whose game Infinity Launcher starts.)

$ErrorActionPreference = "Stop"
$Root = Split-Path -Parent $PSScriptRoot
$GameBuild = Join-Path $Root "tools\build_game.py"

if (-not (Test-Path -LiteralPath $GameBuild)) { throw "Game build script not found: $GameBuild" }

$python = @(
    (Join-Path $Root "deps\venv\Scripts\python.exe"),
    (Join-Path $Root "deps\python\python.exe")
) | Where-Object { Test-Path -LiteralPath $_ } | Select-Object -First 1
if (-not $python) {
    foreach ($name in @("python3", "python")) {
        $command = Get-Command $name -ErrorAction SilentlyContinue
        if ($command) { $python = $command.Source; break }
    }
}
if (-not $python) { throw "Python 3.10 or newer was not found. Run the setup first." }

# (SSBU_GAME_CHECK_PATH, on unless 0) only a game running from THIS folder's build\ssbu.exe stops the build: an ssbu.exe
# of another install (SSBU Arena's, another OpenSmash copy) has nothing to do with it, and build_game.py ends a game of
# this folder that hangs with no window or names it (free_program). 0: any process named ssbu, as before.
$own = [System.IO.Path]::GetFullPath((Join-Path $Root "build\ssbu.exe"))
$games = @(Get-Process -Name ssbu -ErrorAction SilentlyContinue)
if ($env:SSBU_GAME_CHECK_PATH -ne '0') {
    $games = @($games | Where-Object { try { $_.Path -and ([System.IO.Path]::GetFullPath($_.Path) -eq $own) } catch { $false } })
    $games = @($games | Where-Object { $_.MainWindowHandle -ne [IntPtr]::Zero })   # (windowless: build_game.py's to end)
}
if ($games.Count -gt 0) {
    throw "The game is still running. Close it before building again."
}

Write-Output "__OPENSMASH_PHASE__:game"
# --no-input: nobody can answer a question here (a launcher reads this script's output, it has no window to type
# in): a folder build_game.py still needs and dump\build_folders.txt does not name stops it with a message saying so,
# instead of waiting forever at "Press Enter to keep the folder in [brackets]" (Discord, 2026-11-18).
$buildArgs = @("-u", $GameBuild, "--no-input")
if ($Jobs -gt 0) { $buildArgs += @("--jobs", $Jobs.ToString()) }
& $python @buildArgs
if ($LASTEXITCODE -ne 0) { throw "The game build failed ($LASTEXITCODE)." }
Write-Output "Build complete."
