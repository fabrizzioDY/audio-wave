@echo off
setlocal
cd /d "%~dp0"

where g++ >nul 2>&1
if errorlevel 1 (
    echo No se encontro g++. Agrega MinGW de 32 bits al PATH.
    pause
    exit /b 1
)

g++ -m32 -std=gnu++11 -DNOMINMAX -O2 -static -Ilibs ^
    audiowave.cpp audio.cpp portada.cpp primitivas.cpp ^
    libs\libbgi.a -lgdi32 -lcomdlg32 -luuid -loleaut32 -lole32 -lwinmm -lshell32 ^
    -o AudioWave.exe

if errorlevel 1 (
    echo Error al compilar. WinBGIm requiere un MinGW compatible con x86 de 32 bits.
    pause
    exit /b 1
)

echo AudioWave.exe generado correctamente.
pause
