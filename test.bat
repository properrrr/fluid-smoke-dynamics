@echo off
cd /d "%~dp0"
call build.bat || exit /b 1
ctest --test-dir build --output-on-failure
