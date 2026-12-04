# Turns a stretch of a video into timestamped contact sheets that Claude can read.
# Each sheet is a grid of frames, in reading order, with the video time burned into
# the top-left corner of every frame.
#
#   watch.ps1 -Video <file> [-Start s] [-End s] [-Fps n] [-Cols n] [-Rows n] [-TileWidth px] [-Crop w:h:x:y] [-Out dir]
#
# -TileWidth 0 keeps the video's own resolution (use with -Cols 1 -Rows 1 for a full frame).
# -Crop cuts a region out of each frame first, in video pixels, to zoom in on part of the screen.
param(
    [Parameter(Mandatory = $true)][string]$Video,
    [double]$Start = 0,
    [double]$End = -1,
    [double]$Fps = 2,
    [int]$Cols = 3,
    [int]$Rows = 3,
    [int]$TileWidth = 640,
    [string]$Crop = "",
    [string]$Out = ""
)

$ErrorActionPreference = "Stop"
$inv = [cultureinfo]::InvariantCulture

if (-not (Test-Path -LiteralPath $Video)) { throw "No such video: $Video" }
if (-not (Get-Command ffmpeg -ErrorAction SilentlyContinue)) { throw "ffmpeg is not on the PATH" }

$durationText = & ffprobe -v error -show_entries format=duration -of csv=p=0 $Video
$duration = [double]::Parse(($durationText | Select-Object -First 1).Trim(), $inv)
if ($End -lt 0 -or $End -gt $duration) { $End = $duration }
if ($Start -lt 0) { $Start = 0 }
if ($End -le $Start) { throw "Nothing to show: start $Start, end $End (video is $duration s)" }

if ($Out -eq "") {
    $name = [IO.Path]::GetFileNameWithoutExtension($Video) -replace '[^A-Za-z0-9_-]', '_'
    $Out = Join-Path $env:TEMP "claude-watch\$name"
}
New-Item -ItemType Directory -Force $Out | Out-Null

$startText = $Start.ToString("0.###", $inv)
$lengthText = ($End - $Start).ToString("0.###", $inv)
$fpsText = $Fps.ToString("0.###", $inv)
$prefix = "t{0}_fps{1}_" -f ($startText -replace '\.', 'p'), ($fpsText -replace '\.', 'p')
if ($Crop -ne "") { $prefix += "crop" + ($Crop -replace '[^0-9]', '-') + "_" }

$filters = @("fps=$fpsText")
if ($Crop -ne "") { $filters += "crop=$Crop" }
if ($TileWidth -gt 0) { $filters += "scale=${TileWidth}:-2" }
# The time goes in a strip added above the frame, so it never covers the picture.
# No quotes inside the filter: Windows PowerShell mangles quoted arguments to native programs.
$filters += "pad=iw:ih+26:0:26:black"
$filters += "drawtext=fontfile=C\\:/Windows/Fonts/consola.ttf:text=%{pts\\:hms\\:$startText}:x=6:y=4:fontsize=20:fontcolor=white"
if ($Cols * $Rows -gt 1) { $filters += "tile=${Cols}x${Rows}:padding=4:color=black" }
$vf = $filters -join ","

$pattern = Join-Path $Out ($prefix + "%03d.jpg")
& ffmpeg -hide_banner -loglevel error -y -ss $startText -t $lengthText -i $Video -vf $vf -fps_mode passthrough -q:v 3 $pattern
if ($LASTEXITCODE -ne 0) { throw "ffmpeg failed with exit code $LASTEXITCODE" }

$perSheet = $Cols * $Rows
$sheets = Get-ChildItem -LiteralPath $Out -Filter ($prefix + "*.jpg") | Sort-Object Name
$index = 0
foreach ($sheet in $sheets) {
    $from = $Start + ($index * $perSheet) / $Fps
    $to = [Math]::Min($End, $Start + (($index + 1) * $perSheet - 1) / $Fps)
    "{0}  {1}s to {2}s" -f $sheet.FullName, $from.ToString("0.##", $inv), $to.ToString("0.##", $inv)
    $index++
}
"{0} sheet(s), {1} frame(s) each at {2} fps, video is {3} s long" -f $sheets.Count, $perSheet, $fpsText, $duration.ToString("0.##", $inv)
