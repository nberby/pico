@echo off

set "RELEASE=0"

if not exist build mkdir build
pushd build

REM Check for release flag
:parse
if "%~1"=="" goto after_parse
if /i "%~1"=="--release" set "RELEASE=1"
if /i "%~1"=="/release" set "RELEASE=1"
shift
goto parse

:after_parse
REM /GR-	disables run-time type information
REM /FC	full path of source code file in diagnostics
REM /Zi	debug information in separate pdb
REM /EHa-	disables standard C++ stack unwinding

set SANE_WARNINGS=-wd4201 -wd4200 -wd4189
set SCHIZO_WARNINGS=-wd4201 -wd4200

if "%RELEASE%"=="1" (
  if not exist release mkdir release
  cl ..\src\main.c ..\res\app_icon.res /Ferelease/pico2.exe %SANE_WARNINGS% /nologo /W4 /WX /WX /GR- /EHa /arch:AVX2 -O2
  echo Building release
) else (
  cl ..\src\main.c ..\res\app_icon.res /Fepico.exe %SANE_WARNINGS% /nologo /W4 /WX /FC /Zi /GR- /EHa- /D_DEBUG
)

popd