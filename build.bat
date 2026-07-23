@echo off
set root=%cd%

if not exist build mkdir build
pushd build

: /GR-	disables run-time type information
: /FC	full path of source code file in diagnostics
: /Zi	debug information in separate pdb
: /EHa-	disables standard C++ stack unwinding
cl %root%\src\main.c /Fepico.exe -nologo /FC /Zi /GR- /EHa- /D_DEBUG
: cl %root%\src\main.c /Fepico2.exe -nologo -GR- -EHa /arch:AVX2 -O2
popd