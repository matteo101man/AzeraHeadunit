@echo off
rem Double-click: paste your OpenAI key into Notepad, save, close Notepad.
rem The key is stored as the Firebase secret OPENAI_API_KEY and the file is deleted.
setlocal
set "KEYFILE=%TEMP%\openai-key-%RANDOM%%RANDOM%.txt"
type nul > "%KEYFILE%"
echo Paste your OpenAI API key into Notepad, then Save (Ctrl+S).
start "" notepad "%KEYFILE%"
echo.
echo When you have saved the key in Notepad, come back here and
pause
for %%A in ("%KEYFILE%") do if %%~zA LSS 20 (
  echo The file looks empty - nothing was saved.
  del /q "%KEYFILE%" >nul 2>&1
  pause
  exit /b 1
)
cd /d "%~dp0"
call "%APPDATA%\npm\firebase.cmd" functions:secrets:set OPENAI_API_KEY --data-file "%KEYFILE%" --project azera-gmarket-car
set "RC=%ERRORLEVEL%"
del /q "%KEYFILE%" >nul 2>&1
if "%RC%"=="0" (echo Saved. Tell Claude "New key saved".) else (echo Saving failed - see the message above.)
pause
