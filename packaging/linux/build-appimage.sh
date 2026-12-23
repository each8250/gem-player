#!/bin/bash
# Build GemPlayer AppImage for Linux
# Usage: ./packaging/linux/build-appimage.sh

set -e

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
PROJECT_ROOT="$(cd "$SCRIPT_DIR/../.." && pwd)"

cd "$PROJECT_ROOT"

# Build if not already built
if [ ! -f build/GemPlayer ]; then
    echo "Building GemPlayer..."
    cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
    cmake --build build
fi

# Prepare AppDir
rm -rf AppDir
mkdir -p AppDir/usr/bin
cp build/GemPlayer AppDir/usr/bin/
cp packaging/io.github.each8250.GemPlayer.desktop AppDir/
cp packaging/icons/io.github.each8250.GemPlayer-256.png AppDir/io.github.each8250.GemPlayer.png

# Download linuxdeploy if needed
if ! command -v linuxdeploy &> /dev/null; then
    echo "Downloading linuxdeploy..."
    curl -sL -o linuxdeploy https://github.com/linuxdeploy/linuxdeploy/releases/download/continuous/linuxdeploy-x86_64.AppImage
    chmod +x linuxdeploy
fi

# Try linuxdeploy with qt plugin
if ./linuxdeploy --appdir AppDir --plugin qt --output appimage --exclude-library="*fcitx5*" 2>&1 | grep -q "Success"; then
    echo "AppImage created with linuxdeploy"
else
    # Fallback: manual build
    echo "linuxdeploy failed, using manual build..."
    rm -rf AppDir/usr/plugins/platforminputcontexts/libfcitx5*
    
    if ! command -v appimagetool &> /dev/null; then
        curl -sL -o appimagetool https://github.com/AppImage/AppImageKit/releases/download/continuous/appimagetool-x86_64.AppImage
        chmod +x appimagetool
    fi
    
    VERSION="$(grep -m1 'project(GemPlayer VERSION' CMakeLists.txt | sed -E 's/.*VERSION ([0-9.]+).*/\1/')"
    ./appimagetool AppDir "GemPlayer-${VERSION}-x86_64.AppImage"
    echo "AppImage created manually"
fi

ls -lh GemPlayer-*.AppImage 2>/dev/null || echo "No AppImage created"
