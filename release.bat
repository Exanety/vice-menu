@echo off
rem Kerosene - make the ready-to-install release zips: dist\Kerosene-<version>-victory-darner.zip and dist\Kerosene-<version>-larp.zip
rem
rem   Double-click this file.
rem
rem It builds Kerosene.asi (build.bat), then makes two zips of the same build, same version:
rem   dist\Kerosene-<version>-victory-darner.zip  VIctory, foxhound, darner: mods\ (ViceHook.dll, Kerosene.asi, Kerosene\)
rem   dist\Kerosene-<version>-larp.zip            larp (CNF), laid out like larp's own folder: bin\xinput1_4.dll
rem                                               (ViceHook's loader for larp) and the same mods\. The same zip
rem                                               is for GIMZZY's build, larp-amd, Nerr and Vodka: install.bat
rem                                               puts the loader in Nerr's runtime\bin, or beside vodka.exe
rem each with install.bat (the installer: finds the emulator's folder, copies Kerosene in, moves second copies out),
rem update.bat (the updater: downloads the newest release and runs its install.bat for every copy; also put in the
rem Kerosene folder, with the copy of install.bat it uses to find Kerosene, Kerosene\updater\install.bat),
rem its install guide, the changelog and the licences. dist\Kerosene-<version>-SHA256SUMS.txt lists both zips'
rem SHA-256: attach it to the release with the zips (update.bat installs nothing it can't check against it).
rem ViceHook is not built here:
rem put the files you ship at build\ViceHook.dll and build\xinput1_4.dll, or set VICEHOOK_DLL and
rem VICEHOOK_LOADER to their paths.
setlocal EnableExtensions
cd /d "%~dp0"
echo %CMDCMDLINE% | findstr /I /C:"/c " >nul && set "PAUSE_AT_END=1"

rem ---- Version, from src\version.h -------------------------------------------------------------
set "VER="
for /f "tokens=3" %%V in ('findstr /c:"KEROSENE_VERSION_STRING" src\version.h') do set "VER=%%~V"
if not defined VER (echo Could not read the version from src\version.h & goto fail)
echo Kerosene %VER%

rem ---- 1. Build ---------------------------------------------------------------------------------
cmd /d /c "build.bat < nul"
if errorlevel 1 goto fail
if not exist build\Kerosene.asi (echo build\Kerosene.asi is missing & goto fail)

rem ---- 2. ViceHook.dll ----------------------------------------------------------------------------
if "%VICEHOOK_DLL%"=="" set "VICEHOOK_DLL=%~dp0build\ViceHook.dll"
if not exist "%VICEHOOK_DLL%" (
  echo ViceHook.dll not found at %VICEHOOK_DLL%
  echo Put the ViceHook.dll to ship at build\ViceHook.dll, or set VICEHOOK_DLL.
  goto fail
)
if "%VICEHOOK_LOADER%"=="" set "VICEHOOK_LOADER=%~dp0build\xinput1_4.dll"
if not exist "%VICEHOOK_LOADER%" (
  echo ViceHook's loader for larp, Nerr and Vodka not found at %VICEHOOK_LOADER%
  echo Build ViceHook's ViceHookLoader target and put xinput1_4.dll at build\xinput1_4.dll, or set VICEHOOK_LOADER.
  goto fail
)

rem SDL 3 for the larp zip (sdl3\SDL3.dll): install.bat puts it into larp's bin only when there is none (tools\get_sdl3.cmd).
call "%~dp0tools\get_sdl3.cmd" || goto fail

rem ---- 3. Lay out the packages ----------------------------------------------------------------
set "NAME=Kerosene-%VER%-victory-darner"
set "LNAME=Kerosene-%VER%-larp"
set "STAGE=%~dp0dist\%NAME%"
set "LSTAGE=%~dp0dist\%LNAME%"
for %%D in ("%STAGE%" "%LSTAGE%") do if exist "%%~D" rmdir /s /q "%%~D"
set "SUMS=dist\Kerosene-%VER%-SHA256SUMS.txt"
for %%Z in ("dist\%NAME%.zip" "dist\%LNAME%.zip" "%SUMS%") do if exist "%%~Z" del /q "%%~Z"
mkdir "%STAGE%\mods\Kerosene" "%STAGE%\licenses" || goto fail
copy /y build\Kerosene.asi "%STAGE%\mods\" >nul || goto fail
copy /y "%VICEHOOK_DLL%" "%STAGE%\mods\ViceHook.dll" >nul || goto fail
xcopy /e /i /q /y data "%STAGE%\mods\Kerosene" >nul || goto fail
copy /y CHANGELOG.md "%STAGE%\CHANGELOG.md" >nul || goto fail
copy /y LICENSE "%STAGE%\licenses\Kerosene-LICENSE.txt" >nul || goto fail
copy /y sdk\vicehook\LICENSE "%STAGE%\licenses\ViceHook-LICENSE.txt" >nul || goto fail
copy /y sdk\vicehook\NOTICE.md "%STAGE%\licenses\ViceHook-NOTICE.md" >nul || goto fail
copy /y release\THIRD-PARTY.txt "%STAGE%\licenses\THIRD-PARTY.txt" >nul || goto fail
rem update.bat in the Kerosene folder, so every install has it, with the installer it uses to find Kerosene's copies.
copy /y release\update.bat "%STAGE%\mods\Kerosene\update.bat" >nul || goto fail
mkdir "%STAGE%\mods\Kerosene\updater" || goto fail
copy /y release\install.bat "%STAGE%\mods\Kerosene\updater\install.bat" >nul || goto fail
rem The larp package: the same mods, changelog and licences, plus bin\xinput1_4.dll.
xcopy /e /i /q /y "%STAGE%" "%LSTAGE%" >nul || goto fail
mkdir "%LSTAGE%\bin" || goto fail
copy /y "%VICEHOOK_LOADER%" "%LSTAGE%\bin\xinput1_4.dll" >nul || goto fail
rem Not in bin\: copying the zip's bin by hand must never replace a layer's own SDL3.dll.
mkdir "%LSTAGE%\sdl3" || goto fail
copy /y build\sdl3\SDL3.dll "%LSTAGE%\sdl3\SDL3.dll" >nul || goto fail
copy /y build\sdl3\LICENSE.txt "%LSTAGE%\licenses\SDL3-LICENSE.txt" >nul || goto fail
copy /y release\INSTALL.txt "%STAGE%\INSTALL.txt" >nul || goto fail
copy /y release\INSTALL-larp.txt "%LSTAGE%\INSTALL.txt" >nul || goto fail
rem The installer is the same file in both zips: it sees bin\xinput1_4.dll beside it in the larp zip.
copy /y release\install.bat "%STAGE%\install.bat" >nul || goto fail
copy /y release\install.bat "%LSTAGE%\install.bat" >nul || goto fail
copy /y release\update.bat "%STAGE%\update.bat" >nul || goto fail
copy /y release\update.bat "%LSTAGE%\update.bat" >nul || goto fail
rem The version goes into the install guides' first line, the installer and the updater (every copy).
for %%P in ("%STAGE%\INSTALL.txt" "%LSTAGE%\INSTALL.txt" "%STAGE%\install.bat" "%LSTAGE%\install.bat" "%STAGE%\update.bat" "%LSTAGE%\update.bat" "%STAGE%\mods\Kerosene\update.bat" "%LSTAGE%\mods\Kerosene\update.bat" "%STAGE%\mods\Kerosene\updater\install.bat" "%LSTAGE%\mods\Kerosene\updater\install.bat") do (
  powershell -NoProfile -Command "$p='%%~P'; (Get-Content -Raw $p).Replace('{VERSION}','%VER%') | Set-Content -NoNewline $p" || goto fail
)

rem ---- 4. Zip -----------------------------------------------------------------------------------
rem Windows 10 and 11 ship tar.exe, which writes a standard zip.
tar -a -c -f "%~dp0dist\%NAME%.zip" -C "%STAGE%" install.bat update.bat INSTALL.txt CHANGELOG.md mods licenses || goto fail
tar -a -c -f "%~dp0dist\%LNAME%.zip" -C "%LSTAGE%" install.bat update.bat INSTALL.txt CHANGELOG.md bin sdl3 mods licenses || goto fail
rem The SHA-256 list update.bat checks every download against (the sha256sum format: "<hash>  <file>").
powershell -NoProfile -Command "$d='%~dp0dist'; $o=@(); foreach ($n in @('%NAME%.zip','%LNAME%.zip')) { $o += (Get-FileHash -Algorithm SHA256 -LiteralPath (Join-Path $d $n)).Hash.ToLower() + '  ' + $n }; [IO.File]::WriteAllLines((Join-Path $d 'Kerosene-%VER%-SHA256SUMS.txt'), [string[]]$o)" || goto fail
if not exist "%SUMS%" goto fail
type "%SUMS%"

echo.
echo Made dist\%NAME%.zip, dist\%LNAME%.zip and %SUMS% (attach all three to the release)
goto done

:fail
echo.
echo Release stopped.
set "FAILED=1"

:done
if defined PAUSE_AT_END (
  echo.
  pause
)
if defined FAILED exit /b 1
exit /b 0
