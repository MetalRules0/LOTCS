@echo off
title Power3D build script
echo Power3D build process START!
echo Cleaning files...
del /q *.log *.err *.obj *.dll *.exp *.lib *.a *.res >nul 2>&1
pause
echo.
echo.

echo Assembling source...
C:\masm32\bin\rc.exe /r rsrc.rc
C:\masm32\bin\ml.exe /nologo /c /coff /Cp power3d.asm
echo.
echo.

if NOT exist power3d.def (
    echo Build failed.
    goto leave
)

echo Linking binaries...
C:\masm32\bin\link.exe /nologo /SUBSYSTEM:WINDOWS /DLL /DEF:power3d.def power3d.obj rsrc.res
echo.
echo.


if NOT exist power3d.dll (
    echo Build failed.
    goto leave
)

echo P3D build success!

:leave
echo Cleaning intermediary files...
del /q *.log *.err *.obj *.exp *.a *.res >nul 2>&1
echo Press any key to exit...
pause>nul
