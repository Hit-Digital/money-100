@echo off
call "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars32.bat" >nul
if errorlevel 1 exit /b 1
cd /d "%~dp0"
rc /nologo /c65001 native_dialogs.rc
if errorlevel 1 exit /b 1
cl /nologo /std:c++17 /W4 /WX /utf-8 /EHsc /MT /LD native_field.cpp native_dialogs.res /link /OUT:MoneyParcelas.dll user32.lib comctl32.lib gdi32.lib shell32.lib ole32.lib oleaut32.lib advapi32.lib
if errorlevel 1 exit /b 1
rc /nologo /c65001 client_icon.rc
if errorlevel 1 exit /b 1
cl /nologo /std:c++17 /W4 /WX /utf-8 /EHsc /MT client_launcher.cpp client_icon.res /link /SUBSYSTEM:WINDOWS /OUT:"Money 100.exe" user32.lib comdlg32.lib shell32.lib advapi32.lib
if errorlevel 1 exit /b 1
rc /nologo /c65001 client_setup.rc
if errorlevel 1 exit /b 1
cl /nologo /std:c++17 /W4 /WX /utf-8 /EHsc /MT client_setup.cpp client_setup.res /link /SUBSYSTEM:WINDOWS /OUT:Instalar-Money-100.exe user32.lib gdi32.lib shell32.lib ole32.lib advapi32.lib uuid.lib
if errorlevel 1 exit /b 1
