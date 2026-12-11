@echo off
rem RecompLauncher's setup step on Windows: put the pack's build tools on PATH
rem and run launcher_prepare.py. See recomplauncher.json.
setlocal EnableExtensions
set "ROOT=%~dp0.."
if not exist "%ROOT%\toolchain\env.bat" (
  echo This download has no build tools in its toolchain folder.
  echo Download the release again and set it up once more.
  exit /b 1
)
call "%ROOT%\toolchain\env.bat" >nul 2>&1
"%RETCOMM_PYTHON%" "%ROOT%\scripts\launcher_prepare.py" %*
exit /b %errorlevel%
