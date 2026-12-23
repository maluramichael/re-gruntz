# Draws the box front of the launcher without game data (launcher/art/title.png): our own picture, no assets and no
# characters of Gruntz. A board of earth tiles with a beach ball and a shovel. The result lies in the repo, so the build
# does not depend on the machine.
#   pwsh -File tools/make-launcher-art.ps1 [-Out launcher/art/title.png]
# The front crops the picture: the closed box shows most of it, the open box a narrow slice from the middle, the name
# stands at the top and the Play button covers the bottom right.
param([string]$Out = "")
$ErrorActionPreference = "Stop"
Add-Type -AssemblyName System.Drawing
if (-not $Out) { $Out = Join-Path (Split-Path -Parent $PSScriptRoot) "launcher/art/title.png" }

function Get-Color([int]$rgb) { [System.Drawing.Color]::FromArgb(255, ($rgb -shr 16) -band 255, ($rgb -shr 8) -band 255, $rgb -band 255) }
function Get-Brush([int]$rgb) { [System.Drawing.SolidBrush]::new((Get-Color $rgb)) }
function Get-Pen([int]$rgb, [float]$width) {
	$pen = [System.Drawing.Pen]::new((Get-Color $rgb), $width)
	$pen.StartCap = $pen.EndCap = [System.Drawing.Drawing2D.LineCap]::Round
	$pen.LineJoin = [System.Drawing.Drawing2D.LineJoin]::Round
	return $pen
}

$w = 480; $h = 590
$bmp = [System.Drawing.Bitmap]::new($w, $h, [System.Drawing.Imaging.PixelFormat]::Format32bppArgb)
$g = [System.Drawing.Graphics]::FromImage($bmp)
$g.SmoothingMode = [System.Drawing.Drawing2D.SmoothingMode]::AntiAlias
$g.Clear((Get-Color 0x2B160A))
$ink = 0x1A0E07

# The board: tiles of earth, growing towards the viewer.
$y = 250
for ($row = 0; $row -lt 6; $row++) {
	$tile = 48 + 9 * $row
	$count = [Math]::Ceiling($w / $tile) + 2
	for ($i = 0; $i -lt $count; $i++) {
		$x = $w / 2 + ($i - $count / 2) * $tile
		$g.FillRectangle((Get-Brush $(if (($i + $row) % 2) { 0x8A4B22 } else { 0xA45C2A })), [float]$x, [float]$y, [float]($tile + 1), [float]($tile + 1))
	}
	$y += $tile
}
# Shadow under the ball
$g.FillEllipse([System.Drawing.SolidBrush]::new([System.Drawing.Color]::FromArgb(110, 0, 0, 0)), 140, 452, 210, 46)

# The shovel behind the ball: handle, grip and blade.
$g.DrawLine((Get-Pen $ink 24), 318, 190, 214, 420)
$g.DrawLine((Get-Pen 0xD99A4E 16), 318, 190, 214, 420)
$g.DrawLine((Get-Pen $ink 22), 292, 168, 346, 212)
$g.DrawLine((Get-Pen 0xC41E24 14), 292, 168, 346, 212)
$blade = [System.Drawing.PointF[]]@(
	[System.Drawing.PointF]::new(188, 386), [System.Drawing.PointF]::new(258, 418), [System.Drawing.PointF]::new(226, 488),
	[System.Drawing.PointF]::new(186, 512), [System.Drawing.PointF]::new(156, 456))
$g.FillPolygon((Get-Brush 0xB9C2CC), $blade)
$g.DrawPolygon((Get-Pen $ink 5), $blade)

# The beach ball in the middle: six slices around a cap.
$cx = 248; $cy = 376; $r = 96
$colours = 0xE8352C, 0xFFF3DC, 0x1F8FD6, 0xFFF3DC, 0xFFD23F, 0xFFF3DC
for ($i = 0; $i -lt 6; $i++) {
	$g.FillPie((Get-Brush $colours[$i]), $cx - $r, $cy - $r, 2 * $r, 2 * $r, 60 * $i - 20, 61)
}
$g.FillEllipse((Get-Brush 0x3DA55B), $cx - 20, $cy - 20, 40, 40)
$g.DrawEllipse((Get-Pen $ink 6), $cx - $r, $cy - $r, 2 * $r, 2 * $r)
$g.FillEllipse([System.Drawing.SolidBrush]::new([System.Drawing.Color]::FromArgb(120, 255, 255, 255)), $cx - 62, $cy - 70, 46, 28)

# A toy bomb at the left.
$g.FillEllipse((Get-Brush 0x23252B), 48, 420, 92, 92)
$g.DrawEllipse((Get-Pen $ink 5), 48, 420, 92, 92)
$g.FillRectangle((Get-Brush 0x4A4D55), 80, 404, 28, 22)
$g.DrawBezier((Get-Pen 0xD9C7A3 6), 94, 404, 94, 376, 122, 388, 128, 364)
foreach ($a in 0, 45, 90, 135, 180, 225, 270, 315) {
	$dx = [Math]::Cos($a * [Math]::PI / 180); $dy = [Math]::Sin($a * [Math]::PI / 180)
	$g.DrawLine((Get-Pen 0xFFD23F 4), [float](128 + 7 * $dx), [float](362 + 7 * $dy), [float](128 + 17 * $dx), [float](362 + 17 * $dy))
}
$g.FillEllipse([System.Drawing.SolidBrush]::new([System.Drawing.Color]::FromArgb(90, 255, 255, 255)), 62, 434, 28, 20)

$g.Dispose()
$bmp.Save($Out, [System.Drawing.Imaging.ImageFormat]::Png)
$bmp.Dispose()
Write-Host "written: $Out"
