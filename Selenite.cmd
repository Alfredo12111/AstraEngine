@echo off
setlocal
pushd "%~dp0" || exit /b 1
set "APP=ascii-render.exe"
if not exist "%APP%" set "APP=.build\release\ascii-render.exe"
if not exist "%APP%" (
    echo Run build.ps1 first or extract the full Windows package.
    pause
    popd
    exit /b 1
)
"%APP%" desktop --config presets\cavern-live.json --preset passage --fullscreen %*
set "RC=%ERRORLEVEL%"
if not "%RC%"=="0" pause
popd
exit /b %RC%
