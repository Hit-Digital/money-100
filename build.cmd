@echo off
setlocal
cd /d "%~dp0"
call build_client.cmd
if errorlevel 1 exit /b 1
call "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars32.bat" >nul
if errorlevel 1 exit /b 1
set "opts=/nologo /std:c++17 /W4 /WX /utf-8 /EHsc /MT"
for %%t in (test_math test_workflow test_display) do (
    cl %opts% %%t.cpp /link /OUT:%%t.exe
    if errorlevel 1 exit /b 1
    %%t.exe
    if errorlevel 1 exit /b 1
)
cl %opts% test_display_native.cpp /link /OUT:test_display_native.exe user32.lib oleaut32.lib advapi32.lib
if errorlevel 1 exit /b 1
test_display_native.exe
if errorlevel 1 exit /b 1
cl %opts% test_account_view.cpp /link /OUT:test_account_view.exe
if errorlevel 1 exit /b 1
test_account_view.exe
if errorlevel 1 exit /b 1
cl %opts% test_batch_integration.cpp native_dialogs.res /link /OUT:test_batch_integration.exe user32.lib comctl32.lib gdi32.lib shell32.lib ole32.lib oleaut32.lib advapi32.lib
if errorlevel 1 exit /b 1
test_batch_integration.exe
if errorlevel 1 exit /b 1
call build_client_test.cmd
if errorlevel 1 exit /b 1
set "PSModulePath="
powershell -NoProfile -ExecutionPolicy Bypass -File test_setup.ps1 -PackageFolder "%CD%" -TestClient
exit /b %errorlevel%
