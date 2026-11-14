@echo off
cd /d "%~dp0.."
echo Starting the native ARM sky menu inside the Azera Windows CE firmware.
echo The CERF window may take around 20 seconds to appear.
echo This preview runs for up to ten minutes. It changes only emulator files.
python analysis\emulator-tools\test_azera_boot.py --tag native-sky-preview --guest-additions --application --startup homebrew --pcm-preview --seconds 600
set "azeraPreviewResult=%errorlevel%"
if "%azeraPreviewResult%"=="124" exit /b 0
if not "%azeraPreviewResult%"=="0" (
 echo Preview could not start. See the error above.
 pause
)
