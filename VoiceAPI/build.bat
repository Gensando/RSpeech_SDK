@echo off
setlocal enabledelayedexpansion

set "CORES=4"
set "PROJECT_DIR=%~dp0"
set "OUT_BASE=%PROJECT_DIR%bin\windows"

echo ===================================================
echo   VOICEAPI MOD: AUTOMATED WINDOWS BUILD SCRIPT
echo ===================================================

:: Ensure base output directory exists
if not exist "%OUT_BASE%" mkdir "%OUT_BASE%"

:: Build the variants! NAME SAPI SHERPA CUDA DIRECTML
call :BuildVariant ALL_CPU ON ON OFF OFF
call :BuildVariant ALL_CUDA ON ON ON OFF
call :BuildVariant ALL_DIRECTML ON ON OFF ON
call :BuildVariant SHERPA_CPU OFF ON OFF OFF
call :BuildVariant SHERPA_CUDA OFF ON ON OFF
call :BuildVariant SHERPA_DIRECTML OFF ON OFF ON
call :BuildVariant SAPI ON OFF OFF OFF
call :BuildVariant LIGHT OFF OFF OFF OFF

echo.
echo ===================================================
echo [SUCCESS] All Windows variants built successfully!
echo Installed to: %OUT_BASE%
echo ===================================================
goto :EOF


:BuildVariant
set "VARIANT_NAME=%~1"
set "EN_SAPI=%~2"
set "EN_SHERPA=%~3"
set "EN_CUDA=%~4"
set "EN_DIRECTML=%~5"
set "BUILD_DIR=%PROJECT_DIR%build_windows_%VARIANT_NAME%"
set "DEST_DIR=%OUT_BASE%\%VARIANT_NAME%"

echo.
echo ---------------------------------------------------
echo [INFO] Building Variant: %VARIANT_NAME%
echo        (SAPI=%EN_SAPI%, SHERPA=%EN_SHERPA%, CUDA=%EN_CUDA%, DIRECTML=%EN_DIRECTML%)
echo ---------------------------------------------------

if not exist "%BUILD_DIR%" mkdir "%BUILD_DIR%"
cd /d "%BUILD_DIR%"

if exist "CMakeCache.txt" del /f /q "CMakeCache.txt" >nul 2>&1

:: Notice: CMAKE_BUILD_TYPE is removed here because VS uses --config below!
cmake -A x64 ^
  -DENABLE_SAPI=%EN_SAPI% ^
  -DENABLE_SHERPA=%EN_SHERPA% ^
  -DUSE_DIRECTML=%EN_DIRECTML% ^
  -DUSE_CUDA=%EN_CUDA% ^
  ..
if %ERRORLEVEL% neq 0 goto failed

cmake --build . --config Release --parallel %CORES%
if %ERRORLEVEL% neq 0 goto failed

:: Copy compiled binaries to WindowsVoice/bin
if exist "%DEST_DIR%" rd /s /q "%DEST_DIR%"
mkdir "%DEST_DIR%"
xcopy /Y /D /Q "bin\*" "%DEST_DIR%\" >nul

cd /d "%PROJECT_DIR%"
exit /b 0

:failed
echo.
echo [FAILURE] Build terminated due to errors in variant %VARIANT_NAME%.
exit /b 1