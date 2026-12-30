@echo off
rem Builds the plugin into build\. Needs Visual Studio with C++ and the Windows 10/11 SDK.
setlocal
cd /d "%~dp0"
if not defined VCINSTALLDIR for /d %%v in ("%ProgramFiles%\Microsoft Visual Studio\*") do for /d %%e in ("%%~v\*") do if exist "%%~e\VC\Auxiliary\Build\vcvars64.bat" set "VCV=%%~e\VC\Auxiliary\Build\vcvars64.bat"
if not defined VCINSTALLDIR if not defined VCV (echo Visual Studio with C++ was not found. & exit /b 1)
if not defined VCINSTALLDIR call "%VCV%" >nul || exit /b 1
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release || exit /b 1
cmake --build build || exit /b 1
if not exist package\files mkdir package\files
copy /y "build\Fluid Smoke Dynamics.asi" package\files\ >nul || exit /b 1
copy /y "build\Fluid Smoke Dynamics Menu.asi" package\files\ >nul || exit /b 1
