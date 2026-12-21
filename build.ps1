# Windows x64 / VS 2022. This script only stages tools under the project.
[CmdletBinding()]
param(
    [ValidateSet('release','cpu','asan','rt')][string]$Preset='release',
    [ValidateRange(1,16)][int]$Jobs=4,
    [switch]$Offline,
    [switch]$Validation,
    [switch]$NativeOnly,
    [switch]$Publish,
    [switch]$SkipTests
)
$ErrorActionPreference='Stop'
$before=[Environment]::GetEnvironmentVariables('Process')
Push-Location $PSScriptRoot
try {
    if ($Publish -and ($NativeOnly -or $Preset -ne 'release')) { throw 'Use -Publish with the full release preset.' }
    $gpu=$Preset -in @('release','rt')
    if ($Validation -and !$gpu) { throw 'Use -Validation with the release or rt preset.' }
    if (!(Get-Command python -ErrorAction SilentlyContinue)) { throw 'Python 3.10+ must be on PATH.' }
    New-Item -ItemType Directory -Force -Path 'out','.build','.deps' | Out-Null
    . .\tools\msvc.ps1
    if (!(Get-Command cmake -ErrorAction SilentlyContinue) -or !(Get-Command ninja -ErrorAction SilentlyContinue)) {
        if ($Offline){throw 'Offline build needs CMake 3.24+ and Ninja on PATH or a previously staged .deps/tools.'}
        python -m pip install --disable-pip-version-check --no-deps --only-binary=:all: --target .deps\tools cmake==3.31.6 ninja==1.11.1.4
        if ($LASTEXITCODE) { throw 'Cannot stage the build tools.' }
    }
    $fetch=@('tools/bootstrap.py')
    if (!$gpu) { $fetch+='--cpu-only' }
    if ($Validation) { $fetch+='--validation' }
    if ($Offline) { $fetch+='--offline' }
    python @fetch
    if ($LASTEXITCODE) {throw 'Source staging failed.'}
    if ($gpu) {
        $shader='.build/shader-tools'
        cmake -S .deps/glslang-15.1.0 -B $shader -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_TRY_COMPILE_CONFIGURATION=Release -DCMAKE_MSVC_DEBUG_INFORMATION_FORMAT=Embedded -DENABLE_OPT=OFF -DENABLE_HLSL=OFF -DENABLE_SPVREMAPPER=OFF -DGLSLANG_TESTS=OFF -DBUILD_EXTERNAL=OFF -DENABLE_GLSLANG_BINARIES=ON
        if ($LASTEXITCODE) {throw 'glslang configuration failed.'}
        cmake --build $shader --target glslang-standalone --parallel $Jobs
        if ($LASTEXITCODE) {throw 'glslang build failed.'}
    }
    if ($Validation) {
        if (!(Test-Path .build/validation/bin/VkLayer_khronos_validation.dll) -or !(Test-Path .build/validation/bin/spirv-val.exe)){
            $oldCl=$env:_CL_
            $oldLink=$env:_LINK_
            & .\tools\build-validation.ps1
            $env:_CL_=$oldCl
            $env:_LINK_=$oldLink
        }
        $env:VK_LAYER_PATH=(Resolve-Path .build/validation/bin).Path
        $env:Path="$env:VK_LAYER_PATH;$env:Path"
        $env:VK_LAYER_ENABLES='VK_VALIDATION_FEATURE_ENABLE_SYNCHRONIZATION_VALIDATION_EXT'
    }
    cmake --preset $Preset
    if ($LASTEXITCODE) {throw 'CMake configure failed.'}
    cmake --build --preset $Preset --parallel $Jobs
    if ($LASTEXITCODE) {throw 'Build failed.'}
    if (!$SkipTests) {
        ctest --preset $Preset --output-on-failure
        if ($LASTEXITCODE) {throw 'Tests failed.'}
        if ($Validation) {
            Get-ChildItem ".build/$Preset/shaders/*.spv" | ForEach-Object {
                spirv-val --target-env vulkan1.3 $_.FullName
                if ($LASTEXITCODE) {throw 'SPIR-V validation failed.'}
            }
            & ".build/$Preset/astra-gpu-tests.exe" ".build/$Preset/shaders" --validation
            if ($LASTEXITCODE) {throw 'Vulkan synchronization validation failed or no RT device is available.'}
        }
    }
    Write-Host "Ready: .build\$Preset\ascii-render.exe"
    if ($Preset -eq 'release' -and !$NativeOnly) {
        if (!$Publish -and (!(Get-Command dotnet -ErrorAction SilentlyContinue) -or !(dotnet --list-sdks | Select-String '^[1-9][0-9]+[.]'))) {
            Write-Warning 'Native build ready. Install the .NET 10 SDK to include the Windows library.'
        } else {
            & .\tools\build-desktop.ps1 -Offline:$Offline -Publish:$Publish -TestLibrary:(!$SkipTests)
            Write-Host "Ready: .build\release\Astra.exe"
        }
    }
} finally {
    Pop-Location
    # Leave the caller's compiler environment unchanged.
    foreach ($key in [Environment]::GetEnvironmentVariables('Process').Keys) {
        if (!$before.ContainsKey($key)) { [Environment]::SetEnvironmentVariable($key,$null,'Process') }
    }
    foreach ($key in $before.Keys) {
        if ([Environment]::GetEnvironmentVariable($key,'Process') -cne $before[$key]){
            [Environment]::SetEnvironmentVariable($key,$before[$key],'Process')
        }
    }
}
