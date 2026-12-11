@echo off
setlocal
call "C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvarsall.bat" arm64
if errorlevel 1 exit /b 1

set "CMAKE_EXE=C:\Program Files\Microsoft Visual Studio\18\Community\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe"
set "NINJA_EXE=C:\Program Files\Microsoft Visual Studio\18\Community\Common7\IDE\CommonExtensions\Microsoft\CMake\Ninja\ninja.exe"
set "QT_DIR=C:\Qt\6.8.3\msvc2022_arm64"

"%CMAKE_EXE%" -S "%~dp0." -B "%~dp0build-arm64" -G Ninja ^
  -DCMAKE_BUILD_TYPE=Release ^
  -DCMAKE_MAKE_PROGRAM="%NINJA_EXE%" ^
  -DCMAKE_PREFIX_PATH="%QT_DIR%"
if errorlevel 1 exit /b 1

"%CMAKE_EXE%" --build "%~dp0build-arm64" --parallel
if errorlevel 1 exit /b 1

"%QT_DIR%\bin\windeployqt.exe" --no-translations "%~dp0build-arm64\FinanceTerminal.exe"
if errorlevel 1 exit /b 1

echo.
echo [SUCCESS] Build complete: %~dp0build-arm64\FinanceTerminal.exe
endlocal
