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
mkdir -p AppDir/usr/bin AppDir/usr/share/applications \
    AppDir/usr/share/icons/hicolor/256x256/apps
cp build/GemPlayer AppDir/usr/bin/
cp packaging/io.github.each8250.GemPlayer.desktop AppDir/usr/share/applications/
cp packaging/icons/io.github.each8250.GemPlayer-256.png \
    AppDir/usr/share/icons/hicolor/256x256/apps/io.github.each8250.GemPlayer.png

# Download linuxdeploy and qt plugin if needed
if [ ! -f linuxdeploy ]; then
    echo "Downloading linuxdeploy..."
    curl -fsSL -o linuxdeploy https://github.com/linuxdeploy/linuxdeploy/releases/download/continuous/linuxdeploy-x86_64.AppImage
    chmod +x linuxdeploy
fi
if [ ! -f linuxdeploy-plugin-qt ]; then
    echo "Downloading linuxdeploy-plugin-qt..."
    curl -fsSL -o linuxdeploy-plugin-qt https://github.com/linuxdeploy/linuxdeploy-plugin-qt/releases/download/continuous/linuxdeploy-plugin-qt-x86_64.AppImage
    chmod +x linuxdeploy-plugin-qt
fi

# linuxdeploy finds its plugins on PATH; APPIMAGE_EXTRACT_AND_RUN avoids FUSE.
export PATH="$PWD:$PATH"
export APPIMAGE_EXTRACT_AND_RUN=1
export NO_STRIP=1
QMAKE_BIN="$(command -v qmake6 || command -v qmake || true)"
if [ -n "$QMAKE_BIN" ]; then export QMAKE="$QMAKE_BIN"; fi

# qmlimportscanner cannot resolve the app's own compiled QML module
# (GemPlayer); scan a copy without that self-import so linuxdeploy bundles
# the Qt Quick modules the app actually needs.
QML_SCAN_DIR="$(mktemp -d)"
trap 'rm -rf "$QML_SCAN_DIR"' EXIT
cp qml/*.qml "$QML_SCAN_DIR/"
sed -i '/^import GemPlayer$/d' "$QML_SCAN_DIR"/*.qml
export QML_SOURCES_PATHS="$QML_SCAN_DIR"

if ./linuxdeploy --appdir AppDir --plugin qt --output appimage --exclude-library="*fcitx5*"; then
    if [ -f GemPlayer-x86_64.AppImage ]; then
        VERSION="$(grep -m1 'project(GemPlayer VERSION' CMakeLists.txt | sed -E 's/.*VERSION ([0-9.]+).*/\1/')"
        mv -f GemPlayer-x86_64.AppImage "GemPlayer-${VERSION}-x86_64.AppImage"
    fi
    echo "AppImage created with linuxdeploy"
else
    # Fallback: manual build
    echo "linuxdeploy failed, using manual build..."
    rm -rf AppDir/usr/plugins/platforminputcontexts/libfcitx5*
    
    if [ ! -f appimagetool ]; then
        curl -fsSL -o appimagetool https://github.com/AppImage/AppImageKit/releases/download/continuous/appimagetool-x86_64.AppImage
        chmod +x appimagetool
    fi
    
    # appimagetool requires AppRun and root-level metainfo files.
    ln -sf usr/bin/GemPlayer AppDir/AppRun
    cp packaging/io.github.each8250.GemPlayer.desktop AppDir/
    cp packaging/icons/io.github.each8250.GemPlayer-256.png AppDir/io.github.each8250.GemPlayer.png
    VERSION="$(grep -m1 'project(GemPlayer VERSION' CMakeLists.txt | sed -E 's/.*VERSION ([0-9.]+).*/\1/')"
    ./appimagetool AppDir "GemPlayer-${VERSION}-x86_64.AppImage"
    echo "AppImage created manually"
fi

ls -lh GemPlayer-*.AppImage 2>/dev/null || echo "No AppImage created"
