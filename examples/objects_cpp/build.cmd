@echo off
rem Configure and build this application from any working directory.
python "%~dp0..\..\tools\build-example.py" "%~dp0." %*
exit /b %errorlevel%
