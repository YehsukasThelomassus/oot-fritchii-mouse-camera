@echo off
rem Needs the Visual Studio C++ Build Tools. "build.bat test" also builds and runs the tests (they move your mouse for about a minute).
where cl >nul 2>&1 || call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat" >nul 2>nul
cd /d "%~dp0"
set F=/nologo /O2 /MT /W3 /D_CRT_SECURE_NO_WARNINGS /DUNICODE
cl %F% ZeldaMouse.c /Fe:ZeldaMouse.exe user32.lib winmm.lib /link /SUBSYSTEM:WINDOWS || exit /b 1
if not "%1"=="test" exit /b 0
rem unit test: close a running ZeldaMouse first, it holds the port. Then the live test, with ZeldaMouse running.
cl %F% test.c /Fe:test.exe user32.lib winmm.lib /link /SUBSYSTEM:CONSOLE && test.exe || exit /b 1
cl %F% eden_test.c /Fe:eden_test.exe || exit /b 1
start "" ZeldaMouse.exe --resident
timeout /t 2 >nul
eden_test.exe
