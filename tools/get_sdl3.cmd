@echo off
rem Kerosene - puts SDL 3 (the official Windows x64 build from libsdl.org) in build\sdl3\, for the larp zip.
rem
rem Why: larp (CNF) reads PlayStation, Switch and most other pads only when SDL3.dll is in its bin folder, and its
rem package doesn't include it (its forks ship their own). The larp zip carries this copy in sdl3\, and install.bat
rem (and test_build.cmd) put it into bin only when there is no SDL3.dll there yet, so a layer's own copy is never
rem replaced. SDL 3 is zlib-licensed: free to redistribute (build\sdl3\LICENSE.txt).
rem
rem Pinned to one release, checked by SHA-256 (the zip as GitHub serves it, and the DLL inside). Run by release.bat
rem and test_build.cmd when build\sdl3\SDL3.dll is missing or isn't that release; needs the internet only then.
setlocal EnableExtensions
cd /d "%~dp0.."
set "SDLVER=3.4.22"
set "ZIPSHA=274a51d063f1e66dc4a529af80e52e5f9de382be3f045b84f0560d76b277f417"
set "DLLSHA=6cffcf8abea2d0368ac7685e1e9bdf02a4f8d02bc33f623801f5898de70c9aa1"
set "URL=https://github.com/libsdl-org/SDL/releases/download/release-%SDLVER%/SDL3-%SDLVER%-win32-x64.zip"

if exist "build\sdl3\SDL3.dll" if exist "build\sdl3\LICENSE.txt" (
  powershell -NoProfile -NonInteractive -Command "if ((Get-FileHash -Algorithm SHA256 'build\sdl3\SDL3.dll').Hash.ToLower() -eq '%DLLSHA%') { exit 0 } else { exit 1 }"
  if not errorlevel 1 (
    echo SDL %SDLVER%: build\sdl3\SDL3.dll is in place.
    exit /b 0
  )
  echo build\sdl3\SDL3.dll isn't SDL %SDLVER%: fetching it again.
)
echo Fetching SDL %SDLVER% ^(Windows x64^) from libsdl-org's GitHub releases...
if not exist build\sdl3 mkdir build\sdl3
powershell -NoProfile -NonInteractive -Command ^
  "$ErrorActionPreference='Stop'; $z=Join-Path $env:TEMP 'kerosene-sdl3.zip'; $d=Join-Path $env:TEMP 'kerosene-sdl3';" ^
  "[Net.ServicePointManager]::SecurityProtocol=[Net.SecurityProtocolType]::Tls12;" ^
  "Invoke-WebRequest -UseBasicParsing -Uri '%URL%' -OutFile $z;" ^
  "if ((Get-FileHash -Algorithm SHA256 $z).Hash.ToLower() -ne '%ZIPSHA%') { Write-Host 'The download is not the SDL %SDLVER% release (SHA-256 differs).'; exit 2 }" ^
  "if (Test-Path $d) { Remove-Item -Recurse -Force $d }; Expand-Archive -Path $z -DestinationPath $d;" ^
  "if ((Get-FileHash -Algorithm SHA256 (Join-Path $d 'SDL3.dll')).Hash.ToLower() -ne '%DLLSHA%') { Write-Host 'SDL3.dll in the download is not the expected one.'; exit 3 }" ^
  "Copy-Item (Join-Path $d 'SDL3.dll') 'build\sdl3\SDL3.dll' -Force; Copy-Item (Join-Path $d 'LICENSE.txt') 'build\sdl3\LICENSE.txt' -Force;" ^
  "Remove-Item -Force $z; Remove-Item -Recurse -Force $d"
if errorlevel 1 (
  echo Couldn't get SDL %SDLVER%. Download %URL%
  echo by hand and put its SDL3.dll and LICENSE.txt in build\sdl3\.
  exit /b 1
)
echo SDL %SDLVER% is in build\sdl3\.
exit /b 0
