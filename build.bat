@echo off
setlocal

cd /d "C:\Users\Otrho\.gemini\antigravity-ide\scratch\tp_tri_gtk4"

set GCC=C:\msys64\ucrt64\bin\gcc.exe
set PKGCFG=C:\msys64\ucrt64\bin\pkg-config.exe

set CFLAGS=-O2 -Wall -Wextra -std=c11 -D_USE_MATH_DEFINES -pthread

REM Get GTK4 flags
for /f "usebackq delims=" %%i in (`%PKGCFG% --cflags gtk4`) do set GTK_CFLAGS=%%i
for /f "usebackq delims=" %%i in (`%PKGCFG% --libs gtk4`) do set GTK_LIBS=%%i

echo [0/15] Compiling validation.c ...
%GCC% %CFLAGS% -c validation.c -o validation.o
if errorlevel 1 goto :err

echo [1/15] Compiling i18n.c ...
%GCC% %CFLAGS% %GTK_CFLAGS% -c i18n.c -o i18n.o
if errorlevel 1 goto :err

echo [2/14] Compiling tris.c ...
%GCC% %CFLAGS% %GTK_CFLAGS% -c tris.c -o tris.o
if errorlevel 1 goto :err

echo [3/14] Compiling donnees.c ...
%GCC% %CFLAGS% %GTK_CFLAGS% -c donnees.c -o donnees.o
if errorlevel 1 goto :err

echo [4/14] Compiling export.c ...
%GCC% %CFLAGS% %GTK_CFLAGS% -c export.c -o export.o
if errorlevel 1 goto :err

echo [5/14] Compiling listes.c ...
%GCC% %CFLAGS% %GTK_CFLAGS% -c listes.c -o listes.o
if errorlevel 1 goto :err

echo [6/14] Compiling arbres.c ...
%GCC% %CFLAGS% %GTK_CFLAGS% -c arbres.c -o arbres.o
if errorlevel 1 goto :err

echo [7/14] Compiling graphes.c ...
%GCC% %CFLAGS% %GTK_CFLAGS% -c graphes.c -o graphes.o
if errorlevel 1 goto :err

echo [8/14] Compiling gui_trilab.c ...
%GCC% %CFLAGS% %GTK_CFLAGS% -c gui_trilab.c -o gui_trilab.o
if errorlevel 1 goto :err

echo [9/14] Compiling gui_accueil.c ...
%GCC% %CFLAGS% %GTK_CFLAGS% -c gui_accueil.c -o gui_accueil.o
if errorlevel 1 goto :err

echo [10/14] Compiling gui_listes.c ...
%GCC% %CFLAGS% %GTK_CFLAGS% -c gui_listes.c -o gui_listes.o
if errorlevel 1 goto :err

echo [11/14] Compiling gui_arbres.c ...
%GCC% %CFLAGS% %GTK_CFLAGS% -c gui_arbres.c -o gui_arbres.o
if errorlevel 1 goto :err

echo [12/14] Compiling gui_graphes.c ...
%GCC% %CFLAGS% %GTK_CFLAGS% -c gui_graphes.c -o gui_graphes.o
if errorlevel 1 goto :err

echo [13/15] Compiling gui_util.c ...
%GCC% %CFLAGS% %GTK_CFLAGS% -c gui_util.c -o gui_util.o
if errorlevel 1 goto :err

echo [14/15] Compiling main.c ...
%GCC% %CFLAGS% %GTK_CFLAGS% -c main.c -o main.o
if errorlevel 1 goto :err

echo [15/15] Linking tp_tri_app.exe ...
if exist tp_tri_app.exe (
    del /f /q tp_tri_app.exe 2>nul
    if exist tp_tri_app.exe (
        move /y tp_tri_app.exe tp_tri_app_old.exe >nul 2>&1
    )
)
%GCC% %CFLAGS% -o tp_tri_app.exe validation.o i18n.o gui_util.o tris.o donnees.o export.o listes.o arbres.o graphes.o gui_trilab.o gui_accueil.o gui_listes.o gui_arbres.o gui_graphes.o main.o %GTK_LIBS% -lm -lwinmm
if errorlevel 1 goto :err

echo [14/14] BUILD SUCCESS - tp_tri_app.exe ready.
goto :end

:err
echo.
echo *** BUILD FAILED ***
exit /b 1

:end
endlocal
