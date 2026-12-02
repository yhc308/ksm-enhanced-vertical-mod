@echo off
setlocal
set "KSM_PLAY_APP=%~dp0play-test\App"
if not exist "%KSM_PLAY_APP%\ksm-enhanced-vertical.exe" (
    echo The KSM 2.3.0 test runtime has not been prepared.
    echo Missing: "%KSM_PLAY_APP%\ksm-enhanced-vertical.exe"
    pause
    exit /b 1
)
start "" /D "%KSM_PLAY_APP%" "%KSM_PLAY_APP%\ksm-enhanced-vertical.exe"
if errorlevel 1 (
    echo Unable to start the KSM 2.3.0 test runtime.
    pause
    exit /b 1
)
endlocal
