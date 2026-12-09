# Baut gruntz.exe, gruntz_test.exe, re-gruntz-setup.exe und re-gruntz-launcher.exe (Release, Win32, v141_xp) nach .local/bin und lässt den
# Test laufen. -Version setzt die Versionsnummer im Setup (docs/installer.md), sonst gilt die zuletzt gesetzte.
#   pwsh -File tools/build.ps1 [-NoTest] [-Game <spielverzeichnis>] [-Version 0.1.0] [-BuildTimeout 1800] [-TestTimeout 2400]
# Build und Testlauf haben ein äußeres Zeitlimit in Sekunden: danach endet der ganze Prozessbaum, beim Test mit dem
# Namen des hängenden Falls. Das Limit des Testlaufs liegt über der Zeitgrenze je Fall (tests/main.cpp, 1800 s).
# Braucht Visual Studio 2022 mit "MSVC v141 x86/x64 (14.16)" und "C++ Windows XP Support for VS 2017 (v141)".
param([switch]$NoTest, [string]$Game = "", [string]$Version = "", [int]$BuildTimeout = 1800, [int]$TestTimeout = 2400)
$ErrorActionPreference = "Stop"
# Startet ein Programm und bricht nach $Seconds samt Kindprozessen ab. -Lines liest die Ausgabe mit und merkt sich den
# letzten Testfall ("== name"). Nicht für den Build: weiterlebende MSBuild-Knoten erben die Leitung, sie endet nie.
function Invoke-Limited([string]$What, [int]$Seconds, [string]$File, [string[]]$Arguments, [switch]$Lines) {
	$info = [Diagnostics.ProcessStartInfo]::new($File)
	foreach ($a in $Arguments) { $info.ArgumentList.Add($a) }
	$info.WorkingDirectory = (Get-Location).ProviderPath
	if ($Lines) { $info.RedirectStandardOutput = $true; $info.StandardOutputEncoding = [Text.Encoding]::UTF8 }
	$watch = [Diagnostics.Stopwatch]::StartNew()
	$process = [Diagnostics.Process]::Start($info)
	$last = ""
	$read = if ($Lines) { $process.StandardOutput.ReadLineAsync() }
	try {
		while ($read -or -not $process.HasExited) {
			if ($watch.Elapsed.TotalSeconds -ge $Seconds) {
				$process.Kill($true)
				throw "$What nach $Seconds s abgebrochen (äußeres Zeitlimit)$(if ($last) { ", hängt in: $last" })"
			}
			if (-not $read) { $null = $process.WaitForExit(500); continue }
			if (-not $read.Wait(500)) { continue }
			if ($null -eq $read.Result) { $read = $null; continue }
			Write-Host $read.Result
			if ($read.Result.StartsWith("== ")) { $last = $read.Result.Substring(3) }
			$read = $process.StandardOutput.ReadLineAsync()
		}
	}
	finally { if (-not $process.HasExited) { $process.Kill($true) } }   # auch bei Strg+C
	if ($process.ExitCode -eq 124 -and $last) { throw "$What`: Zeitgrenze je Fall überschritten in $last" }
	if ($process.ExitCode -ne 0) { throw "$What fehlgeschlagen, Exitcode $($process.ExitCode)" }
}
$repo = Split-Path -Parent $PSScriptRoot
# common/ ist eine eingebettete Kopie aus dem Playbook und darf hier nicht geändert werden.
pwsh -NoProfile -File (Join-Path $repo "tools/sync-common.ps1") -Check
if ($LASTEXITCODE -ne 0) { throw "common/ weicht vom Playbook ab" }
& (Join-Path $PSScriptRoot "check-names.ps1")  # gleiche Typnamen in zwei Headern brechen ab (HANDBUCH.md Abschnitt 17)
# Spieldaten: eigene .local/game, sonst die des Hauptarbeitsbaums (Worktrees haben keine Kopie).
if (-not $Game) {
	$Game = Join-Path $repo ".local/game"
	if (-not (Test-Path $Game)) {
		$common = git -C $repo rev-parse --path-format=absolute --git-common-dir
		$Game = Join-Path (Split-Path -Parent $common) ".local/game"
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
Invoke-Limited "Build" $BuildTimeout "cmake" @("--build", $build, "--config", "Release", "--", "/nologo", "/v:minimal", "/p:XPDeprecationWarning=false")

New-Item -ItemType Directory -Force $bin | Out-Null
foreach ($exe in "app/Release/gruntz.exe", "tests/Release/gruntz_test.exe", "setup/Release/re-gruntz-setup.exe", "launcher/Release/re-gruntz-launcher.exe") {
	# Läuft die Exe gerade (z. B. über die Desktop-Verknüpfung aus tools/desktop-link.ps1), ist sie gesperrt.
	try { Copy-Item (Join-Path $build $exe) $bin -Force }
	catch { throw "$(Split-Path -Leaf $exe) läuft gerade und ist gesperrt: schließen, dann neu bauen" }
}
# Routen des Schaufensters (-showcase) liegen neben der Exe.
Copy-Item (Join-Path $repo "routes") $bin -Recurse -Force
Write-Host "gebaut: $bin/gruntz.exe, $bin/gruntz_test.exe, $bin/re-gruntz-setup.exe, $bin/re-gruntz-launcher.exe"

if (-not $NoTest) {
	$env:GRUNTZ_BACKGROUND = "1"  # Test immer im Hintergrundmodus (HANDBUCH.md Abschnitt 18)
	Invoke-Limited "gruntz_test" $TestTimeout (Join-Path $bin "gruntz_test.exe") @($Game) -Lines
}
