@echo off
setlocal
cd /d "%~dp0"

set "NOPAUSE=0"
set "REBUILD=0"
for %%A in (%*) do (
    if /i "%%~A"=="--nopause" set "NOPAUSE=1"
    if /i "%%~A"=="--rebuild" set "REBUILD=1"
    if /i "%%~A"=="--clean" set "REBUILD=1"
)

set "CXX="
set "CXX_DIR="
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

if not exist build mkdir build
set "CXXFLAGS=-m32 -march=i686 -std=gnu++11 -D_GLIBCXX_USE_CXX11_ABI=0 -DNOMINMAX -O2 -Wall -Wextra -Ilibs"

echo Compilando con: %CXX%

call :need_build build\audio.o audio.cpp audio.h
if not errorlevel 1 (
    echo   [1/3] Compilando modulo de audio ^(miniaudio^)...
    "%CXX%" %CXXFLAGS% -c audio.cpp -o build\audio.o
    if errorlevel 1 goto :fail
)

call :need_build build\portada.o portada.cpp portada.h primitivas.h
if not errorlevel 1 (
    echo   [2/3] Compilando modulo de portadas ^(stb_image^)...
    "%CXX%" %CXXFLAGS% -c portada.cpp -o build\portada.o
    if errorlevel 1 goto :fail
)

set "RES_OBJ="
set "WINDRES="
if exist "%CXX_DIR%windres.exe" set "WINDRES=%CXX_DIR%windres.exe"
if not defined WINDRES (
    for /f "delims=" %%W in ('where windres 2^>nul') do if not defined WINDRES set "WINDRES=%%W"
)
if defined WINDRES if exist recursos.rc (
    call :need_build build\recursos.o recursos.rc assets\audiowave.ico assets\audiowave.manifest
    if not errorlevel 1 (
        "%WINDRES%" -F pe-i386 -O coff recursos.rc -o build\recursos.o
        if errorlevel 1 goto :fail
    )
    if exist build\recursos.o set "RES_OBJ=build\recursos.o"
)

echo   [3/3] Enlazando AudioWave.exe...
"%CXX%" %CXXFLAGS% audiowave.cpp interfaz.cpp primitivas.cpp ^
    build\audio.o build\portada.o %RES_OBJ% ^
    -o AudioWave.exe ^
    -static -Wl,--nxcompat -Wl,--dynamicbase libs\libbgi.a -lgdi32 -lcomdlg32 -luuid -loleaut32 -lole32 -lwinmm -lshell32

if errorlevel 1 goto :fail

echo AudioWave.exe generado correctamente.
if "%NOPAUSE%"=="0" pause
exit /b 0

:fail
echo Error al compilar AudioWave.exe.
if "%NOPAUSE%"=="0" pause
exit /b 1

:need_build
if "%REBUILD%"=="1" exit /b 0
set "TARGET=%~1"
if not exist "%TARGET%" exit /b 0
shift
:need_loop
if "%~1"=="" exit /b 1
if exist "%~1" (
    xcopy /L /D /Y "%~1" "%TARGET%" 2>nul | findstr /i /c:"%~nx1" >nul
    if not errorlevel 1 exit /b 0
)
shift
goto :need_loop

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
    set "CXX_DIR=%~dp1"
    exit /b 0
)
set "PATH=%OLD_PATH%"
exit /b 1
