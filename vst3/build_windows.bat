@echo off
set VERSION=1.2.6
set PKG_DIR=MeLuadyne_v%VERSION%_ARA2_VST3_Windows_x64
echo === Building MeLuadyne v%VERSION% (ARA2 VST3 for Cubase) ===
cmake -B build_v%VERSION% -G "Visual Studio 17 2022" -A x64 -DCMAKE_BUILD_TYPE=Release
cmake --build build_v%VERSION% --config Release --parallel
if not exist "%PKG_DIR%" mkdir "%PKG_DIR%"
xcopy /E /I /Y "build_v%VERSION%\MeLuadyne_artefacts\Release\VST3\MeLuadyne_v%VERSION%.vst3" "%PKG_DIR%\MeLuadyne_v%VERSION%.vst3\"
echo Done! Copy "%PKG_DIR%\MeLuadyne_v%VERSION%.vst3" vao C:\Program Files\Common Files\VST3\
pause
