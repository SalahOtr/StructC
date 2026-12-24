@echo off
title StructC - Algorithms & Data Structures
cd /d "%~dp0"
set "PATH=C:\msys64\ucrt64\bin;%PATH%"
echo Lancement de StructC en cours...
tp_tri_app.exe
if %ERRORLEVEL% NEQ 0 (
    echo.
    echo [ERREUR] L'application s'est fermee avec le code %ERRORLEVEL%.
    pause
)
