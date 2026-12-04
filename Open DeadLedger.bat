@echo off
rem Opens the project in UE 5.8 directly, skipping the Epic Launcher's version picker
rem (which only knows Launcher-installed engines and keeps offering 5.6).
start "" "C:\Users\thanv\Desktop\UE_5.8\Engine\Binaries\Win64\UnrealEditor.exe" "%~dp0DeadLedger.uproject"
