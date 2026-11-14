@echo off
call "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat" >nul
if errorlevel 1 exit /b 1
cl /nologo /std:c++20 /EHsc /W4 /WX /Od /Fe:"C:\Users\Matteo\Desktop\AzeraHeadunit\analysis\emulator-tools\vehicle-peer-tests\vehicle-peer-test.exe" /Fo:"C:\Users\Matteo\Desktop\AzeraHeadunit\analysis\emulator-tools\vehicle-peer-tests\vehicle-peer-test.obj" "C:\Users\Matteo\Desktop\AzeraHeadunit\analysis\emulator-tools\vehicle-peer-tests\vehicle-peer-test.cpp"
if errorlevel 1 exit /b 1
"C:\Users\Matteo\Desktop\AzeraHeadunit\analysis\emulator-tools\vehicle-peer-tests\vehicle-peer-test.exe"
