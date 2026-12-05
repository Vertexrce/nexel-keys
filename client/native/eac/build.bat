@echo off
setlocal
cd /d "%~dp0"

rem ---- locate Visual Studio via vswhere ----
set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if not exist "%VSWHERE%" set "VSWHERE=%ProgramFiles%\Microsoft Visual Studio\Installer\vswhere.exe"

if not exist "%VSWHERE%" goto novs

set "VSPATH="
for /f "usebackq tokens=*" %%i in (`"%VSWHERE%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VSPATH=%%i"

if not defined VSPATH goto novs

set "VCVARS=%VSPATH%\VC\Auxiliary\Build\vcvars64.bat"
if not exist "%VCVARS%" goto novs

echo using "%VCVARS%"
call "%VCVARS%" >nul
if errorlevel 1 goto novs

where cl >nul 2>nul
if errorlevel 1 goto novs

if not exist bin mkdir bin

echo [1/4] client stub
cl /nologo /LD /O2 /W3 /DWIN32_LEAN_AND_MEAN eac_emu_stub.c /Fe:bin\EasyAntiCheat_EOS_x64.dll /link /DEF:eac_emu_stub.def || goto fail

echo [2/4] agent stub
cl /nologo /LD /O2 /W3 b_dll_ordinals.c /Fe:bin\EasyAntiCheat_EOS.dll /link /DEF:b_dll_ordinals.def kernel32.lib || goto fail

echo [3/4] launcher wrapper
cl /nologo /LD /O2 /W3 eac_launcher_wrapper.c /Fe:bin\EasyAntiCheat.dll /link /DEF:eac_launcher_wrapper.def kernel32.lib || goto fail

echo [4/4] service
cl /nologo /O2 /W3 /DUNICODE /D_UNICODE eac_service_emu.c /Fe:bin\EasyAntiCheat_EOS.exe /link advapi32.lib kernel32.lib user32.lib || goto fail

echo.
echo --- EasyAntiCheat_EOS_x64.dll (named EOS exports) ---
dumpbin /exports bin\EasyAntiCheat_EOS_x64.dll | findstr /C:"EOS_AntiCheatClient_BeginSession" || goto fail

echo --- EasyAntiCheat_EOS.dll (expect 5 ordinals, names blank) ---
dumpbin /exports bin\EasyAntiCheat_EOS.dll | findstr /R /C:"^  *[1-5] " || goto fail

echo --- EasyAntiCheat.dll (exports a-e) ---
dumpbin /exports bin\EasyAntiCheat.dll | findstr /C:" e" || goto fail

echo.
echo OK - output in bin\
exit /b 0

:novs
echo.
echo No Visual Studio C++ toolchain found.
echo Install the build tools, then re-run npm run build:eac:
echo.
echo   winget install --id Microsoft.VisualStudio.2022.BuildTools -e --override "--wait --quiet --add Microsoft.VisualStudio.Workload.VCTools --includeRecommended"
echo.
echo If it is already installed, open "x64 Native Tools Command Prompt for VS" and run build.bat from there.
exit /b 1

:fail
echo BUILD FAILED
exit /b 1