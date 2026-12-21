# Exercise the real entry points. Test windows remain hidden. Wallpaper host calls are preview-only.
[CmdletBinding()]
param(
    [Parameter(Mandatory=$true)][string]$Package,
    [switch]$Overwrite
)
$ErrorActionPreference='Stop'
$root=[IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..'))
$base=(Resolve-Path -LiteralPath $Package).Path
$target=Join-Path $root 'out\launcher-tests'
$binary=Join-Path $base 'ascii-render.exe'
if (!(Test-Path -LiteralPath $binary -PathType Leaf)) {
    throw 'Use the extracted Windows package root.'
}
if((Test-Path -LiteralPath $target) -and !$Overwrite) {throw "Use -Overwrite to refresh $target."}
New-Item -ItemType Directory -Path $target -Force|Out-Null
$checks=@(
    @('cavern','Selenite.cmd','passage',30,'fine'),
    @('lake','launch.ps1','confluence',30,'fine','cavern'),
    @('winter','RT-64.cmd','winter',30,'fine'),
    @('quiet','RT-64 Wallpaper.cmd','wallpaper',18,'wallpaper'),
    @('library','Library.cmd','inside-ring',30,'quality'),
    @('meridian','Explore.cmd','inside-ring',30,'quality'),
    @('editor','Inspector.cmd','inside-ring',30,'quality'),
    @('inherited','RT-64.cmd','wallpaper',18,'fine','--wallpaper-mode'),
    @('override','RT-64.cmd','wallpaper',15,'fine','--wallpaper-mode','--fps','15'),
    @('command','launch.ps1','winter',30,'fine','rt64'),
    @('watch','launch.ps1','wallpaper',18,'wallpaper','watch')
)
# Begin outside the application tree to catch relative resource lookups.
Push-Location $target
try {
    foreach($item in $checks){
        $label=$item[0]
        $file=Join-Path $base $item[1]
        $params=@($item|Select-Object -Skip 5)
        $w=960;$h=540;$length=6
        if($label -eq 'winter'){
            $w=3440;$h=1440;$length=121
            $params+=@('--capture-frame','30')
            $params+=@('--output',(Join-Path $target 'live.png'),'--metadata','--time','35')
        }
        $report=Join-Path $target "$label.json"
        $log=Join-Path $target "$label.log"
        $params+=@('--hidden','--frames',"$length",'--width',"$w",'--height',"$h",'--backend','vulkan',
                   '--report',$report,'--diagnostics','--overwrite')
        & $file @params *> $log
        if ($LASTEXITCODE -or !(Test-Path -LiteralPath $report -PathType Leaf)) {
            Get-Content -LiteralPath $log -Tail 8
            throw "Launcher failed: $label"
        }
        $details=Get-Content -LiteralPath $report -Raw|ConvertFrom-Json
        $matchesAtlas=@(Select-String -LiteralPath $log -Pattern "Vulkan swapchain vs. atlas at \d+x\d+: 0 unequal channels")
        if($details.frames -ne $length -or !$details.hidden -or $details.preset -ne $item[2] -or
           $details.cap -ne $item[3] -or $details.quality -ne $item[4] -or $matchesAtlas.Count -ne 2) {
            Get-Content -LiteralPath $log -Tail 5
            throw "Wrong launcher output for $label ($($details.preset) $($details.quality) $($details.cap) fps)"
        }
        Write-Output "$label  $($details.preset) $($details.quality) $($details.cap) fps"
    }
    & $binary replay --input live.grid.json --output replay.png --overwrite *> 'replay.log'
    if($LASTEXITCODE -or (Get-FileHash -LiteralPath 'live.png').Hash -ne (Get-FileHash -LiteralPath 'replay.png').Hash) {
        throw 'Live capture failed to replay'
    }
    $live=Get-Content -LiteralPath 'live.grid.json' -Raw | ConvertFrom-Json
    if($live.width -ne 3440 -or $live.height -ne 1440 -or $live.columns -ne 688 -or $live.rows -ne 160) {
        throw 'Live frame has the wrong size.'
    }
    foreach($name in 'RT-64 Terminal.cmd','Terminal.cmd') {
        $cmd=Join-Path $base $name
        $options=@('--backend','cpu','--single-frame','--no-color','--columns','120','--rows','44','--time','36')
        $actual=@(& $cmd @options 2> "$name.log")
        if($LASTEXITCODE -or $actual.Count -ne 44 -or @($actual|Where-Object {$_ -notmatch '^[ -~]{120}$'}).Count) {
            throw "Bad console output in $name"
        }
        $flags=if($name -eq 'Terminal.cmd'){@('--fps','30')}else{@('--config',(Join-Path $base 'presets\rt64-terminal.json'))}
        $reference=@(& $binary terminal @flags @options 2> "$name.direct.log")
        if($LASTEXITCODE -or ($actual -join '|') -cne ($reference -join '|')) {
            throw "Console launcher differs from direct render in $name"
        }
        Write-Output "$name  120x44 matches direct renderer"
    }
    $png=Join-Path $base 'wallpaper\rt64\rt64-ultrawide.png'
    $intent=& (Join-Path $base 'Apply-Wallpaper.ps1') -Media $png -Preview
    if($intent.Arguments[0] -ne 'setwp' -or $intent.Arguments[2] -ne $png){throw 'Host preview failed.'}
    Write-Output 'Verified live replay and wallpaper command preview, without applying a desktop change.'
} finally { Pop-Location }
