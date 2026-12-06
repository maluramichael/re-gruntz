# Baut gruntz.exe, gruntz_test.exe, re-gruntz-setup.exe und re-gruntz-launcher.exe (Release, Win32, v141_xp) nach .local/bin und lässt den
# Test laufen. -Version setzt die Versionsnummer im Setup (docs/installer.md), sonst gilt die zuletzt gesetzte.
#   pwsh -File tools/build.ps1 [-NoTest] [-Game <spielverzeichnis>] [-Version 0.1.0]
# Braucht Visual Studio 2022 mit "MSVC v141 x86/x64 (14.16)" und "C++ Windows XP Support for VS 2017 (v141)".
param([switch]$NoTest, [string]$Game = "", [string]$Version = "")
$ErrorActionPreference = "Stop"
$repo = Split-Path -Parent $PSScriptRoot
# common/ ist eine eingebettete Kopie aus dem Playbook und darf hier nicht geändert werden.
pwsh -NoProfile -File (Join-Path $repo "tools/sync-common.ps1") -Check
if ($LASTEXITCODE -ne 0) { throw "common/ weicht vom Playbook ab" }
& (Join-Path $PSScriptRoot "check-names.ps1")  # gleiche Typnamen in zwei Headern brechen ab (HANDBUCH.md Abschnitt 17)
# Spieldaten: eigene .local/game, sonst die des Hauptarbeitsbaums (Worktrees haben keine Kopie).
if (-not $Game) {
	$Game = Join-Path $repo ".local/game"
	if (-not (Test-Path $Game)) {
		. (Join-Path $PSScriptRoot "machine.ps1")
		$Game = Join-Path (Get-MainWorktree $repo) ".local/game"
	}
}
$build = Join-Path $repo ".local/build"
$bin = Join-Path $repo ".local/bin"

if (-not (Test-Path (Join-Path $build "CMakeCache.txt"))) {
	cmake -S $repo -B $build -G "Visual Studio 17 2022" -A Win32 -T v141_xp
	if ($LASTEXITCODE -ne 0) { throw "CMake-Konfiguration fehlgeschlagen" }
}
if ($Version) {
	cmake -S $repo -B $build "-DGRUNTZ_VERSION=$Version" | Out-Null
	if ($LASTEXITCODE -ne 0) { throw "CMake-Konfiguration fehlgeschlagen" }
}
cmake --build $build --config Release -- /nologo /v:minimal /p:XPDeprecationWarning=false
if ($LASTEXITCODE -ne 0) { throw "Build fehlgeschlagen" }

New-Item -ItemType Directory -Force $bin | Out-Null
foreach ($exe in "app/Release/gruntz.exe", "tests/Release/gruntz_test.exe", "setup/Release/re-gruntz-setup.exe", "launcher/Release/re-gruntz-launcher.exe") {
	# Läuft die Exe gerade (z. B. über die Desktop-Verknüpfung aus tools/desktop-link.ps1), ist sie gesperrt.
	try { Copy-Item (Join-Path $build $exe) $bin -Force }
	catch { throw "$(Split-Path -Leaf $exe) läuft gerade und ist gesperrt: schließen, dann neu bauen" }
}
Write-Host "gebaut: $bin/gruntz.exe, $bin/gruntz_test.exe, $bin/re-gruntz-setup.exe, $bin/re-gruntz-launcher.exe"

if (-not $NoTest) {
	$env:GRUNTZ_BACKGROUND = "1"  # Test immer im Hintergrundmodus (HANDBUCH.md Abschnitt 18)
	& (Join-Path $bin "gruntz_test.exe") $Game
	if ($LASTEXITCODE -ne 0) { throw "gruntz_test fehlgeschlagen" }
}
