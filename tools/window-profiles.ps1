# Runs finite, hidden native windows and writes the timing distributions.
[CmdletBinding()]
param([switch]$Overwrite, [switch]$LongRun, [ValidateSet('meridian','rt64')][string]$Scene='meridian', [string[]]$Only=@())
$ErrorActionPreference='Stop'
Push-Location (Join-Path $PSScriptRoot '..')
try {
$reports=if($Scene -eq 'rt64'){'benchmarks/rt64'}else{'benchmarks'}
$logs=if($Scene -eq 'rt64'){'out/rt64'}else{'out'}
New-Item -ItemType Directory -Force -Path $logs,$reports | Out-Null
$exe='.\.build\release\ascii-render.exe'
$cases=@(
@('quality','--backend vulkan --quality quality --width 2560 --height 1440 --frames 121 --fps 30'),
@('performance','--backend vulkan --config presets/performance.json --width 2560 --height 1440 --frames 241'),
@('quiet','--backend vulkan --config presets/desktop-quiet.json --width 3840 --height 2160 --frames 65'),
@('cpu-preview','--backend cpu --gl --quality performance --width 1280 --height 720 --glyph-width 9 --glyph-height 16 --frames 91'),
@('auto-recovery','--backend auto --adapter 32 --scene studio --width 968 --height 540 --frames 20 --hud --diagnostics --resize-test')
)
if ($Scene -eq 'rt64') {
    $launch='--config presets/rt64-live.json --time 33 --backend vulkan --frames 181'
    $base='--scene rt64 --time 33 --backend vulkan --quality quality --fps 60 --frames 241'
    $cases=@(
        @('live-1080p',"$launch --width 1920 --height 1080"),
        @('live-1440p',"$launch --width 2560 --height 1440"),
        @('live-ultrawide',"$launch --width 3440 --height 1440"),
        @('capture-control',"$launch --width 3440 --height 1440"),
        @('capture-live',"$launch --width 3440 --height 1440 --capture-frame 75 --output out/rt64/live-capture.png --metadata"),
        @('live-2160p',"$launch --width 3840 --height 2160"),
        @('live-orbit',"$launch --preset assembly --width 3440 --height 1440"),
        @('live-lab',"$launch --preset laboratory --width 3440 --height 1440"),
        @('1080p',"$base --width 1920 --height 1080"),
        @('1440p',"$base --width 2560 --height 1440"),
        @('ultrawide',"$base --width 3440 --height 1440"),
        @('2160p',"$base --width 3840 --height 2160"),
        @('2160p-fixed',"$base --width 3840 --height 2160 --fixed"),
        @('quiet','--backend vulkan --config presets/rt64-watch.json --width 3840 --height 2160 --time 30 --frames 181'),
        @('cpu-preview','--scene rt64 --backend cpu --gl --quality performance --width 1280 --height 720 --glyph-width 9 --glyph-height 16 --frames 91'),
        @('auto-recovery','--backend auto --adapter 32 --scene rt64 --width 968 --height 540 --frames 20 --diagnostics --resize-test')
    )
    if ($LongRun) {
        $cases+=,@('quiet-30min','--backend vulkan --config presets/rt64-watch.json --width 3440 --height 1440 --frames 32401 --diagnostics')
        $cases+=,@('capture-4k','--backend vulkan --config presets/rt64-watch.json --width 3840 --height 2160 --frames 10801 --capture-frame 6049 --output out/rt64/watch-frame.png --metadata --diagnostics')
    }
}
foreach ($case in $cases) {
    $title=$case[0]
    if ($Only.Count -and $title -notin $Only) {continue}
    $params=$case[1].Split(' ')
    $report="$reports/desktop-$title.json"
    $log="$logs/desktop-$title.log"
    if ((Test-Path -LiteralPath $report) -and !$Overwrite) {throw "Already exists: $report. Use -Overwrite to refresh it."}
    & $exe desktop --hidden @params --overwrite --report $report *> $log
    if($LASTEXITCODE){Get-Content $log -Tail 5;throw "$title test failed"}
    $title
    Get-Content $log -Tail 2
    if (!(Test-Path -LiteralPath $report -PathType Leaf)) {throw "Missing report $report"}
}
 } finally { Pop-Location }
