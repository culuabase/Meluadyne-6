#!/usr/bin/env bash
set -e
VERSION="1.2.6"
PKG_DIR="MeLuadyne_v${VERSION}_ARA2_VST3_macOS_Universal"
echo "=== Building MeLuadyne v${VERSION} (ARA2 VST3 for Cubase macOS) ==="
cmake -B "build_v${VERSION}" -G Xcode -DCMAKE_BUILD_TYPE=Release -DCMAKE_OSX_ARCHITECTURES="arm64;x86_64"
cmake --build "build_v${VERSION}" --config Release -j
mkdir -p "$PKG_DIR"
cp -r "build_v${VERSION}/MeLuadyne_artefacts/Release/VST3/MeLuadyne_v${VERSION}.vst3" "$PKG_DIR/"
echo "Done! Copy ${PKG_DIR}/MeLuadyne_v${VERSION}.vst3 vao ~/Library/Audio/Plug-Ins/VST3/"
