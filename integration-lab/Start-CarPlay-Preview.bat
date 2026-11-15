@echo off
title Azera CarPlay preview - simulated phone
cd /d "%~dp0.."
echo This opens the labeled dashboard demo through the native CE USB receiver.
echo It runs three connection cycles and closes when verification finishes.
echo Phone apps, navigation, and the preview track are simulated.
python carplay-ce\tests\run_usb_phone_preview_native.py --isolated-host
if errorlevel 1 echo Preview verification failed. Check carplay-ce\build\usb-phone-preview-tests.
pause
