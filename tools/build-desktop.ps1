# Windows x64. Use the installed SDK for development, or bundle the
# desktop runtime and its notices into a portable distribution.
[CmdletBinding()]
param(
    [switch]$Offline,
    [switch]$Publish,
    [switch]$TestLibrary,
    [ValidatePattern('^10\.0\.[0-9]+$')][string]$RuntimeVersion='10.0.14'
)
$ErrorActionPreference = 'Stop'
$root = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..'))
$variables = @('DOTNET_CLI_HOME','NUGET_PACKAGES','DOTNET_NOLOGO','DOTNET_CLI_TELEMETRY_OPTOUT','DOTNET_CLI_WORKLOAD_UPDATE_NOTIFY_DISABLE','MSBUILDDISABLENODEREUSE')
$previous = @{}
foreach ($key in $variables) { $previous[$key] = [Environment]::GetEnvironmentVariable($key, 'Process') }
Push-Location $root
try {
    if (!(Get-Command dotnet -ErrorAction SilentlyContinue)) { throw 'Install the x64 .NET 10 SDK to build Astra.' }
    if (!(Test-Path -LiteralPath '.build/release/ascii-render.exe')) { throw 'Run build.ps1 -Preset release first.' }
    $env:DOTNET_CLI_HOME = Join-Path $root '.deps/dotnet'
    $env:NUGET_PACKAGES = Join-Path $root '.deps/nuget'
    $env:DOTNET_NOLOGO = 'true'
    $env:DOTNET_CLI_TELEMETRY_OPTOUT = 'true'
    $env:DOTNET_CLI_WORKLOAD_UPDATE_NOTIFY_DISABLE = 'true'
    $env:MSBUILDDISABLENODEREUSE = '1'
    New-Item -ItemType Directory -Force -Path $env:NUGET_PACKAGES | Out-Null
    $common = @('-c','Release','--nologo','-m:1','-p:UseSharedCompilation=false')
    if ($Offline) { $common += @('--source',$env:NUGET_PACKAGES,'-p:NuGetAudit=false') }
    else { $common += @('--source','https://api.nuget.org/v3/index.json') }
    dotnet build apps/studio/Astra.csproj @common -o .build/release
    if ($LASTEXITCODE) { throw 'Building the Astra library failed.' }
    if ($TestLibrary) {
        dotnet build tests/studio/Astra.Tests.csproj @common -o .build/check
        if ($LASTEXITCODE) { throw 'Building library tests failed.' }
        dotnet .build/check/Astra.Tests.dll .build/release out/studio/qa --data --ui
        if ($LASTEXITCODE) { throw 'Library tests failed.' }
    }
    if ($Publish) {
        $flags = @('-r','win-x64','--self-contained','true','-p:PublishSingleFile=true',
                   '-p:IncludeNativeLibrariesForSelfExtract=true','-p:EnableCompressionInSingleFile=false',
                   "-p:RuntimeFrameworkVersion=$RuntimeVersion",'-p:DebugType=None')
        dotnet publish apps/studio/Astra.csproj @common @flags -o .build/publish
        if ($LASTEXITCODE) { throw 'Publishing the desktop app failed. Check that the selected runtime packs are available.' }
        $runtime = Join-Path $env:NUGET_PACKAGES "microsoft.netcore.app.runtime.win-x64/$RuntimeVersion"
        $desktop = Join-Path $env:NUGET_PACKAGES "microsoft.windowsdesktop.app.runtime.win-x64/$RuntimeVersion"
        Copy-Item -LiteralPath (Join-Path $runtime 'LICENSE.TXT') -Destination .build/publish/dotnet-license.txt -Force
        Copy-Item -LiteralPath (Join-Path $runtime 'THIRD-PARTY-NOTICES.TXT') -Destination .build/publish/dotnet-notices.txt -Force
        Copy-Item -LiteralPath (Join-Path $desktop 'LICENSE') -Destination .build/publish/desktop-license.txt -Force
        Write-Host 'Run python tools/package.py --desktop-only to assemble the portable ZIP.'
    }
} finally {
    Pop-Location
    foreach ($key in $variables) { [Environment]::SetEnvironmentVariable($key, $previous[$key], 'Process') }
}
