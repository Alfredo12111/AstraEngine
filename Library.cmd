@echo off
setlocal
pushd "%~dp0"
if not "%~1"=="" goto native
if exist "Astra.exe" (
    start "" "%CD%\Astra.exe"
    popd
    exit /b 0
)
if exist ".build\release\Astra.exe" (
    start "" "%CD%\.build\release\Astra.exe"
    popd
    exit /b 0
)
:native
set "APP=ascii-render.exe"
if not exist "%APP%" set "APP=.build\release\ascii-render.exe"
if not exist "%APP%" (
    echo Run build.ps1 first or extract the full Windows package.
    pause
    popd
    exit /b 1
)
"%APP%" desktop --library %*
set "RC=%ERRORLEVEL%"
if not "%RC%"=="0" pause
popd
exit /b %RC%
