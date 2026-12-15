@echo off
setlocal
cd /d "%~dp0"

set "NOPAUSE=0"
if /i "%~1"=="--nopause" set "NOPAUSE=1"

set "CXX="
set "PROBE_SRC=%TEMP%\aw_32probe_%RANDOM%.cpp"
set "PROBE_EXE=%TEMP%\aw_32probe_%RANDOM%.exe"
> "%PROBE_SRC%" echo int main(){return 0;}

call :probe_path i686-w64-mingw32-g++
if not defined CXX call :probe_path g++
if not defined CXX call :probe_file "D:\MinGW\bin\g++.exe"
if not defined CXX call :probe_file "C:\MinGW\bin\g++.exe"
if not defined CXX call :probe_file "C:\msys64\mingw32\bin\g++.exe"
if not defined CXX call :probe_file "C:\TDM-GCC-32\bin\g++.exe"
if not defined CXX call :probe_file "%ProgramFiles(x86)%\CodeBlocks\MinGW\bin\g++.exe"
if not defined CXX call :probe_file "%ProgramFiles%\CodeBlocks\MinGW\bin\g++.exe"
if not defined CXX call :probe_file "%ProgramFiles(x86)%\Dev-Cpp\MinGW64\bin\g++.exe"

del /q "%PROBE_SRC%" "%PROBE_EXE%" >nul 2>&1

if not defined CXX (
    where g++ >nul 2>&1
    if not errorlevel 1 (
        echo Se encontro g++, pero no soporta compilacion x86 de 32 bits ^(-m32^).
        echo WinBGIm ^(libs\libbgi.a^) requiere MinGW de 32 bits ^(i686 / mingw32^).
    ) else (
        echo No se encontro un compilador MinGW g++ de 32 bits.
        echo Instala MinGW 32 bits en C:\MinGW o D:\MinGW, o agregalo al PATH.
    )
    if "%NOPAUSE%"=="0" pause
    exit /b 1
)

echo Compilando con: %CXX%
"%CXX%" -m32 -march=i686 -std=gnu++11 -D_GLIBCXX_USE_CXX11_ABI=0 -DNOMINMAX -O2 -Wall -Wextra -Ilibs ^
    audiowave.cpp audio.cpp interfaz.cpp portada.cpp primitivas.cpp ^
    -o AudioWave.exe ^
    -static libs\libbgi.a -lgdi32 -lcomdlg32 -luuid -loleaut32 -lole32 -lwinmm -lshell32

if errorlevel 1 (
    echo Error al compilar AudioWave.exe.
    if "%NOPAUSE%"=="0" pause
    exit /b 1
)

echo AudioWave.exe generado correctamente.
if "%NOPAUSE%"=="0" pause
exit /b 0

:probe_path
for /f "delims=" %%P in ('where "%~1" 2^>nul') do (
    call :probe_file "%%P"
    if defined CXX exit /b 0
)
exit /b 1

:probe_file
if not exist "%~1" exit /b 1
set "OLD_PATH=%PATH%"
set "PATH=%~dp1;%PATH%"
"%~1" -m32 -march=i686 -D_GLIBCXX_USE_CXX11_ABI=0 -static "%PROBE_SRC%" -o "%PROBE_EXE%" >nul 2>&1
if not errorlevel 1 (
    set "CXX=%~1"
    exit /b 0
)
set "PATH=%OLD_PATH%"
exit /b 1
