param(
    [string]$Installation = '.build\release',
    [string]$Output = 'out\studio',
    [ValidateRange(1,3600)][int]$IdleSeconds = 8,
    [switch]$WithWallpaper
)
$ErrorActionPreference = 'Stop'
$exe=(Resolve-Path (Join-Path $Installation 'Astra.exe')).Path
$run = Join-Path ([System.IO.Path]::GetFullPath($Output)) ('process-' + [Guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Path $run | Out-Null
$old=$env:ASTRA_HOME
$env:ASTRA_HOME=$run
$main=$null
function Invoke-AstraCommand([string]$Arguments, [int]$Expected=0) {
    $out=Join-Path $run 'last.txt'
    $child=Start-Process -FilePath $exe -ArgumentList $Arguments -WindowStyle Hidden -PassThru -RedirectStandardOutput $out
    if (!$child.WaitForExit(27000)) { $child.Kill();throw "Timeout in $Arguments" }
    $message=[System.IO.File]::ReadAllText($out)
    if ($child.ExitCode -ne $Expected) { throw "Exit $($child.ExitCode) in $Arguments / $message" }
    return $message
}
function Get-AstraState {
    $state=Invoke-AstraCommand '--status' | ConvertFrom-Json
    if ($null -eq $state -or $state.app -ne $main.Id) { throw 'Incorrect instance' }
    return $state
}
function Open-AstraFixture {
    $instance=Start-Process -FilePath $exe -ArgumentList '--minimized' -WindowStyle Hidden -PassThru
    if (!$instance.WaitForInputIdle(20000)) {
        if (!$instance.HasExited) {$instance.Kill()}
        throw 'Could not reach message loop'
    }
    return $instance
}
function Close-AstraFixture {
    $null=Invoke-AstraCommand '--quit'
    if (!$main.WaitForExit(12000) -or $main.ExitCode -ne 0) { throw "Main exit $($main.ExitCode)" }
}
function Assert-AstraChildClosed([int]$Renderer) {
    if (Get-Process -Id $Renderer -ErrorAction SilentlyContinue) { throw "Renderer $Renderer is still running" }
}
function Wait-AstraPhase([string]$Phase) {
    $watch=[System.Diagnostics.Stopwatch]::StartNew()
    do {
        $state=Get-AstraState
        if ($state.phase -eq $Phase) {return $state}
        if ($watch.Elapsed.TotalSeconds -gt 18) {throw "Waiting for $Phase, received $($state | ConvertTo-Json -Compress)"}
        Start-Sleep -Milliseconds 120
    } while ($true)
}
try {
    if (Get-Process -Name Astra -ErrorAction SilentlyContinue) {throw 'Astra is already open. Test skipped to preserve that session.'}
    $list=Invoke-AstraCommand '--list' | ConvertFrom-Json
    if ($list.Count -ne 3 -or $list[0].cameras.Count -ne 6 -or $list[1].cameras.Count -ne 30 -or
        $list[2].id -ne 'crystal-cavern' -or $list[2].cameras.Count -ne 24) { throw 'Wrong scenes returned' }
    Write-Output "Listed $($list.title -join ', ')"
    $timer=[System.Diagnostics.Stopwatch]::StartNew()
    $main=Open-AstraFixture
    $initial=Get-AstraState
    Write-Output "Responded within $($timer.ElapsedMilliseconds) ms including second process / $($initial | ConvertTo-Json -Compress)"
    if (!$initial.minimized -or $initial.renderer -or $initial.scene -ne 'orbital-megastructure') { throw 'Unexpected state on launch' }
    $null=Invoke-AstraCommand '--scene invalid --minimized' 1
    $null=Invoke-AstraCommand '--scene rt64 --camera missing --minimized' 1
    $null=Invoke-AstraCommand '--pause' 1
    Start-Sleep -Milliseconds 1600
    $main.Refresh()
    $cpu=$main.TotalProcessorTime.TotalMilliseconds
    $timer.Restart()
    Start-Sleep -Seconds $IdleSeconds
    $main.Refresh()
    Write-Output ('Idle {0:N0} ms / CPU {1:N1} ms / Private {2:N1} MiB / Working {3:N1} MiB' -f $timer.ElapsedMilliseconds,($main.TotalProcessorTime.TotalMilliseconds-$cpu),($main.PrivateMemorySize64/1MB),($main.WorkingSet64/1MB))
    $check=Get-AstraState
    if ($check.renderer -or $check.scene -ne $initial.scene) {throw 'Invalid command changed session'}
    if ($WithWallpaper) {
        $null=Invoke-AstraCommand '--scene rt64 --camera wallpaper --wallpaper --minimized'
        $state=Wait-AstraPhase 'Wallpaper'
        Write-Output ($state | ConvertTo-Json -Compress)
        $null=Invoke-AstraCommand '--pause'
        $state=Wait-AstraPhase 'Paused'
        $null=Invoke-AstraCommand '--resume'
        $state=Wait-AstraPhase 'Wallpaper'
        $null=Invoke-AstraCommand '--restart'
        $restarted=Wait-AstraPhase 'Wallpaper'
        if ($restarted.active -ne 'rt64' -or $restarted.renderer -eq $state.renderer) {throw 'Restart did not replace RT-64'}
        Assert-AstraChildClosed $state.renderer
        $null=Invoke-AstraCommand '--scene crystal-cavern --camera submerged --wallpaper --minimized'
        $lake=Wait-AstraPhase 'Wallpaper'
        if ($lake.active -ne 'crystal-cavern' -or $lake.camera -ne 'submerged') { throw 'Switch did not select submerged camera' }
        Assert-AstraChildClosed $restarted.renderer
        $null=Invoke-AstraCommand '--scene orbital-megastructure --camera exterior --wallpaper --minimized'
        $changed=Wait-AstraPhase 'Wallpaper'
        if ($changed.active -ne 'orbital-megastructure' -or $changed.camera -ne 'exterior') { throw 'Switch did not select Meridian exterior' }
        Assert-AstraChildClosed $lake.renderer
        Close-AstraFixture
        Assert-AstraChildClosed $changed.renderer
        $path=Join-Path $run 'preferences.json'
        $saved=Get-Content -Raw -LiteralPath $path | ConvertFrom-Json
        if ($saved.restoreWallpaper -or $saved.lastWallpaper -ne $changed.active) { throw 'Unexpected default wallpaper behavior' }
        $main=Open-AstraFixture
        $after=Get-AstraState
        if ($after.renderer -or $after.scene -ne $changed.active) { throw 'Wallpaper was restored without opt-in or recent scene was lost' }
        Close-AstraFixture
        $saved.restoreWallpaper=$true
        [System.IO.File]::WriteAllText($path, ($saved | ConvertTo-Json -Depth 8))
        $main=Open-AstraFixture
        $restored=Wait-AstraPhase 'Wallpaper'
        if ($restored.active -ne $changed.active -or $restored.camera -ne $changed.camera) {throw 'Previous wallpaper was not restored' }
        $null=Invoke-AstraCommand '--stop'
        if ((Get-AstraState).renderer) { throw 'Leaked renderer' }
        Assert-AstraChildClosed $restored.renderer
        Close-AstraFixture
        $stopped=Get-Content -Raw -LiteralPath $path | ConvertFrom-Json
        if (!$stopped.restoreWallpaper -or $stopped.lastWallpaper) {throw 'Explicit stop should clear only the saved scene'}
        $main=Open-AstraFixture
        $after=Get-AstraState
        if ($after.renderer -or $after.phase -ne 'Ready') {throw 'Stopped wallpaper returned on startup'}
        Write-Output 'Restart, switch, opt-in restore, camera persistence and explicit stop passed.'
    }
    Close-AstraFixture
    $null=Invoke-AstraCommand '--status' 2
    Write-Output 'Single-instance tests passed.'
} finally {
    if ($null -ne $main -and !$main.HasExited) { $main.Kill() }
    $env:ASTRA_HOME=$old
}
