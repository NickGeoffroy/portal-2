@echo off
setlocal
python -B -u "%~dp0devtools\win32\build.py" %*
exit /b %errorlevel%
