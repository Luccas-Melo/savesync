@echo off
call "C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars64.bat" >nul 2>&1
cl /nologo /O2 /MT "%~dp0slow-rclone.c" /Fe:"%~dp0slow-rclone.exe" /Fo:"%~dp0slow-rclone.obj"