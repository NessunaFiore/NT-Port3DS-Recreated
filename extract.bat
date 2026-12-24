@echo off
rem Extracts the game assets into ref\ from your own copy of Nuclear Throne.
rem   extract.bat                  first pass (v99, Steam beta win7_temp_branch)
rem   extract.bat --only-missing   second pass (latest version): adds only what is missing
setlocal
cd /d "%~dp0"
where node >nul 2>nul || (echo Node.js is not installed.& exit /b 1)
where python >nul 2>nul || (echo Python is not installed.& exit /b 1)
where ffmpeg >nul 2>nul || (echo ffmpeg is not in PATH.& exit /b 1)
where gcc >nul 2>nul || (echo gcc is not in PATH, for example C:\msys64\ucrt64\bin.& exit /b 1)
pushd ref\node-scripts
if not exist node_modules call npm ci || (popd & exit /b 1)
rem The extractor ends with a report of missing assets, which is normal.
call node regen.js %*
popd
if not exist ref\fonts\fntM1\fntM1.png python tools\make_font_atlas.py || exit /b 1
python tools\prepare_achievement_icons.py || exit /b 1
python tools\prepare_audio_assets.py || exit /b 1
echo.
echo Done. Now run: make all
