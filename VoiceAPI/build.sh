#!/bin/bash
set -e

PROJECT_DIR=$(pwd)
CORES=$(nproc 2>/dev/null || echo 2)
OUT_BASE="${PROJECT_DIR}/bin/linux"

echo "==================================================="
echo "  VOICEAPI MOD: AUTOMATED LINUX BUILD SCRIPT"
echo "==================================================="

mkdir -p "$OUT_BASE"

build_variant() {
    VARIANT_NAME=$1
    EN_SAPI=$2
    EN_SHERPA=$3
    EN_CUDA=$4
    EN_DIRECTML=$5
    BUILD_DIR="${PROJECT_DIR}/build_linux_${VARIANT_NAME}"
    DEST_DIR="${OUT_BASE}/${VARIANT_NAME}"

    echo ""
    echo "---------------------------------------------------"
    echo "[INFO] Building Variant: ${VARIANT_NAME} "
    echo "       (SAPI=${EN_SAPI}, SHERPA=${EN_SHERPA}, CUDA=${EN_CUDA}, DIRECTML=${EN_DIRECTML})"
    echo "---------------------------------------------------"

    mkdir -p "$BUILD_DIR"
    cd "$BUILD_DIR"

    rm -f CMakeCache.txt

    cmake \
      -DENABLE_SAPI=${EN_SAPI} \
      -DENABLE_SHERPA=${EN_SHERPA} \
      -DUSE_CUDA=${EN_CUDA} \
      -DUSE_DIRECTML=${EN_DIRECTML} \
      -DCMAKE_BUILD_TYPE=Release \
      ..

    make -j"$CORES"

    rm -rf "$DEST_DIR"
    mkdir -p "$DEST_DIR"
    cp -r bin/* "$DEST_DIR/"

    cd "$PROJECT_DIR"
}

# SAPI is forced OFF on Linux builds regardless of what we pass,
# but we name them ALL to match the expected game load parameters.
build_variant "ALL_CPU" OFF ON OFF OFF
build_variant "ALL_CUDA" OFF ON ON OFF
build_variant "LIGHT" OFF OFF OFF OFF

echo ""
echo "==================================================="
echo "[SUCCESS] All Linux variants built successfully!"
echo "Installed to: $OUT_BASE"
echo "==================================================="