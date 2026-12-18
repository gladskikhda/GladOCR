@echo off
rem The MSVC 2022 x64 environment and one command in it: the build tools of
rem the dev-win preset are not on PATH outside a Developer Command Prompt.
for /f "usebackq tokens=*" %%i in (`"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "GLADLLM_VS=%%i"
call "%GLADLLM_VS%\VC\Auxiliary\Build\vcvars64.bat" >nul 2>&1
if errorlevel 1 exit /b 1
set "PATH=C:\Qt\6.10.3\msvc2022_64\bin;%GLADLLM_VS%\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin;%GLADLLM_VS%\Common7\IDE\CommonExtensions\Microsoft\CMake\Ninja;%PATH%"
%*
