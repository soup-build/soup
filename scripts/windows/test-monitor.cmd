@echo off
SETLOCAL
REM - Build and run the tests of the process monitor
SET Flavor=%1
if "%Flavor%"=="" SET Flavor=Debug
SET ScriptsDir=%~dp0
SET RootDir=%ScriptsDir%..\..
SET CodeDir=%RootDir%\code
SET MonitorClientDir=%CodeDir%\monitor\client
SET MonitorTargetDir=%CodeDir%\monitor\test-target
SET MonitorTestsDir=%CodeDir%\monitor\host-tests

REM - Build each version of the monitor client dll
echo soup restore %MonitorClientDir%
call soup restore %MonitorClientDir%
if %ERRORLEVEL% NEQ 0 exit /B %ERRORLEVEL%
echo soup build %MonitorClientDir% -architecture x64 -flavor %Flavor%
call soup build %MonitorClientDir% -architecture x64 -flavor %Flavor%
if %ERRORLEVEL% NEQ 0 exit /B %ERRORLEVEL%
echo soup build %MonitorClientDir% -architecture x86 -flavor %Flavor%
call soup build %MonitorClientDir% -architecture x86 -flavor %Flavor%
if %ERRORLEVEL% NEQ 0 exit /B %ERRORLEVEL%

REM - Build the test program
echo soup restore %MonitorTargetDir%
call soup restore %MonitorTargetDir%
if %ERRORLEVEL% NEQ 0 exit /B %ERRORLEVEL%
echo soup build %MonitorTargetDir% -flavor %Flavor%
call soup build %MonitorTargetDir% -flavor %Flavor%
if %ERRORLEVEL% NEQ 0 exit /B %ERRORLEVEL%

REM - Build the tests
echo soup restore %MonitorTestsDir%
call soup restore %MonitorTestsDir%
if %ERRORLEVEL% NEQ 0 exit /B %ERRORLEVEL%
echo soup build %MonitorTestsDir% -flavor %Flavor%
call soup build %MonitorTestsDir% -flavor %Flavor%
if %ERRORLEVEL% NEQ 0 exit /B %ERRORLEVEL%

REM - Get the targets
for /f "delims=" %%i in ('soup target %MonitorClientDir% -architecture x64 -flavor %Flavor%') do set MonitorClientOutputX64Directory=%%i
for /f "delims=" %%i in ('soup target %MonitorClientDir% -architecture x86 -flavor %Flavor%') do set MonitorClientOutputX86Directory=%%i
for /f "delims=" %%i in ('soup target %MonitorTargetDir% -flavor %Flavor%') do set MonitorTargetOutputDirectory=%%i
for /f "delims=" %%i in ('soup target %MonitorTestsDir% -flavor %Flavor%') do set MonitorTestsOutputDirectory=%%i
if "%MonitorClientOutputX64Directory%"=="" goto :NoTarget
if "%MonitorClientOutputX86Directory%"=="" goto :NoTarget
if "%MonitorTargetOutputDirectory%"=="" goto :NoTarget
if "%MonitorTestsOutputDirectory%"=="" goto :NoTarget

REM - The monitor loads the client dlls from the folder of the running executable
echo copy "%MonitorClientOutputX64Directory%\bin\monitor-client.dll" "%MonitorTestsOutputDirectory%\bin\monitor-client.64.dll"
copy "%MonitorClientOutputX64Directory%\bin\monitor-client.dll" "%MonitorTestsOutputDirectory%\bin\monitor-client.64.dll"
if %ERRORLEVEL% NEQ 0 exit /B %ERRORLEVEL%
echo copy "%MonitorClientOutputX86Directory%\bin\monitor-client.dll" "%MonitorTestsOutputDirectory%\bin\monitor-client.32.dll"
copy "%MonitorClientOutputX86Directory%\bin\monitor-client.dll" "%MonitorTestsOutputDirectory%\bin\monitor-client.32.dll"
if %ERRORLEVEL% NEQ 0 exit /B %ERRORLEVEL%

REM - Run the tests
echo "%MonitorTestsOutputDirectory%\bin\monitor-host-tests.exe" "%MonitorTargetOutputDirectory%\bin\monitor-test-target.exe"
"%MonitorTestsOutputDirectory%\bin\monitor-host-tests.exe" "%MonitorTargetOutputDirectory%\bin\monitor-test-target.exe"
exit /B %ERRORLEVEL%

:NoTarget
echo soup target did not return an output directory
exit /B 1
