#!/bin/bash
# Builds PESER on this Mac and installs it for the current user.
set -euo pipefail
cd "$(dirname "$0")"

if [ "$(uname)" != "Darwin" ]; then echo "This script is for Macs."; exit 1; fi
if ! xcode-select -p >/dev/null 2>&1; then
  xcode-select --install || true
  echo "Apple's free developer tools are needed. Click Install in the window that opened,"
  echo "wait for it to finish, then run the same line again."
  exit 1
fi

CMAKE="$(command -v cmake || true)"
if [ -z "$CMAKE" ]; then
  CMAKE="$PWD/.tools/CMake.app/Contents/bin/cmake"
  if [ ! -x "$CMAKE" ]; then
    echo "Getting CMake (kept inside this folder)..."
    mkdir -p .tools
    curl -fL --progress-bar -o .tools/cmake.tar.gz https://github.com/Kitware/CMake/releases/download/v3.31.6/cmake-3.31.6-macos-universal.tar.gz
    tar -xzf .tools/cmake.tar.gz -C .tools --strip-components 1
  fi
fi

JUCE_COMMIT=2c30378c68f3a28774cb91b27bd2321992767d96
if [ "$(git -C JUCE rev-parse HEAD 2>/dev/null || true)" != "$JUCE_COMMIT" ] || [ ! -f JUCE/CMakeLists.txt ]; then
  echo "Getting JUCE..."
  [ -d JUCE/.git ] || git init -q JUCE
  git -C JUCE fetch -q --depth 1 https://github.com/juce-framework/JUCE "$JUCE_COMMIT"
  git -C JUCE checkout -q FETCH_HEAD
fi

echo "Building PESER. This takes a few minutes..."
"$CMAKE" -B build -DCMAKE_BUILD_TYPE=Release -DCMAKE_OSX_ARCHITECTURES="$(uname -m)" -DCOPY_AFTER_BUILD=FALSE > build.log 2>&1 \
  && "$CMAKE" --build build --config Release --target Peser_VST3 PeserTest -j "$(sysctl -n hw.ncpu)" >> build.log 2>&1 \
  || { echo "The build stopped. The last lines were:"; tail -25 build.log; exit 1; }

echo "Testing..."
./build/PeserTest_artefacts/Release/PeserTest >> build.log 2>&1 || { echo "A test failed:"; grep FAIL build.log; exit 1; }

PLUGIN="build/Peser_artefacts/Release/VST3/PESER.vst3"
codesign --force --deep -s - "$PLUGIN" >> build.log 2>&1
DEST="$HOME/Library/Audio/Plug-Ins/VST3"
mkdir -p "$DEST"
rm -rf "$DEST/PESER.vst3"
ditto "$PLUGIN" "$DEST/PESER.vst3"
echo
echo "Done. PESER is installed. In Live, open Settings > Plug-Ins and click Rescan."
