@echo off
call "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars32.bat" >nul
if errorlevel 1 exit /b 1
cd /d "%~dp0"
cl /nologo /std:c++17 /W4 /WX /utf-8 /EHsc /MT test_client.cpp /link /SUBSYSTEM:CONSOLE /OUT:test_client.exe user32.lib comdlg32.lib shell32.lib advapi32.lib
