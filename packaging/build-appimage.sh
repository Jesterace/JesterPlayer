#!/usr/bin/env bash
set -euo pipefail

APP=JesterPlayer
APP_LOWER=jesterplayer
ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
TOOLS_DIR="$ROOT_DIR/tools"
APPDIR="$ROOT_DIR/AppDir"
DIST_DIR="$ROOT_DIR/dist"

LINUXDEPLOY="$TOOLS_DIR/linuxdeploy-x86_64.AppImage"
QT_PLUGIN="$TOOLS_DIR/linuxdeploy-plugin-qt-x86_64.AppImage"

mkdir -p "$TOOLS_DIR" "$DIST_DIR"

if [ ! -x "$LINUXDEPLOY" ]; then
    echo "Downloading linuxdeploy..."
    curl -L \
        -o "$LINUXDEPLOY" \
        "https://github.com/linuxdeploy/linuxdeploy/releases/download/continuous/linuxdeploy-x86_64.AppImage"
    chmod +x "$LINUXDEPLOY"
fi

if [ ! -x "$QT_PLUGIN" ]; then
    echo "Downloading linuxdeploy Qt plugin..."
    curl -L \
        -o "$QT_PLUGIN" \
        "https://github.com/linuxdeploy/linuxdeploy-plugin-qt/releases/download/continuous/linuxdeploy-plugin-qt-x86_64.AppImage"
    chmod +x "$QT_PLUGIN"
fi

cd "$ROOT_DIR"

echo "Cleaning old build/AppDir..."
rm -rf build-appimage "$APPDIR"

echo "Configuring..."
cmake -S . -B build-appimage -G Ninja -DCMAKE_INSTALL_PREFIX=/usr

echo "Building..."
cmake --build build-appimage

echo "Installing into AppDir..."
DESTDIR="$APPDIR" cmake --install build-appimage

echo "Fixing AppImage desktop Exec line..."
sed -i 's|^Exec=.*|Exec=jesterplayer|' "$APPDIR/usr/share/applications/jesterplayer.desktop"

echo "Building AppImage..."
export OUTPUT="$DIST_DIR/${APP}-x86_64.AppImage"

# Arch/EndeavourOS libraries may contain newer ELF RELR sections.
# linuxdeploy's bundled strip can fail on those, so disable stripping.
export NO_STRIP=1

# Avoid Qt Multimedia FFmpeg plugin crash inside AppImage on Arch/EndeavourOS.
export QT_MEDIA_BACKEND=gstreamer

# Help linuxdeploy-plugin-qt find Qt 6 on Arch/EndeavourOS.
export QMAKE="${QMAKE:-$(command -v qmake6 || command -v qmake || true)}"

if [ -z "$QMAKE" ]; then
    echo "ERROR: Could not find qmake6 or qmake."
    echo "Install qt6-base and try again."
    exit 1
fi

echo "Using QMAKE=$QMAKE"

"$LINUXDEPLOY" \
    --appdir "$APPDIR" \
    --executable "$APPDIR/usr/bin/$APP_LOWER" \
    --desktop-file "$APPDIR/usr/share/applications/$APP_LOWER.desktop" \
    --icon-file "$APPDIR/usr/share/icons/hicolor/scalable/apps/$APP_LOWER.svg" \
    --plugin qt \
    --output appimage

chmod +x "$OUTPUT"

echo
echo "Built:"
echo "$OUTPUT"
