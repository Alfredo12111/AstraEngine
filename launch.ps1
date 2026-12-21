# Forward arguments verbatim so redirected terminal output stays usable.
$ErrorActionPreference='Stop'
$exe=$null
foreach ($name in @('ascii-render.exe','.build\release\ascii-render.exe','.build\rt\ascii-render.exe','.build\cpu\ascii-render.exe')) {
    $candidate=Join-Path $PSScriptRoot $name
    if (Test-Path -LiteralPath $candidate -PathType Leaf) { $exe=$candidate; break }
}
if (!$exe) { throw 'Run .\build.ps1 or extract the full Windows binary package first.' }
$params=@($args)
if (!$params.Count) {
    if ($exe -match '\\(cpu|rt)\\ascii-render.exe$') { $params=@('terminal') } else { $params=@('desktop') }
}
if ($params[0] -eq 'cavern') { $params=@('desktop','--config',(Join-Path $PSScriptRoot 'presets\cavern-live.json'))+@($params | Select-Object -Skip 1) }
if ($params[0] -eq 'rt64') { $params=@('desktop','--config',(Join-Path $PSScriptRoot 'presets\rt64-live.json'))+@($params | Select-Object -Skip 1) }
if ($params[0] -eq 'watch') {
    $params=@('desktop','--fullscreen','--config',(Join-Path $PSScriptRoot 'presets\rt64-watch.json'))+@($params | Select-Object -Skip 1)
}
if ($params[0] -eq 'collection') { $params=@('desktop','--library')+@($params | Select-Object -Skip 1) }
if ($params[0] -eq 'editor') { $params=@('desktop','--editor')+@($params | Select-Object -Skip 1) }
if ($params[0] -eq 'quiet') {
    $params=@('desktop','--config',(Join-Path $PSScriptRoot 'presets\desktop-quiet.json'))+@($params | Select-Object -Skip 1)
}
if ($params -contains '--validation' -and (Test-Path -LiteralPath (Join-Path $PSScriptRoot '.build\validation\bin\VkLayer_khronos_validation.dll'))) {
    $oldPath=$env:Path
    $oldLayers=$env:VK_LAYER_PATH
    try {
        $env:VK_LAYER_PATH=Join-Path $PSScriptRoot '.build\validation\bin'
        $env:Path="$env:VK_LAYER_PATH;$env:Path"
        & $exe @params
        $code=$LASTEXITCODE
    } finally {
        $env:Path=$oldPath
        $env:VK_LAYER_PATH=$oldLayers
    }
} else {
    & $exe @params
    $code=$LASTEXITCODE
}
exit $code
