# Frisch Gebautes direkt ausprobieren: startet das Spiel an der Stelle, um die es geht (Sprung ins Level, Autopilot-Etappe),
# ohne Menü und Intro. Ohne Namen kommt die Auswahl. Die Stellen stehen in tools/try.txt.
#   pwsh -File tools/try.ps1                  Liste, Nummer eingeben
#   pwsh -File tools/try.ps1 level13          direkt starten
#   pwsh -File tools/try.ps1 level13 -Shot    unsichtbar: nach ein paar Sekunden ein Bild unter .local/shots, dann Ende
#   pwsh -File tools/try.ps1 alle             alle Stellen gleichzeitig, jede in ihrem Fenster
# Vorlage: re-sacredgold tools/try.ps1 (HANDBUCH.md Abschnitt 29).
param([string]$Name = "", [switch]$Shot, [string]$Card = "")
$ErrorActionPreference = "Stop"
$presets = [ordered]@{}
foreach ($line in Get-Content -Encoding utf8 (Join-Path $PSScriptRoot "try.txt")) {
	if (-not $line.Trim() -or $line.StartsWith("#")) { continue }
	$n, $text, $extra = $line.Split("|")
	$presets[$n] = @{ name = $n; text = $text; args = @($extra.Split(" ", [StringSplitOptions]::RemoveEmptyEntries)) }
}
if (-not $Name) {
	$i = 0
	foreach ($k in $presets.Keys) { $i++; Write-Host ("{0}  {1,-10} {2}" -f $i, $k, $presets[$k].text) }
	Write-Host "   alle       alle gleichzeitig"
	$pick = Read-Host "Nummer oder Name"
	$Name = if ($pick -match "^\d+$") { @($presets.Keys)[[int]$pick - 1] } else { $pick }
}
$repo = Split-Path -Parent $PSScriptRoot
$bin = Join-Path $repo ".local/bin"
$game = Join-Path $repo ".local/game"
function Start-Spot($spot) {
	$a = @("-data", "`"$game`"") + $spot.args
	if ($Shot) {
		$env:GRUNTZ_BACKGROUND = "1"
		$shots = Join-Path $repo ".local/shots"
		New-Item -ItemType Directory -Force $shots | Out-Null
		$file = (Join-Path $shots "try-$($spot.name).bmp").Replace('\', '/')
		$a += @("-shot", "`"$file`"", "-shot-at", "3")
	} else {
		Remove-Item env:GRUNTZ_BACKGROUND -ErrorAction SilentlyContinue
	}
	$proc = Start-Process -FilePath (Join-Path $bin "gruntz.exe") -ArgumentList $a -WorkingDirectory $bin -PassThru
	if ($Shot) {
		if (-not $proc.WaitForExit(120000)) { $proc.Kill(); throw "try: nach 120 s abgebrochen" }
		Write-Host "Bild: $file (Code $($proc.ExitCode))"
		if ($Card) {  # Belege je Karte aufheben
			$keep = Join-Path $HOME ".claude/screenshots/re-gruntz/$Card"
			New-Item -ItemType Directory -Force $keep | Out-Null
			Copy-Item $file $keep -Force
		}
	}
}
if ($Name -eq "alle") {
	foreach ($spot in $presets.Values) { Start-Spot $spot }
	return
}
if (-not $presets.Contains($Name)) { throw "try: unbekannte Stelle '$Name' (Liste: pwsh -File tools/try.ps1)" }
Start-Spot $presets[$Name]
