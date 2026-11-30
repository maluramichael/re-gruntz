# Holt die Spieldaten (Archive und Schriften einer installierten Fassung) per scp nach .local/game.
#   pwsh -File tools/fetch-game.ps1
# Quelle aus .local/machine.json ("game_source": "<host>:<verzeichnis>"). Ohne scp-Quelle die Dateien
# GRUNTZ.REZ, GRUNTZ.VRZ, GRUNTZ.ZZZ (Patch 1.01, falls vorhanden) und *.FNT von Hand nach .local/game kopieren.
# Exes und DLLs der Installation braucht die Engine nicht.
$ErrorActionPreference = "Stop"
$repo = Split-Path -Parent $PSScriptRoot
. (Join-Path $PSScriptRoot "machine.ps1")
$cfg = Get-MachineConfig $repo
$local = Join-Path $repo ".local/game"
New-Item -ItemType Directory -Force $local | Out-Null
$hostPart, $dir = $cfg.game_source -split ":", 2
foreach ($f in "GRUNTZ.REZ", "GRUNTZ.VRZ", "GRUNTZ.ZZZ", "LARGE.FNT", "MEDIUM.FNT", "SMALL.FNT", "TINY.FNT") {
	$dst = Join-Path $local $f
	if (Test-Path $dst) { continue }
	scp "${hostPart}:`"$dir/$f`"" $dst
	if ($LASTEXITCODE -ne 0) { throw "nicht geholt: $f" }
}
Write-Host "Spieldaten in $local"
