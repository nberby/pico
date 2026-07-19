@echo off
set root=%cd%

if not exist build mkdir build
pushd build

cl %root%\src\main.c /Fepico.exe -nologo -FC -Zi -GR- -EHa- /D_DEBUG