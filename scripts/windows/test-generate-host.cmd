@echo off
SETLOCAL
REM - Build and run the tests of the hosts that run build extensions
SET Flavor=%1
if "%Flavor%"=="" SET Flavor=Debug
SET ScriptsDir=%~dp0
SET TestsDir=%ScriptsDir%..\..\code\generate-host-tests

echo soup restore %TestsDir%
call soup restore %TestsDir%
if %ERRORLEVEL% NEQ 0 exit /B %ERRORLEVEL%
echo soup build %TestsDir% -flavor %Flavor%
call soup build %TestsDir% -flavor %Flavor%
if %ERRORLEVEL% NEQ 0 exit /B %ERRORLEVEL%

REM - Not soup run, it does not pass on the exit code
for /f "delims=" %%i in ('soup target %TestsDir% -flavor %Flavor%') do set TestsOutputDirectory=%%i
if "%TestsOutputDirectory%"=="" goto :NoTarget

echo "%TestsOutputDirectory%\bin\generate-host-tests.exe"
"%TestsOutputDirectory%\bin\generate-host-tests.exe"
exit /B %ERRORLEVEL%

:NoTarget
echo soup target did not return an output directory
exit /B 1
