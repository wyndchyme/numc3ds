@echo off
rem Windows build: runs the Makefile in MSYS2 (C:\msys64) with devkitPro's toolchain (/opt/devkitpro).
rem   build-win.bat            full build -> build\out\00040000001B8700\{code.ips, romfs\}
rem   build-win.bat native     just native.bin      (any make target / VAR=value works)
rem The Makefile can't handle spaces in its own path, so it runs through the junction C:\dev\numc3ds -> this folder.
rem If C:\dev\base.code exists (the decrypted game update), every static patch is checked against it.
setlocal
if not exist C:\dev\numc3ds mklink /J C:\dev\numc3ds "%~dp0." >nul
set BASE=
if exist C:\dev\base.code set BASE=BASE_CODE=/c/dev/base.code
set MSYSTEM=UCRT64
C:\msys64\usr\bin\bash.exe -lc "export DEVKITPRO=/opt/devkitpro DEVKITARM=/opt/devkitpro/devkitARM; cd /c/dev/numc3ds && make -j8 PYTHON='python3 -I' HOSTCC=gcc %BASE% %*"
if errorlevel 1 (echo BUILD FAILED & exit /b 1)
echo Built: %~dp0build\out\00040000001B8700  (copy to sdmc:/luma/titles/)
