@echo off
setlocal

if not exist out ( md out )
if not exist bin ( md bin )

set ERRORS=0

call :Build MSXbin  src\MSXbin.cpp
call :Build MSXzip  src\MSXzip.cpp src\lVGM.cpp
call :Build MSXmath src\MSXmath.cpp
call :Build MSXhex  src\MSXhex.cpp

REM MSXimg can't be built with MinGW: the Windows FreeImage library (Freeimage\FreeImageLib64.lib) is built with MSVC.
REM Use MSXtk.sln with Visual Studio (Release x64) instead.

echo ----------------------------------------------------------------------
if %ERRORS%==0 ( echo Build succeed ) else ( echo Build failed for %ERRORS% tool^(s^) )
pause
exit /b %ERRORS%

REM ---------------------------------------------------------------------------
REM Build a tool and copy it to the bin directory only if the compilation succeed
REM  %1   Tool name
REM  %2.. Source files
:Build
echo ----------------------------------------------------------------------
echo Building %1...
set NAME=%1
shift
set SOURCES=
:BuildArgs
if "%~1"=="" goto BuildCompile
set SOURCES=%SOURCES% %1
shift
goto BuildArgs
:BuildCompile
g++ -o out\%NAME% -Isrc -Wall -std=c++17 %SOURCES%
if errorlevel 1 (
	echo Error: %NAME% build failed!
	set /a ERRORS+=1
	exit /b 1
)
copy /y out\%NAME%.exe bin\%NAME%.exe > nul
echo %NAME% copied to bin
exit /b 0
