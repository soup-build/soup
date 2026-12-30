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

REM - Build the test program for each architecture
echo soup restore %MonitorTargetDir%
call soup restore %MonitorTargetDir%
if %ERRORLEVEL% NEQ 0 exit /B %ERRORLEVEL%
echo soup build %MonitorTargetDir% -architecture x64 -flavor %Flavor%
call soup build %MonitorTargetDir% -architecture x64 -flavor %Flavor%
if %ERRORLEVEL% NEQ 0 exit /B %ERRORLEVEL%
echo soup build %MonitorTargetDir% -architecture x86 -flavor %Flavor%
call soup build %MonitorTargetDir% -architecture x86 -flavor %Flavor%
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
for /f "delims=" %%i in ('soup target %MonitorTargetDir% -architecture x64 -flavor %Flavor%') do set MonitorTargetOutputX64Directory=%%i
for /f "delims=" %%i in ('soup target %MonitorTargetDir% -architecture x86 -flavor %Flavor%') do set MonitorTargetOutputX86Directory=%%i
for /f "delims=" %%i in ('soup target %MonitorTestsDir% -flavor %Flavor%') do set MonitorTestsOutputDirectory=%%i
if "%MonitorClientOutputX64Directory%"=="" goto :NoTarget
if "%MonitorClientOutputX86Directory%"=="" goto :NoTarget
if "%MonitorTargetOutputX64Directory%"=="" goto :NoTarget
if "%MonitorTargetOutputX86Directory%"=="" goto :NoTarget
if "%MonitorTestsOutputDirectory%"=="" goto :NoTarget

REM - The monitor loads the client dlls from the folder of the running executable
echo copy "%MonitorClientOutputX64Directory%\bin\monitor-client.dll" "%MonitorTestsOutputDirectory%\bin\monitor-client.64.dll"
copy "%MonitorClientOutputX64Directory%\bin\monitor-client.dll" "%MonitorTestsOutputDirectory%\bin\monitor-client.64.dll"
if %ERRORLEVEL% NEQ 0 exit /B %ERRORLEVEL%
echo copy "%MonitorClientOutputX86Directory%\bin\monitor-client.dll" "%MonitorTestsOutputDirectory%\bin\monitor-client.32.dll"
copy "%MonitorClientOutputX86Directory%\bin\monitor-client.dll" "%MonitorTestsOutputDirectory%\bin\monitor-client.32.dll"
if %ERRORLEVEL% NEQ 0 exit /B %ERRORLEVEL%

REM - Run the tests with a 64 bit and then with a 32 bit program
SET MonitorTests="%MonitorTestsOutputDirectory%\bin\monitor-host-tests.exe"
SET MonitorTargetX64="%MonitorTargetOutputX64Directory%\bin\monitor-test-target.exe"
SET MonitorTargetX86="%MonitorTargetOutputX86Directory%\bin\monitor-test-target.exe"
echo %MonitorTests% %MonitorTargetX64% %MonitorTargetX86%
%MonitorTests% %MonitorTargetX64% %MonitorTargetX86%
SET ResultX64=%ERRORLEVEL%
echo %MonitorTests% %MonitorTargetX86% %MonitorTargetX64%
%MonitorTests% %MonitorTargetX86% %MonitorTargetX64%
SET ResultX86=%ERRORLEVEL%
if %ResultX64% NEQ 0 exit /B %ResultX64%
exit /B %ResultX86%

:NoTarget
echo soup target did not return an output directory
exit /B 1
