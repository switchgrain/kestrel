@echo off
rem Runs one command inside the pinned MSVC x64 build environment, so that cl, cmake, ninja,
rem clang-format and clang-tidy are found without anything being installed on the user's PATH.
rem
rem Usage:  tools\with-msvc.cmd cmake --preset debug
rem
rem The two versions below are the toolchain pin. cmake/toolchain_pin.cmake checks the same
rem versions at configure time; change both together.
setlocal
set "KESTREL_MSVC_TOOLSET=14.52"
set "KESTREL_WINDOWS_SDK=10.0.26100.0"

set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if not exist "%VSWHERE%" goto no_vswhere

set "VS_PATH="
for /f "usebackq tokens=*" %%i in (`"%VSWHERE%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VS_PATH=%%i"
if not defined VS_PATH goto no_compiler

call "%VS_PATH%\VC\Auxiliary\Build\vcvars64.bat" %KESTREL_WINDOWS_SDK% -vcvars_ver=%KESTREL_MSVC_TOOLSET% >nul 2>&1
if errorlevel 1 goto no_environment

rem clang-format and clang-tidy ship with Visual Studio but vcvars64.bat does not add them to PATH.
rem They go first, so that another LLVM installation already on PATH is not used by mistake.
set "LLVM_BIN=%VS_PATH%\VC\Tools\Llvm\x64\bin"
if exist "%LLVM_BIN%\clang-format.exe" set "PATH=%LLVM_BIN%;%PATH%"

%*
exit /b %errorlevel%

:no_vswhere
echo with-msvc: vswhere.exe was not found. Install Visual Studio or its Build Tools. 1>&2
exit /b 1

:no_compiler
echo with-msvc: no Visual Studio installation with the x64 C++ tools was found. 1>&2
exit /b 1

:no_environment
echo with-msvc: vcvars64.bat failed for toolset %KESTREL_MSVC_TOOLSET% and Windows SDK %KESTREL_WINDOWS_SDK%. 1>&2
exit /b 1
