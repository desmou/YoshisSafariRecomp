@echo off
rem What RecompLauncher's Play starts on Windows: the game built by the setup
rem step, without its own launcher window. See recomplauncher.json.
setlocal EnableExtensions
set "ROOT=%~dp0.."
if not exist "%ROOT%\build\YoshisSafariSNESRecomp.exe" (
  echo The game has not been built yet. Set it up again from the game's page.
  exit /b 1
)
set "SNESRECOMP_NO_LAUNCHER=1"
"%ROOT%\build\YoshisSafariSNESRecomp.exe" %*
exit /b %errorlevel%
