@echo off
setlocal

rem Build SaveSync with MSVC. No NuGet, no runtime deps, no CMake.
rem   build.bat          -> release (tray agent + console tool)
rem   build.bat debug    -> debug

set "ROOT=%~dp0"
if "%ROOT:~-1%"=="\" set "ROOT=%ROOT:~0,-1%"

set "VCVARS=C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars64.bat"
if not exist "%VCVARS%" set "VCVARS=C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat"
if not exist "%VCVARS%" set "VCVARS=C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat"
if not exist "%VCVARS%" (
  echo [!] vcvars64.bat not found - install Visual Studio Build Tools or edit this file.
  exit /b 1
)

call "%VCVARS%" >nul 2>&1
if errorlevel 1 exit /b 1

set "CFG=release"
set "OPT=/O2 /DNDEBUG"
if /i "%~1"=="debug" (
  set "CFG=debug"
  set "OPT=/Od /Zi /DDEBUG"
)

set "SRC=%ROOT%\src\media.cpp %ROOT%\src\port_profiles.c %ROOT%\src\detection.c %ROOT%\src\restore.c %ROOT%\src\progress.c %ROOT%\src\gdrive.cpp %ROOT%\src\webui.cpp %ROOT%\src\gameinfo.cpp %ROOT%\src\tray_icons.cpp %ROOT%\src\ports.c %ROOT%\src\emulated.c %ROOT%\src\game_catalog.cpp %ROOT%\src\preferences.c %ROOT%\src\tray_menu.c %ROOT%\src\update.c %ROOT%\src\main.c %ROOT%\src\ui.c %ROOT%\src\sync.c %ROOT%\src\transport.c %ROOT%\src\guard.c %ROOT%\src\process.c %ROOT%\src\zip.c %ROOT%\src\v2.c %ROOT%\src\api.c %ROOT%\src\events.c %ROOT%\src\sha256.c %ROOT%\src\json.c %ROOT%\src\jsmn_impl.c %ROOT%\src\manifest.c %ROOT%\src\util.c %ROOT%\vendor\miniz.c"
set "INC=/I "%ROOT%" /I "%ROOT%\src" /I "%ROOT%\vendor" /I "%ROOT%\vendor\webview2\include""
set "BASE=/nologo /MP4 /W3 /utf-8 /MT %OPT% /EHsc /DUNICODE /D_UNICODE /D_CRT_SECURE_NO_WARNINGS %INC%"

if not exist "%ROOT%\build" mkdir "%ROOT%\build"
if not exist "%ROOT%\build\cli" mkdir "%ROOT%\build\cli"

rem Use native only after explicitly building ui/dist.
if /i "%~1"=="native" goto :ui_done
rem Always rebuild React so the executable cannot package a stale interface.
pushd "%ROOT%\ui"
call npm run build
if errorlevel 1 goto :fail
popd
:ui_done
if not exist "%ROOT%\ui\dist\index.html" exit /b 1

rem icon resource (rc.exe ships with the Windows SDK)
pushd "%ROOT%"
rc /nologo /fo "%ROOT%\build\app.res" app.rc
if errorlevel 1 goto :fail
popd

echo Building SaveSync (%CFG%) - tray agent...
pushd "%ROOT%\build"
cl %BASE% %SRC% "%ROOT%\build\app.res" ole32.lib "%ROOT%\vendor\webview2\WebView2Loader.dll.lib" /link /SUBSYSTEM:WINDOWS /OUT:"%ROOT%\build\savesync.exe"
if errorlevel 1 goto :fail
popd

echo Building SaveSync (%CFG%) - console tool...
pushd "%ROOT%\build\cli"
cl %BASE% /DSS_CONSOLE %SRC% ole32.lib "%ROOT%\vendor\webview2\WebView2Loader.dll.lib" /link /SUBSYSTEM:CONSOLE /OUT:"%ROOT%\build\savesync-cli.exe"
if errorlevel 1 goto :fail
popd

echo.
copy /y "%ROOT%\vendor\webview2\WebView2Loader.dll" "%ROOT%\build\WebView2Loader.dll" >nul
if errorlevel 1 exit /b 1
if exist "%ROOT%\ui\dist\index.html" (
  if exist "%ROOT%\build\webui" rmdir /s /q "%ROOT%\build\webui"
  if not exist "%ROOT%\build\webui" mkdir "%ROOT%\build\webui"
  xcopy /E /Y /I /Q "%ROOT%\ui\dist\*" "%ROOT%\build\webui\" >nul
  if errorlevel 1 exit /b 1
  echo OK: React ui\dist copiado para build\webui
) else if exist "%ROOT%\webui\index.html" (
  if not exist "%ROOT%\build\webui" mkdir "%ROOT%\build\webui"
  copy /y "%ROOT%\webui\*.*" "%ROOT%\build\webui\" >nul
  echo OK: webui estatica copiada para build\webui
)
if exist "%ROOT%\data\manifest.bin" (
  copy /y "%ROOT%\data\manifest.bin" "%ROOT%\build\manifest.bin" >nul
  echo OK: manifest.bin copiado para build\
) else (
  echo [!] data\manifest.bin ausente - deteccao automatica desativada
)
copy /y "%ROOT%\data\switch-catalog.tsv" "%ROOT%\build\switch-catalog.tsv" >nul
copy /y "%ROOT%\data\switch-media.idx" "%ROOT%\build\switch-media.idx" >nul
copy /y "%ROOT%\data\switch-media.bin" "%ROOT%\build\switch-media.bin" >nul
if errorlevel 1 exit /b 1
copy /y "%ROOT%\data\TITLEDB-LICENSE.txt" "%ROOT%\build\TITLEDB-LICENSE.txt" >nul
if errorlevel 1 exit /b 1
copy /y "%ROOT%\data\portable-games.json" "%ROOT%\build\portable-games.json" >nul
if errorlevel 1 exit /b 1
for %%F in ("%ROOT%\build\savesync.exe") do echo OK: %%~fF  (%%~zF bytes)
for %%F in ("%ROOT%\build\savesync-cli.exe") do echo OK: %%~fF  (%%~zF bytes)
exit /b 0

:fail
popd
echo [!] build failed
exit /b 1

