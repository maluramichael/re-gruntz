# Holt die Spieldaten (Fassung 1.01) von vault nach .local/game, nur die Archive und Schriften.
#   pwsh -File tools/fetch-game.ps1
# Exes, DLLs und dgVoodoo-Dateien der Installation bleiben auf vault, die Engine braucht sie nicht.
$ErrorActionPreference = "Stop"
$repo = Split-Path -Parent $PSScriptRoot
$local = Join-Path $repo ".local/game"
$remote = "/tank/games/pc/Gruntz (1999)/Installed/Gruntz"
New-Item -ItemType Directory -Force $local | Out-Null
foreach ($f in "GRUNTZ.REZ", "GRUNTZ.VRZ", "GRUNTZ.ZZZ", "LARGE.FNT", "MEDIUM.FNT", "SMALL.FNT", "TINY.FNT") {
	$dst = Join-Path $local $f
	if (Test-Path $dst) { continue }
	scp "vault:`"$remote/$f`"" $dst
	if ($LASTEXITCODE -ne 0) { throw "nicht geholt: $f" }
}
Write-Host "Spieldaten in $local"
