@echo off
setlocal
rem Default is read-only. Explicit /delete selects the reviewed static allow-list.
set "AZERA_CLEAN_MODE=DryRun"
if "%~1"=="" goto run
if /i "%~1"=="/dry-run" goto run
if /i "%~1"=="/delete" goto delete
echo Usage: Cleanup-Azera-Generated-Files.bat [/dry-run ^| /delete]
exit /b 1
:delete
set "AZERA_CLEAN_MODE=Delete"
:run
if not "%~2"=="" (
 echo Too many arguments.
 exit /b 1
)
powershell.exe -NoLogo -NoProfile -ExecutionPolicy Bypass -File "%~dp0maintenance\cleanup-audit\Cleanup-Generated.ps1" -Mode %AZERA_CLEAN_MODE%
exit /b %ERRORLEVEL%
