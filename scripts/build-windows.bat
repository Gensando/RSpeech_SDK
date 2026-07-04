@echo off
setlocal enabledelayedexpansion

set "CORES=4"
set "PROJECT_DIR=%~dp0"
set "ONNX_VER=1.26.0"

:: Normalize PROJECT_DIR to use forward slashes for CMake to prevent escape sequence warnings
set "PROJECT_DIR_CMAKE=%PROJECT_DIR:\=/%"

echo ===================================================
echo   SHERPA-ONNX WINDOWS AUTOMATED BUILD SCRIPT
echo ===================================================
echo Project Directory: %PROJECT_DIR%
echo Cores to use:      %CORES%
echo ===================================================
echo.

:: ==========================================
:: PHASE 1: NORMAL (CPU) BUILD
:: ==========================================
set "BUILD_DIR_CPU=%PROJECT_DIR%build_cpu"
set "INSTALL_DIR_CPU=%PROJECT_DIR%install-windows"

echo [INFO] Starting Normal (CPU) Build...
if not exist "%BUILD_DIR_CPU%" mkdir "%BUILD_DIR_CPU%"
cd /d "%BUILD_DIR_CPU%"

if exist "CMakeCache.txt" del /f /q "CMakeCache.txt" >nul 2>&1

cmake -A x64 ^
  -DSHERPA_ONNX_ENABLE_GPU=OFF ^
  -DSHERPA_ONNX_ENABLE_TTS=ON ^
  -DSHERPA_ONNX_USE_STATIC_CRT=ON ^
  -DCMAKE_BUILD_TYPE=Release ^
  -DSHERPA_ONNX_ENABLE_PORTAUDIO=OFF ^
  -DBUILD_SHARED_LIBS=ON ^
  -DCMAKE_INSTALL_PREFIX="%INSTALL_DIR_CPU%" ^
  -DBUILD_ESPEAK_NG_EXE=OFF ^
  -DSHERPA_ONNX_BUILD_C_API_EXAMPLES=OFF ^
  -DSHERPA_ONNX_ENABLE_BINARY=OFF ^
  -DSHERPA_ONNX_ENABLE_TESTS=OFF ^
  -DSHERPA_ONNX_ENABLE_PYTHON=OFF ^
  -DSHERPA_ONNX_ENABLE_WEBSOCKET=OFF ^
  -DSHERPA_ONNX_ENABLE_JNI=OFF ^
  ..

if %ERRORLEVEL% neq 0 goto failed
cmake --build . --config Release --parallel %CORES%
if %ERRORLEVEL% neq 0 goto failed
cmake --build . --config Release --target install
if %ERRORLEVEL% neq 0 goto failed

:: ==========================================
:: PHASE 2: CUDA BUILD
:: ==========================================
set "BUILD_DIR_CUDA=%PROJECT_DIR%build_cuda"
set "INSTALL_DIR_CUDA=%PROJECT_DIR%install-windows-cuda"
set "ONNX_ZIP=onnxruntime-win-x64-gpu-%ONNX_VER%.zip"
set "ONNX_DIR=%PROJECT_DIR%onnxruntime-win-x64-gpu-%ONNX_VER%"
set "ONNX_DIR_CMAKE=%PROJECT_DIR_CMAKE%onnxruntime-win-x64-gpu-%ONNX_VER%"

cd /d "%PROJECT_DIR%"

if not exist "%ONNX_DIR%" (
    echo.
    echo [INFO] Downloading ONNX Runtime GPU and CUDA libraries...
    if not exist "%ONNX_ZIP%" (
        powershell -Command "Invoke-WebRequest -Uri 'https://github.com/microsoft/onnxruntime/releases/download/v%ONNX_VER%/%ONNX_ZIP%' -OutFile '%ONNX_ZIP%'"
    )
    echo [INFO] Extracting...
    powershell -Command "Expand-Archive -Path '%ONNX_ZIP%' -DestinationPath '%PROJECT_DIR%' -Force"
)
echo.
echo [INFO] Starting CUDA Build...
if not exist "%BUILD_DIR_CUDA%" mkdir "%BUILD_DIR_CUDA%"
cd /d "%BUILD_DIR_CUDA%"

:: Using forward slashes for CMake specifically so it doesn't crash on \M (E:\Modding)
set "SHERPA_ONNXRUNTIME_LIB_DIR=%ONNX_DIR_CMAKE%/lib"
set "SHERPA_ONNXRUNTIME_INCLUDE_DIR=%ONNX_DIR_CMAKE%/include"

if exist "CMakeCache.txt" del /f /q "CMakeCache.txt" >nul 2>&1

cmake -A x64 ^
  -DSHERPA_ONNX_ENABLE_GPU=ON ^
  -DSHERPA_ONNX_ENABLE_TTS=ON ^
  -DSHERPA_ONNX_USE_STATIC_CRT=ON ^
  -DCMAKE_BUILD_TYPE=Release ^
  -DSHERPA_ONNX_ENABLE_PORTAUDIO=OFF ^
  -DBUILD_SHARED_LIBS=ON ^
  -DCMAKE_INSTALL_PREFIX="%INSTALL_DIR_CUDA%" ^
  -DBUILD_ESPEAK_NG_EXE=OFF ^
  -DSHERPA_ONNX_BUILD_C_API_EXAMPLES=OFF ^
  -DSHERPA_ONNX_ENABLE_BINARY=OFF ^
  -DSHERPA_ONNX_ENABLE_TESTS=OFF ^
  -DSHERPA_ONNX_ENABLE_PYTHON=OFF ^
  -DSHERPA_ONNX_ENABLE_WEBSOCKET=OFF ^
  -DSHERPA_ONNX_ENABLE_JNI=OFF ^
  ..

if %ERRORLEVEL% neq 0 goto failed
cmake --build . --config Release --parallel %CORES%
if %ERRORLEVEL% neq 0 goto failed
cmake --build . --config Release --target install
if %ERRORLEVEL% neq 0 goto failed

:: ==========================================
:: PHASE 3: PACKAGE CUDA LIBRARIES
:: ==========================================
echo.
echo [INFO] Copying CUDA, cuDNN, and ONNX DLLs into the install folder...
if not exist "%INSTALL_DIR_CUDA%\bin" mkdir "%INSTALL_DIR_CUDA%\bin"
xcopy /Y /D "%ONNX_DIR%\lib\*.dll" "%INSTALL_DIR_CUDA%\bin\" >nul
xcopy /Y /D "%ONNX_DIR%\lib\*.lib" "%INSTALL_DIR_CUDA%\lib\" >nul


:: ==========================================
:: PHASE 4: DIRECTML BUILD
:: ==========================================
set "BUILD_DIR_DML=%PROJECT_DIR%build_directml"
set "INSTALL_DIR_DML=%PROJECT_DIR%install-windows-directml"

:: CRITICAL FIX: Unset CUDA variables so they don't corrupt the DirectML build!
set "SHERPA_ONNXRUNTIME_LIB_DIR="
set "SHERPA_ONNXRUNTIME_INCLUDE_DIR="

cd /d "%PROJECT_DIR%"

echo.
echo [INFO] Starting DirectML Build...
if not exist "%BUILD_DIR_DML%" mkdir "%BUILD_DIR_DML%"
cd /d "%BUILD_DIR_DML%"

if exist "CMakeCache.txt" del /f /q "CMakeCache.txt" >nul 2>&1

cmake -A x64 ^
  -DSHERPA_ONNX_ENABLE_GPU=OFF ^
  -DSHERPA_ONNX_ENABLE_DIRECTML=ON ^
  -DSHERPA_ONNX_ENABLE_TTS=ON ^
  -DSHERPA_ONNX_USE_STATIC_CRT=ON ^
  -DCMAKE_BUILD_TYPE=Release ^
  -DSHERPA_ONNX_ENABLE_PORTAUDIO=OFF ^
  -DBUILD_SHARED_LIBS=ON ^
  -DCMAKE_INSTALL_PREFIX="%INSTALL_DIR_DML%" ^
  -DBUILD_ESPEAK_NG_EXE=OFF ^
  -DSHERPA_ONNX_BUILD_C_API_EXAMPLES=OFF ^
  -DSHERPA_ONNX_ENABLE_BINARY=OFF ^
  -DSHERPA_ONNX_ENABLE_TESTS=OFF ^
  -DSHERPA_ONNX_ENABLE_PYTHON=OFF ^
  -DSHERPA_ONNX_ENABLE_WEBSOCKET=OFF ^
  -DSHERPA_ONNX_ENABLE_JNI=OFF ^
  ..

if %ERRORLEVEL% neq 0 goto failed
cmake --build . --config Release --parallel %CORES%
if %ERRORLEVEL% neq 0 goto failed
cmake --build . --config Release --target install
if %ERRORLEVEL% neq 0 goto failed

:: ==========================================
:: PHASE 5: PACKAGE DIRECTML LIBRARIES
:: ==========================================
echo.
echo [INFO] Copying DirectML and ONNX DLLs into the install folder...
if not exist "%INSTALL_DIR_DML%\bin" mkdir "%INSTALL_DIR_DML%\bin"

:: Grab the dynamically downloaded libraries from the _deps folder
if exist "%BUILD_DIR_DML%\_deps\onnxruntime-src\runtimes\win-x64\native\*.dll" (
    xcopy /Y /D "%BUILD_DIR_DML%\_deps\onnxruntime-src\runtimes\win-x64\native\*.dll" "%INSTALL_DIR_DML%\bin\" >nul
)
if exist "%BUILD_DIR_DML%\_deps\directml-src\bin\x64-win\*.dll" (
    xcopy /Y /D "%BUILD_DIR_DML%\_deps\directml-src\bin\x64-win\*.dll" "%INSTALL_DIR_DML%\bin\" >nul
)
if exist "%BUILD_DIR_DML%\bin\Release\*.dll" (
    xcopy /Y /D "%BUILD_DIR_DML%\bin\Release\*.dll" "%INSTALL_DIR_DML%\bin\" >nul
)

echo.
echo ===================================================
echo [SUCCESS] All builds and installations completed!
echo CPU Folder:      %INSTALL_DIR_CPU%
echo CUDA Folder:     %INSTALL_DIR_CUDA%
echo DirectML Folder: %INSTALL_DIR_DML%
echo ===================================================
goto end

:failed
echo.
echo ===================================================
echo [FAILURE] Build terminated due to errors.
echo ===================================================

:end
pause