# Films one scenario headless and turns it into docs/gifs/<name>.gif.   usage: run_capture.ps1 parry [width]
param([string]$Name, [int]$Width = 640, [int]$ResX = 960, [string]$Extra = "")
$proj = "C:\Users\ziv27\Documents\Unreal Projects\TheScythe"
$dir = "$proj\Saved\Capture\$Name"
Remove-Item $dir -Recurse -Force -ErrorAction SilentlyContinue
$log = "$env:TEMP\scythe_cap_$Name.log"
$p = Start-Process -FilePath "C:\Users\ziv27\Epic Games\UE_5.9\Engine\Binaries\Win64\UnrealEditor.exe" -ArgumentList "`"$proj\MyProject3.uproject`" /Game/ThirdPerson/Lvl_ThirdPerson -game -RenderOffScreen -nosound -ResX=$ResX -ResY=$([int]($ResX * 9 / 16)) -windowed -log -benchmark -fps=30 -ScytheCapture=$Name $Extra -abslog=$log" -PassThru
if (-not $p.WaitForExit(420000)) { Stop-Process -Id $p.Id -Force; "TIMEOUT" }
$n = (Get-ChildItem $dir -ErrorAction SilentlyContinue | Measure-Object).Count
"frames: $n"
$start = 0; $count = $n
if ("parry","block","dodge","charge" -contains $Name) {
    $m = Select-String -Path $log -Pattern "ACT first=(-?\d+) last=(-?\d+)" | Select-Object -Last 1
    if ($m) {
        $a = [int]$m.Matches[0].Groups[1].Value; $b = [int]$m.Matches[0].Groups[2].Value
        if ($a -ge 0 -and $b -gt $a) { $start = [math]::Max(0, $a - 14); $count = [math]::Min($n - $start, ($b - $a) + 40) }
    }
}
"trim: start=$start count=$count"
New-Item -ItemType Directory -Force "$proj\docs\gifs" | Out-Null
ffmpeg -y -loglevel error -start_number $start -framerate 30 -i "$dir\f%05d.png" -frames:v $count -vf "fps=20,scale=${Width}:-1:flags=lanczos,split[a][b];[a]palettegen=max_colors=128[p];[b][p]paletteuse=dither=bayer:bayer_scale=4" "$proj\docs\gifs\$Name.gif"
"gif: " + [math]::Round((Get-Item "$proj\docs\gifs\$Name.gif").Length / 1MB, 1) + " MB"

if ($ResX -ge 1600) {
    New-Item -ItemType Directory -Force "$proj\docs\video" | Out-Null
    ffmpeg -y -loglevel error -start_number $start -framerate 30 -i "$dir\f%05d.png" -frames:v $count -c:v libx264 -crf 20 -pix_fmt yuv420p "$proj\docs\video\$Name.mp4"
    "mp4: " + [math]::Round((Get-Item "$proj\docs\video\$Name.mp4").Length / 1MB, 1) + " MB"
}
