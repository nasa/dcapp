@echo off
setlocal enabledelayedexpansion

set "DCAPP_HOME=%~dp0.."
pushd "%DCAPP_HOME%"
set "DCAPP_HOME=%CD%"
popd
set "RUN_DIR=%DCAPP_HOME%\pilotlight\out"

if "%~1"=="" (
    set "CONFIG=%DCAPP_HOME%\samples\welcome\welcome.xml"
) else (
    set "CONFIG=%~f1"
    shift
)

set "ARGS="
:argloop
if "%~1"=="" goto endargs
set "ARGS=!ARGS! %~1"
set "IS_PATH_OPTION="
if "%~1"=="--preprocessed" set "IS_PATH_OPTION=1"
if "%~1"=="--bench-out" set "IS_PATH_OPTION=1"
shift
if not defined IS_PATH_OPTION goto argloop

rem make path-valued options absolute, since pilot_light runs from RUN_DIR
if "%~1"=="" goto endargs
set "ARGS=!ARGS! "%~f1""
shift
goto argloop
:endargs

cd /d "%RUN_DIR%"
echo pilot_light.exe -a dcapp "%CONFIG%"%ARGS%
pilot_light.exe -a dcapp "%CONFIG%"%ARGS%
