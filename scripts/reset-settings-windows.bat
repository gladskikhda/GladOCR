@echo off
setlocal EnableExtensions
rem Полный сброс настроек GladOCR на Windows (Qt: org "gladocr", app "GladOCR").
rem Удаляет: QSettings (HKCU\Software\gladocr*), корень рантайма с моделями,
rem кэши, данные WebEngine и следы тестовых org-идентификаторов.
rem Заодно вычищается старая локация org "llocr" (прежнее имя приложения).
rem
rem Использование: reset-settings-windows.bat [-y]

set ORG=gladocr
set OLDORG=llocr

tasklist /FI "IMAGENAME eq gladocr.exe" 2>nul | find /I "gladocr.exe" >nul
if not errorlevel 1 (
    echo Ошибка: GladOCR запущен. Закройте приложение и повторите.
    exit /b 1
)

tasklist /FI "IMAGENAME eq llocr.exe" 2>nul | find /I "llocr.exe" >nul
if not errorlevel 1 (
    echo Ошибка: старая версия LLocr запущена. Закройте приложение и повторите.
    exit /b 1
)

set ASSUME_YES=0
if /I "%~1"=="-y" set ASSUME_YES=1
if /I "%~1"=="--yes" set ASSUME_YES=1
if not "%~1"=="" if not "%ASSUME_YES%"=="1" (
    echo Использование: %~nx0 [-y^|--yes]
    exit /b 2
)

echo Будут удалены (настройки, кэши, скачанный рантайм и модели):
for %%O in ("%ORG%" "%OLDORG%") do for %%K in ("%%~O" "%%~O_test" "%%~O-test" "%%~O-tests") do (
    reg query "HKCU\Software\%%~K" >nul 2>&1 && echo   HKCU\Software\%%~K
)
for %%O in ("%ORG%" "%OLDORG%") do for /D %%D in ("%APPDATA%\%%~O*") do echo   %%D
for %%O in ("%ORG%" "%OLDORG%") do for /D %%D in ("%LOCALAPPDATA%\%%~O*") do echo   %%D

if "%ASSUME_YES%"=="1" goto :do_reset

choice /C YN /N /M "Продолжить? [Y/N] "
if errorlevel 2 (
    echo Отменено.
    exit /b 1
)

:do_reset
for %%O in ("%ORG%" "%OLDORG%") do for %%K in ("%%~O" "%%~O_test" "%%~O-test" "%%~O-tests") do (
    reg delete "HKCU\Software\%%~K" /f >nul 2>&1 && echo Удалено: HKCU\Software\%%~K
)

for %%D in ("%APPDATA%" "%LOCALAPPDATA%") do for %%O in ("%ORG%" "%OLDORG%") do (
    for /D %%D2 in ("%%~D\%%~O*") do (
        rmdir /S /Q "%%~D2"
        echo Удалено: %%~D2
    )
)

echo Готово: настройки GladOCR полностью удалены.
endlocal
