@echo off
setlocal
cd /d "%~dp0" || exit /b 1
set "SteamAppId=620"
set "SteamGameId=620"
set "VPROJECT=%~dp0portal2"
start "Portal 2 Vulkan" "%~dp0portal2.exe" -game "%VPROJECT%" -allowmultiple -vulkan -windowed -w 1280 -h 720 %*
