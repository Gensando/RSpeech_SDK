#!/bin/bash
set -e

PROJECT_DIR=$(pwd)
CORES=$(nproc 2>/dev/null || echo 2)
ONNX_VER="1.17.1"

echo "==================================================="
echo "  SHERPA-ONNX LINUX AUTOMATED BUILD SCRIPT"
echo "==================================================="
echo "Project Directory: $PROJECT_DIR"
echo "Cores to use:      $CORES"
echo "==================================================="
echo ""

# ==========================================
# PHASE 1: NORMAL (CPU) BUILD
# ==========================================
BUILD_DIR_CPU="${PROJECT_DIR}/build_linux_cpu"
INSTALL_DIR_CPU="${PROJECT_DIR}/install-linux"

echo "[INFO] Starting Normal (CPU) Build..."
mkdir -p "$BUILD_DIR_CPU"
cd "$BUILD_DIR_CPU"

rm -f CMakeCache.txt

cmake \
  -DSHERPA_ONNX_ENABLE_GPU=OFF \
  -DSHERPA_ONNX_ENABLE_TTS=ON \
  -DCMAKE_BUILD_TYPE=Release \
  -DSHERPA_ONNX_ENABLE_PORTAUDIO=OFF \
  -DBUILD_SHARED_LIBS=ON \
  -DCMAKE_INSTALL_PREFIX="$INSTALL_DIR_CPU" \
  -DBUILD_ESPEAK_NG_EXE=OFF \
  -DSHERPA_ONNX_BUILD_C_API_EXAMPLES=OFF \
  -DSHERPA_ONNX_ENABLE_BINARY=OFF \
  -DSHERPA_ONNX_ENABLE_TESTS=OFF \
  -DSHERPA_ONNX_ENABLE_PYTHON=OFF \
  -DSHERPA_ONNX_ENABLE_WEBSOCKET=OFF \
  -DSHERPA_ONNX_ENABLE_JNI=OFF \
  ..

make -j"$CORES"
make install

# ==========================================
# PHASE 2: CUDA BUILD
# ==========================================
BUILD_DIR_CUDA="${PROJECT_DIR}/build_linux_cuda"
INSTALL_DIR_CUDA="${PROJECT_DIR}/install-linux-cuda"

ONNX_ZIP="onnxruntime-linux-x64-gpu-${ONNX_VER}-patched.zip"
ONNX_DIR="${PROJECT_DIR}/onnxruntime-linux-x64-gpu-${ONNX_VER}-patched"

cd "$PROJECT_DIR"

if [ ! -d "$ONNX_DIR" ]; then
    echo ""
    echo "[INFO] Downloading ONNX Runtime GPU and CUDA libraries..."
    if [ ! -f "$ONNX_ZIP" ]; then
        wget -q --show-progress "https://github.com/csukuangfj/onnxruntime-libs/releases/download/v${ONNX_VER}/${ONNX_ZIP}"
    fi
    echo "[INFO] Extracting..."
    unzip -q -o "$ONNX_ZIP" -d "$PROJECT_DIR"
fi

echo ""
echo "[INFO] Starting CUDA Build..."
mkdir -p "$BUILD_DIR_CUDA"
cd "$BUILD_DIR_CUDA"

rm -f CMakeCache.txt

export SHERPA_ONNXRUNTIME_LIB_DIR="${ONNX_DIR}/lib"
export SHERPA_ONNXRUNTIME_INCLUDE_DIR="${ONNX_DIR}/include"

cmake \
  -DSHERPA_ONNX_ENABLE_GPU=ON \
  -DSHERPA_ONNX_ENABLE_TTS=ON \
  -DCMAKE_BUILD_TYPE=Release \
  -DSHERPA_ONNX_ENABLE_PORTAUDIO=OFF \
  -DBUILD_SHARED_LIBS=ON \
  -DCMAKE_INSTALL_PREFIX="$INSTALL_DIR_CUDA" \
  -DBUILD_ESPEAK_NG_EXE=OFF \
  -DSHERPA_ONNX_BUILD_C_API_EXAMPLES=OFF \
  -DSHERPA_ONNX_ENABLE_BINARY=OFF \
  -DSHERPA_ONNX_ENABLE_TESTS=OFF \
  -DSHERPA_ONNX_ENABLE_PYTHON=OFF \
  -DSHERPA_ONNX_ENABLE_WEBSOCKET=OFF \
  -DSHERPA_ONNX_ENABLE_JNI=OFF \
  ..

make -j"$CORES"
make install

# ==========================================
# PHASE 3: PACKAGE CUDA LIBRARIES
# ==========================================
echo ""
echo "[INFO] Copying CUDA, cuDNN, and ONNX shared libraries (.so) into the install folder..."
mkdir -p "$INSTALL_DIR_CUDA/lib"
cp -a "${ONNX_DIR}"/lib/*.so* "$INSTALL_DIR_CUDA/lib/"

echo ""
echo "==================================================="
echo "[SUCCESS] Both builds and installations completed!"
echo "CPU Folder:  $INSTALL_DIR_CPU"
echo "CUDA Folder: $INSTALL_DIR_CUDA"
echo "==================================================="