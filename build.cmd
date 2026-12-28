@echo off
setlocal
set "OUT=%~f1"
if "%~1"=="" set "OUT=%TEMP%\DeskPulse-build"
if not exist "%OUT%" mkdir "%OUT%" || exit /b 1
if not defined VSCMD_VER (
  for /f "usebackq tokens=*" %%i in (`"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VSROOT=%%i"
)
if not defined VSCMD_VER call "%VSROOT%\VC\Auxiliary\Build\vcvars64.bat" >nul || exit /b 1
pushd "%OUT%" || exit /b 1
set "FLAGS=/nologo /std:c++17 /W4 /WX /utf-8 /permissive- /DUNICODE /D_UNICODE /DWIN32_LEAN_AND_MEAN /DNOMINMAX /D_WIN32_WINNT=0x0A00 /EHsc /O2 /MT /guard:cf"
set "LIBS=user32.lib gdi32.lib gdiplus.lib shell32.lib shcore.lib advapi32.lib pdh.lib dxgi.lib dwmapi.lib wtsapi32.lib ole32.lib uuid.lib"
set "FV=%ProgramFiles%\NVIDIA Corporation\FrameViewSDK\SDK\Public_Release"
if "%DESKPULSE_FRAMEVIEW%"=="1" if not defined DESKPULSE_NO_FRAMEVIEW if exist "%FV%\FvSDK.h" if exist "%FV%\FvSDK_x64.lib" (
  set "FLAGS=%FLAGS% /DDESKPULSE_FRAMEVIEW /external:I "%FV%" /external:W0"
  set "LIBS=%LIBS% "%FV%\FvSDK_x64.lib""
)
set "SOURCES="%~dp0gaming.cpp""
if "%~2"=="test" (
  cl %FLAGS% "%~dp0recorder_tests.cpp" /Fe:recorder_checks.exe /link %LIBS% /guard:cf /SUBSYSTEM:CONSOLE || goto failed
  recorder_checks.exe || goto failed
  cl %FLAGS% %SOURCES% "%~dp0tests.cpp" /Fe:checks.exe /link %LIBS% /guard:cf /SUBSYSTEM:CONSOLE || goto failed
  checks.exe || goto failed
  cl %FLAGS% %SOURCES% "%~dp0overlay_tests.cpp" /Fe:overlay_checks.exe /link %LIBS% /guard:cf /SUBSYSTEM:CONSOLE || goto failed
  overlay_checks.exe || goto failed
) else (
  rc /nologo /I "%~dp0." /fo app.res "%~dp0app.rc" || goto failed
  cl %FLAGS% %SOURCES% "%~dp0main.cpp" /Fe:DeskPulse.exe /link %LIBS% app.res /guard:cf /SUBSYSTEM:WINDOWS /MANIFEST:EMBED /MANIFESTINPUT:"%~dp0app.manifest" /OPT:REF /OPT:ICF || goto failed
)
popd
exit /b 0
:failed
popd
exit /b 1
