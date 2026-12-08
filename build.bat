@echo off
setlocal enableextensions
rem ===========================================================================
rem  Windows build script for Legacy of the Chaos Soul  (counterpart of build.sh)
rem
rem  Produces bin\LOTCS.EXE, bin\Power3D.dll and bin\textures\
rem  Needs: MinGW-w64 i686 toolchain (i686-w64-mingw32-gcc ...) and the MASM32 SDK.
rem ===========================================================================

rem ---- SET THESE TWO PATHS (or set them as environment variables beforehand) ----
rem  MINGW  = folder that contains i686-w64-mingw32-gcc.exe (or gcc.exe for 32-bit MinGW).
rem           Leave it empty ("set MINGW=") to auto-detect from PATH or common install folders.
rem  MASM32 = MASM32 SDK root (the folder with bin\ml.exe, bin\link.exe, bin\rc.exe)
if not defined MINGW (
    where i686-w64-mingw32-gcc >nul 2>&1
    if errorlevel 1 (
        if exist "C:\mingw32\bin" (
            set "MINGW=C:\mingw32\bin"
        ) else if exist "C:\msys64\mingw32\bin" (
            set "MINGW=C:\msys64\mingw32\bin"
        )
    )
)
if not defined MASM32 set "MASM32=C:\masm32"
rem ------------------------------------------------------------------------------

set "PREFIX=i686-w64-mingw32-"
if defined MINGW (
    if exist "%MINGW%\%PREFIX%gcc.exe" (
        set "TOOLS=%MINGW%\%PREFIX%"
    ) else (
        set "TOOLS=%MINGW%\"
    )
) else (
    where %PREFIX%gcc >nul 2>&1
    if not errorlevel 1 (
        set "TOOLS=%PREFIX%"
    ) else (
        set "TOOLS="
    )
)

set "CC=%TOOLS%gcc"
call :resolve_tool DLLTOOL dlltool
call :resolve_tool WINDRES windres
call :resolve_tool STRIP strip

rem ---- sanity checks ----
"%CC%" --version >nul 2>&1
if errorlevel 1 (
    echo ERROR: cannot run "%CC%"
    echo        Edit MINGW at the top of build.bat so it points at the folder containing %PREFIX%gcc.exe
    exit /b 1
)
if not exist "%MASM32%\bin\ml.exe" (
    echo ERROR: "%MASM32%\bin\ml.exe" not found.
    echo        Edit MASM32 at the top of build.bat so it points at your MASM32 SDK folder.
    exit /b 1
)

set "ROOT=%~dp0"
cd /d "%ROOT%"

if exist bin rmdir /s /q bin
mkdir bin

rem ===========================================================================
rem  1. Power3D.dll (MASM)
rem ===========================================================================
echo [1/4] Assembling Power3D...
pushd P3D
del /q *.log *.err *.obj *.dll *.exp *.lib *.a *.res >nul 2>&1

"%MASM32%\bin\rc" /r rsrc.rc
if errorlevel 1 goto p3d_fail
"%MASM32%\bin\ml" /nologo /c /coff /Cp power3d.asm
if errorlevel 1 goto p3d_fail
"%MASM32%\bin\link" /nologo /SUBSYSTEM:WINDOWS /DLL /DEF:power3d.def /LIBPATH:"%MASM32%\lib" power3d.obj rsrc.res
if errorlevel 1 goto p3d_fail
if not exist power3d.dll goto p3d_fail

"%DLLTOOL%" -d power3d.def -l power3d.a
if errorlevel 1 goto p3d_fail
popd
goto p3d_ok

:p3d_fail
echo ERROR: Power3D build failed.
popd
exit /b 1
:p3d_ok

rem ===========================================================================
rem  2. icon resource
rem ===========================================================================
echo [2/4] Building resources...
pushd resources
"%WINDRES%" icon.rc -O coff -o "%ROOT%icon.o"
if errorlevel 1 (
    echo ERROR: windres failed.
    popd
    exit /b 1
)
popd

rem ===========================================================================
rem  3. LOTCS.EXE (C)
rem ===========================================================================
echo [3/4] Compiling LOTCS...
set "CFLAGS=-std=c99 -march=i586 -ffunction-sections -fdata-sections -fno-unwind-tables -fno-asynchronous-unwind-tables -fno-ident -fomit-frame-pointer -Wall -Wextra -Wpedantic"
set "OBJS="

for %%S in (main camera player collide polygon vmath matrix texture render triangle texpack map) do call :compile %%S
if errorlevel 1 exit /b 1

"%CC%" %OBJS% icon.o P3D\power3d.a -Wl,--subsystem,windows:4.0 -Wl,--gc-sections -o bin\LOTCS.EXE
if errorlevel 1 (
    echo ERROR: link failed.
    exit /b 1
)

rem ===========================================================================
rem  4. package + clean up
rem ===========================================================================
echo [4/4] Packaging...
del /q %OBJS% icon.o >nul 2>&1
del /q P3D\power3d.a P3D\power3d.lib P3D\power3d.obj P3D\power3d.exp P3D\rsrc.res >nul 2>&1
move /y P3D\power3d.dll bin\Power3D.dll >nul
xcopy /e /i /q /y textures bin\textures >nul
xcopy /e /i /q /y maps bin\maps >nul

"%STRIP%" -s bin\LOTCS.EXE
"%STRIP%" -s bin\Power3D.dll

echo.
echo Build OK:  bin\LOTCS.EXE  bin\Power3D.dll  bin\textures\  bin\maps\
exit /b 0

rem ---- compile one source file; the rasterizer gets -O2, everything else -Os ----
:compile
set "OPT=-Os"
if /i "%1"=="triangle" set "OPT=-O2"
"%CC%" %CFLAGS% %OPT% -c %1.c -o %1.o
if errorlevel 1 (
    echo ERROR: compiling %1.c failed.
    exit /b 1
)
set "OBJS=%OBJS% %1.o"
exit /b 0

rem ---- resolve a binutils tool (%TOOLS%name, %MINGW%\name, or PATH name) ----
:resolve_tool
if exist "%TOOLS%%2.exe" (
    set "%1=%TOOLS%%2"
    exit /b 0
)
if defined MINGW if exist "%MINGW%\%2.exe" (
    set "%1=%MINGW%\%2"
    exit /b 0
)
where %TOOLS%%2 >nul 2>&1
if not errorlevel 1 (
    set "%1=%TOOLS%%2"
    exit /b 0
)
set "%1=%2"
exit /b 0
