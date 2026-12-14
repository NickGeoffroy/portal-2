@echo off
setlocal
python -u "%~dp0devtools\win32\build.py" %*
exit /b %errorlevel%
