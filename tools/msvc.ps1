$ErrorActionPreference='Stop'
$root=[IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..'))
if (!$env:VSCMD_VER -or $env:VSCMD_ARG_TGT_ARCH -ne 'x64') {
    $finder=Join-Path ([Environment]::GetFolderPath('ProgramFilesX86')) 'Microsoft Visual Studio\Installer\vswhere.exe'
    $install=& $finder -products * -latest -version '[17.0,18.0)' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
    if(!$install){$install=& $finder -products * -latest -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath}
    if(!$install){throw 'Install the Visual Studio Desktop development with C++ workload and Windows SDK.'}
    $dev=Join-Path $install 'Common7\Tools\VsDevCmd.bat'
    $cmdLine='call "'+$dev+'" -no_logo -host_arch=x64 -arch=x64 >nul && set'
    foreach($line in (& cmd.exe /d /c $cmdLine)){
       if($line -match '^([^=]+)=(.*)$'){[Environment]::SetEnvironmentVariable($Matches[1],$Matches[2],'Process')}
    }
}
$env:Path="$root\.deps\tools\cmake\data\bin;$root\.deps\tools\bin;$env:Path"
