@echo off
set root=%cd%

set "RELEASE=0"

if not exist build mkdir build
pushd build


: Check for release flag
:parse
if "%~1"=="" goto after_parse
if /i "%~1"=="--release" set "RELEASE=1"
if /i "%~1"=="/release" set "RELEASE=1"
shift
goto parse

:after_parse
: /GR-	disables run-time type information
: /FC	full path of source code file in diagnostics
: /Zi	debug information in separate pdb
: /EHa-	disables standard C++ stack unwinding
if "%RELEASE%"=="1" (
  cl %root%\src\main.c /Fepico2.exe -nologo -GR- -EHa /arch:AVX2 -O2
  echo Building release
) else (
  cl %root%\src\main.c /Fepico.exe -nologo /FC /Zi /GR- /EHa- /D_DEBUG
)

popd