@echo off

:: ==========================================
:: CONFIGURATION
:: ==========================================
set COMPILER=fxc.exe
set INPUT_HLSL=src/shader/shaders.hlsl

set VS_ENTRY=VSMain
set VS_PROFILE=vs_5_0
set VS_VAR=vsshader_main
set OUTPUT_VS_H=src/shader/vshader_main.inc

set PS_ENTRY=PSMain
set PS_PROFILE=ps_5_0
set PS_VAR=psshader_main
set OUTPUT_PS_H=src/shader/pshader_main.inc

:: ==========================================
:: COMPILE SHADERS
:: ==========================================
echo Compiling Vertex Shader...
%COMPILER% /T %VS_PROFILE% /E %VS_ENTRY% /Fh %OUTPUT_VS_H% /Vn %VS_VAR% %INPUT_HLSL%
if %ERRORLEVEL% NEQ 0 goto :error

echo Compiling Pixel Shader...
%COMPILER% /T %PS_PROFILE% /E %PS_ENTRY% /Fh %OUTPUT_PS_H% /Vn %PS_VAR% %INPUT_HLSL%
if %ERRORLEVEL% NEQ 0 goto :error

echo Success! Shaders successfully compiled.
exit /b 0

:error
echo [ERROR] Shader compilation failed.
exit /b 1