@echo off
setlocal
cd /d "%~dp0" || exit /b 1
if not exist "%~dp0bin\remix_d3d9.dll" (
  echo The RTX Remix runtime is missing. Expected bin\remix_d3d9.dll and bin\.trex.
  echo See devtools\win32\README.md in the source checkout.
  pause
  exit /b 1
)
set "SteamAppId=620"
set "SteamGameId=620"
set "VPROJECT=%~dp0portal2"
start "Portal 2 RTX" "%~dp0portal2.exe" -game "%VPROJECT%" -allowmultiple -rtx -novid -windowed -w 1280 -h 720 %*
