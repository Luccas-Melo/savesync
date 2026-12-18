@echo off
setlocal enabledelayedexpansion
rem Publica uma versão do SaveSync no GitHub (build + zip + release).
rem Uso: publicar-release.bat [versao]   ex: publicar-release.bat 0.1.1
rem Sem argumento detecta a versão em app\src\api.c. Precisa de gh (opcional) ou GH_TOKEN / git credential github.com.
set "ROOT=%~dp0"
set "APP=%ROOT%app"
set "DIST=%APP%\distribution"
set "VERSION=%~1"
if "%VERSION%"=="" (
  for /f "usebackq delims=" %%v in (`powershell -NoProfile -ExecutionPolicy Bypass -File "%DIST%\versao.ps1"`) do set "VERSION=%%v"
)
if "%VERSION%"=="" set "VERSION=0.1.1"
set "ZIP=%ROOT%SaveSync-release-%VERSION%.zip"

echo ============================================================
echo  SaveSync - publicando v%VERSION%
echo ============================================================

echo.
echo [1/3] Build...
call "%APP%\build.bat"
if errorlevel 1 (echo [!] Falha no build. & exit /b 1)

echo.
echo [2/3] Pacote (zip + SHA256SUMS)...
powershell -NoProfile -ExecutionPolicy Bypass -File "%DIST%\Pacote-release.ps1" -Version "%VERSION%" -Out "%ZIP%"
if errorlevel 1 (echo [!] Falha ao empacotar. & exit /b 1)

echo.
echo [3/3] Publicando release v%VERSION% no GitHub...
powershell -NoProfile -ExecutionPolicy Bypass -File "%DIST%\Publicar-release.ps1" -Version "%VERSION%" -Zip "%ZIP%"
if errorlevel 1 (echo [!] Falha ao publicar. & exit /b 1)

echo.
echo ============================================================
echo  Publicado: https://github.com/Luccas-Melo/savesync/releases/tag/v%VERSION%
echo  Pacote: %ZIP%
echo ============================================================
endlocal
exit /b 0