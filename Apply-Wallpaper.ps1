# Send one chosen local image or video to the official Lively command utility.
# No installation, startup entry, registry change or shell reparenting.
[CmdletBinding(SupportsShouldProcess=$true)]
param(
    [Parameter(Mandatory=$true, Position=0)][string]$Media,
    [ValidateRange(0,128)][int]$Monitor=0,
    [string]$Utility='',
    [switch]$Preview
)
$ErrorActionPreference='Stop'
$file=Get-Item -LiteralPath $Media -ErrorAction Stop
if ($file.PSIsContainer -or $file.PSProvider.Name -ne 'FileSystem' -or $file.Length -lt 12 -or
    $file.Extension -notin @('.mp4','.webm','.png')) {
    throw 'Select a local Astra MP4, WebM or PNG.'
}
$params=@('setwp','--file',$file.FullName)
$display='the primary display'
if ($Monitor) {
    $params+=@('--monitor',"$Monitor")
    $display="Lively display $Monitor"
}
if ($Preview) {
    [pscustomobject]@{Command='livelycu.exe';Arguments=$params;Display=$display}
    return
}
if (!$PSCmdlet.ShouldProcess($display,("Apply local wallpaper through Lively "+$file.FullName))) { return }
if ($Utility) {
    $tool=Get-Item -LiteralPath $Utility -ErrorAction Stop
    if ($tool.PSIsContainer -or $tool.Name -ne 'livelycu.exe') {
        throw 'Use the full path to the Lively command utility livelycu.exe.'
    }
    $exe=$tool.FullName
} else {
    $tool=Get-Command -Name livelycu.exe -CommandType Application -ErrorAction SilentlyContinue |
          Select-Object -First 1
    if (!$tool) {throw 'Lively command utility was not found. Import the file from Lively or pass -Utility with the full path to livelycu.exe.'}
    $exe=$tool.Source
}
& $exe @params
if ($LASTEXITCODE) { throw "Lively returned code $LASTEXITCODE." }
Write-Output "Sent the wallpaper request to Lively for $display."
