@echo off
call "C:/Program Files/Microsoft Visual Studio/18/Community/VC/Auxiliary/Build/vcvars64.bat" >nul 2>&1
cd /d "C:\Users\Luccas\Documents\savesync\app\tests\artifacts\offline\work\offline-native-2026-11-09"
cl /nologo /utf-8 /O2 /MT /DUNICODE /D_UNICODE /D_CRT_SECURE_NO_WARNINGS "C:\Users\Luccas\Documents\savesync\app/tests/fixtures/offline-rclone.c" /Fe:offline-rclone.exe advapi32.lib shell32.lib
exit /b %errorlevel%
