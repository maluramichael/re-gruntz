# gruntz.exe auf usagi (XP) starten, Bild und Log holen, alles wieder abräumen.
#   pwsh -File tools/run-usagi.ps1 [-Seconds 10] [-ExtraArgs "-level 13"]
# Holt das xpctl-Lock private-re-gruntz, bricht ab, wenn usagi belegt ist oder dort ein Spiel vorne läuft.
# Die Exe liegt während des Laufs als re-gruntz.exe im Spielverzeichnis, GRUNTZ.EXE bleibt unangetastet.
# Zwei Bilder: das eigene der Engine (-shot, exakt) und ein Bildschirmfoto von usagi (zeigt das Fenster).
param([int]$Seconds = 10, [string]$ExtraArgs = "")
$ErrorActionPreference = "Stop"
$repo = Split-Path -Parent $PSScriptRoot
$xpctl = "D:/development/projects/homelab/xpctl/client/xpctl.py"
$game = "C:/Games/Gruntz"
$exe = Join-Path $repo ".local/bin/gruntz.exe"
$shots = Join-Path $env:USERPROFILE ".claude/screenshots/re-gruntz/3254"
$env:PYTHONIOENCODING = "utf-8"
function Invoke-Xpctl([string[]]$a) { & uv run --no-project python $xpctl --host 192.168.2.20 @a }

if (-not (Test-Path $exe)) { throw "erst bauen: pwsh -File tools/build.ps1" }
Invoke-Xpctl @("lock", "private-re-gruntz", "--minutes", "10")
if ($LASTEXITCODE -ne 0) { throw "usagi belegt (Lock), später erneut" }
try {
	$ps = Invoke-Xpctl @("ps") | Out-String
	if ($ps -match "(?i)gruntz\.exe|speed\.exe") { throw "auf usagi läuft schon ein Spiel (Gruntz oder NFSU)" }
	New-Item -ItemType Directory -Force $shots | Out-Null
	$stamp = Get-Date -Format "yyyyMMdd-HHmmss"
	Invoke-Xpctl @("put", $exe, "$game/re-gruntz.exe") | Select-Object -Last 1
	try {
		Invoke-Xpctl @("run", "--detach", "--cwd", $game, "`"$game/re-gruntz.exe`" -quit $($Seconds + 10) -shot $game/re-gruntz-shot.bmp -shot-at $([Math]::Max(1, $Seconds - 3)) $ExtraArgs") | Select-Object -Last 1
		Start-Sleep -Seconds $Seconds
		$screen = Join-Path $shots "usagi-$stamp-bildschirm.png"
		Invoke-Xpctl @("shot", "--out", $screen) | Select-Object -Last 1
		$bmp = Join-Path $repo ".local/usagi-shot.bmp"
		Invoke-Xpctl @("get", "$game/re-gruntz-shot.bmp", $bmp) | Select-Object -Last 1
		if (Test-Path $bmp) {
			Add-Type -AssemblyName System.Drawing
			$img = [System.Drawing.Image]::FromFile($bmp)
			$img.Save((Join-Path $shots "usagi-$stamp-engine.png"), [System.Drawing.Imaging.ImageFormat]::Png)
			$img.Dispose()
		}
		$log = Join-Path $repo ".local/gruntz-usagi.log"
		Invoke-Xpctl @("get", "$game/gruntz.log", $log) | Select-Object -Last 1
		Get-Content $log
		Write-Host "Bilder: $shots/usagi-$stamp-*.png"
	}
	finally {
		Invoke-Xpctl @("kill", "re-gruntz.exe") 2>$null | Out-Null
		Start-Sleep -Seconds 2
		foreach ($f in "re-gruntz.exe", "gruntz.log", "re-gruntz-shot.bmp") { Invoke-Xpctl @("rm", "$game/$f") 2>$null | Out-Null }
	}
}
finally {
	Invoke-Xpctl @("unlock", "private-re-gruntz") | Out-Null
}
