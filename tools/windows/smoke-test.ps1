# smoke-test.ps1 -- PatternFab's Windows install tree, run as a user's machine
# would run it: nothing on PATH but Windows's own folders. It says its
# version, patternfab-cli makes a stamp of the sample, the window
# opens and stays open, and it carries the licenses and its icon.
#
#   pwsh tools/windows/smoke-test.ps1 INSTALLED [OPENGL_DIR]
#
# INSTALLED is the tree (bin, share). OPENGL_DIR, if given, holds Mesa's
# opengl32.dll and libgallium_wgl.dll: the runner's own OpenGL is too old for
# VTK, so they go beside PatternFab.exe for the window's check and are taken
# away after it.
param(
    [Parameter(Mandatory = $true)][string]$Installed,
    [string]$OpenGL = ""
)
$ErrorActionPreference = "Stop"
$here = Split-Path -Parent (Split-Path -Parent $PSScriptRoot)
$root = (Resolve-Path $Installed).Path
$bin = Join-Path $root "bin"

function Fail([string]$why) {
    Write-Host "FAIL: $why"
    exit 1
}

$env:PATH = "$env:SystemRoot\system32;$env:SystemRoot;$env:SystemRoot\System32\Wbem"

# Piped, so PowerShell waits for it: PatternFab.exe is a window's program.
$version = & (Join-Path $bin "PatternFab.exe") --version | Out-String
if (-not ($version -match "^PatternFab \d")) { Fail "--version said '$version' (exit $LASTEXITCODE)" }
Write-Host "ok: $($version.Trim())"

foreach ($file in @("$root\share\doc\patternfab\NOTICE", "$root\share\doc\patternfab\LICENSE",
                    "$root\share\doc\patternfab\licenses\MIT.txt",
                    "$bin\platforms\qwindows.dll", "$bin\iconengines\qsvgicon.dll",
                    "$bin\imageformats\qsvg.dll")) {
    if (-not (Test-Path $file)) { Fail "not installed: $file" }
}
Write-Host "ok: the licenses and Qt's plugins are in place"

# Windows draws PatternFab's icon, not the blank one it gives a program
# without one (patternfab-cli.exe has none).
. (Join-Path $PSScriptRoot "icon.ps1")
$icon = IconPicture (Join-Path $bin "PatternFab.exe")
if (SamePicture $icon (IconPicture (Join-Path $bin "patternfab-cli.exe"))) { Fail "PatternFab.exe has no icon of its own" }
Write-Host "ok: PatternFab.exe carries its icon"

$made = Join-Path $env:RUNNER_TEMP "patternfab-made"
$said = & (Join-Path $bin "patternfab-cli.exe") "$root\share\patternfab\examples\sample_pattern.json" $made | Out-String
if ($LASTEXITCODE -ne 0 -or -not ($said -match "Pipeline OK")) { Write-Host $said; Fail "patternfab-cli ended with $LASTEXITCODE" }
foreach ($file in @("pattern.stl", "pattern.svg", "pattern.dxf", "pattern.png")) {
    if (-not (Test-Path "$made\$file") -or (Get-Item "$made\$file").Length -lt 1000) { Fail "patternfab-cli made no $file" }
}
Write-Host "ok: patternfab-cli makes a stamp, a drawing and a print of the sample"

# The window: a missing DLL or Qt plugin ends the program at once.
$placed = @()
if ($OpenGL) {
    foreach ($dll in @("opengl32.dll", "libgallium_wgl.dll")) {
        Copy-Item (Join-Path $OpenGL $dll) $bin
        $placed += (Join-Path $bin $dll)
    }
    $env:GALLIUM_DRIVER = "llvmpipe"
}
try {
    $window = Start-Process -FilePath (Join-Path $bin "PatternFab.exe") -PassThru
    Start-Sleep -Seconds 15
    if ($window.HasExited) { Fail "the window ended by itself (exit $($window.ExitCode))" }
    $window.Refresh()
    if (-not ($window.MainWindowTitle -match "PatternFab")) { Fail "no PatternFab window (title '$($window.MainWindowTitle)')" }
    Stop-Process -Id $window.Id -Force
    # Ended, so its DLLs are let go before they are taken away below.
    $window.WaitForExit()
    Write-Host "ok: the window opened and stayed open for 15 s"
} finally {
    foreach ($dll in $placed) { Remove-Item -Force $dll }
}
