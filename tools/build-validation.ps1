# Optional diagnostics only. Local install into .build/validation, no registry changes.
$ErrorActionPreference='Stop'
. (Join-Path $PSScriptRoot 'msvc.ps1')
Set-Location $root
$install="$root\.build\validation"
$log="$root\out\validation-build.log"
New-Item -Path $install -ItemType Directory -Force | Out-Null
function Build-AstraDiagnostic([string]$name,[string[]]$flags){
   $src=(Get-ChildItem -Directory -Path ".deps\$name-*"|Select-Object -First 1).FullName
   if(!$src){throw "Missing $name"}
   $build=".build\checks\$name"
   "Building $name" | Tee-Object -FilePath $log -Append
   & cmake -S $src -B $build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_TRY_COMPILE_CONFIGURATION=Release "-DCMAKE_INSTALL_PREFIX=$install" "-DCMAKE_PREFIX_PATH=$install" -DBUILD_TESTING=OFF -DBUILD_TESTS=OFF -DBUILD_WERROR=OFF @flags *>> $log
   if($LASTEXITCODE){Get-Content -Tail 30 $log;throw "Cannot configure $name"}
   $target=if($name -eq 'Vulkan-ValidationLayers'){'vvl'}else{'install'}
   & cmake --build $build --target $target -j 3 *>> $log
   if($LASTEXITCODE){Get-Content -Tail 25 $log;throw "Cannot compile $name"}
   if($name -eq 'Vulkan-ValidationLayers'){
       foreach($ext in @('json','dll')){
           Copy-Item -LiteralPath "$build\layers\VkLayer_khronos_validation.$ext" -Destination "$install\bin" -Force
       }
   }
}
Build-AstraDiagnostic 'Vulkan-Headers' @()
Build-AstraDiagnostic 'Vulkan-Utility-Libraries' @()
Build-AstraDiagnostic 'SPIRV-Headers' @()
$spirv=(Get-ChildItem -Directory -Path '.deps\SPIRV-Headers-*').FullName.Replace('\','/')
Build-AstraDiagnostic 'SPIRV-Tools' @("-DSPIRV-Headers_SOURCE_DIR=$spirv",'-DSPIRV_SKIP_TESTS=ON','-DSPIRV_WERROR=OFF','-DSPIRV_TOOLS_BUILD_STATIC=ON')
# The validation layer forces /Zi on Windows. Embed symbols to avoid a shared PDB service.
$env:_CL_='/Z7 /GL-'
$env:_LINK_='/DEBUG:NONE'
Build-AstraDiagnostic 'Vulkan-ValidationLayers' @('-DUSE_ROBIN_HOOD_HASHING=OFF','-DUSE_MIMALLOC=OFF')
