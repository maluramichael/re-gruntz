# gruntz.exe auf dem XP-Testrechner starten, Bild und Log holen, alles wieder abräumen.
#   pwsh -File tools/run-xp.ps1 [-Seconds 10] ["-ExtraArgs:-level 13"] [-Shots "a.bmp,b.bmp"]
# (-ExtraArgs mit Doppelpunkt: ein Wert, der mit '-' beginnt, gilt bei pwsh -File sonst als neuer Parameter.)
# Steuert den Rechner über xpctl (eigenes Werkzeug), Angaben aus .local/machine.json (tools/machine.ps1).
# Holt das xpctl-Lock, bricht ab, wenn der Rechner belegt ist oder dort ein Spiel vorne läuft.
# Die Exe liegt während des Laufs als re-gruntz.exe im Spielverzeichnis, GRUNTZ.EXE bleibt unangetastet.
# Zwei Bilder: das eigene der Engine (-shot, exakt) und ein Bildschirmfoto des Rechners (zeigt das Fenster).
# -Shots: weitere Bilder, die die Engine im Spielverzeichnis ablegt (z. B. per -script ...shot,a.bmp); werden geholt,
# als xp-<zeit>-<name>.png gespeichert und auf dem Rechner wieder gelöscht. Das Skript ohne Anführungszeichen
# schreiben (',' statt Leerzeichen), der Aufruf läuft dort über cmd.exe.
param([int]$Seconds = 10, [string]$ExtraArgs = "", [string]$Shots = "")
$ErrorActionPreference = "Stop"
# Vor $shotDir auswerten und anders benennen: PowerShell unterscheidet Variablen nicht nach Groß/klein.
$extraShots = @($Shots -split "," | ForEach-Object { $_.Trim() } | Where-Object { $_ -match "^[A-Za-z0-9_.-]+\.bmp$" })
$repo = Split-Path -Parent $PSScriptRoot
. (Join-Path $PSScriptRoot "machine.ps1")
$cfg = Get-MachineConfig $repo
$game = $cfg.xp_game_dir
$exe = Join-Path $repo ".local/bin/gruntz.exe"
$shotDir = $cfg.screenshots
$env:PYTHONIOENCODING = "utf-8"
function Save-Png([string]$bmp, [string]$png) {
	Add-Type -AssemblyName System.Drawing
	$img = [System.Drawing.Image]::FromFile($bmp)
	$img.Save($png, [System.Drawing.Imaging.ImageFormat]::Png)
	$img.Dispose()
}
function Invoke-Xpctl([string[]]$a) { & uv run --no-project python $cfg.xpctl --host $cfg.xp_host @a }

if (-not (Test-Path $exe)) { throw "erst bauen: pwsh -File tools/build.ps1" }
Invoke-Xpctl @("lock", $cfg.xp_lock, "--minutes", "10")
if ($LASTEXITCODE -ne 0) { throw "XP-Rechner belegt (Lock), später erneut" }
try {
	$ps = Invoke-Xpctl @("ps") | Out-String
	if ($ps -match "(?i)gruntz\.exe|speed\.exe") { throw "auf dem XP-Rechner läuft schon ein Spiel" }
	New-Item -ItemType Directory -Force $shotDir | Out-Null
	$stamp = Get-Date -Format "yyyyMMdd-HHmmss"
	Invoke-Xpctl @("put", $exe, "$game/re-gruntz.exe") | Select-Object -Last 1
	try {
		Invoke-Xpctl @("run", "--detach", "--cwd", $game, "`"$game/re-gruntz.exe`" -quit $($Seconds + 10) -shot $game/re-gruntz-shot.bmp -shot-at $([Math]::Max(1, $Seconds - 3)) $ExtraArgs") | Select-Object -Last 1
		Start-Sleep -Seconds $Seconds
		Invoke-Xpctl @("shot", "--out", (Join-Path $shotDir "xp-$stamp-bildschirm.png")) | Select-Object -Last 1
		$bmp = Join-Path $repo ".local/xp-shot.bmp"
		Invoke-Xpctl @("get", "$game/re-gruntz-shot.bmp", $bmp) | Select-Object -Last 1
		if (Test-Path $bmp) { Save-Png $bmp (Join-Path $shotDir "xp-$stamp-engine.png") }
		foreach ($s in $extraShots) {
			$local = Join-Path $repo ".local/xp-$s"
			if (Test-Path $local) { Remove-Item $local }
			Invoke-Xpctl @("get", "$game/$s", $local) | Select-Object -Last 1
			if (Test-Path $local) { Save-Png $local (Join-Path $shotDir ("xp-$stamp-" + [IO.Path]::GetFileNameWithoutExtension($s) + ".png")) }
		}
		$log = Join-Path $repo ".local/gruntz-xp.log"
		Invoke-Xpctl @("get", "$game/gruntz.log", $log) | Select-Object -Last 1
		Get-Content $log
		Write-Host "Bilder: $shotDir/xp-$stamp-*.png"
	}
	finally {
		Invoke-Xpctl @("kill", "re-gruntz.exe") 2>$null | Out-Null
		Start-Sleep -Seconds 2
		foreach ($f in @("re-gruntz.exe", "gruntz.log", "re-gruntz-shot.bmp") + $extraShots) { Invoke-Xpctl @("rm", "$game/$f") 2>$null | Out-Null }
	}
}
finally {
	Invoke-Xpctl @("unlock", $cfg.xp_lock) | Out-Null
}
