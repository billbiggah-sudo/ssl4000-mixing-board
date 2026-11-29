#!/bin/bash
# Double-click this file to build (first time only) and launch the
# Ssl4000Console standalone board on your Mac. No DAW needed — it
# opens as its own app and takes audio from your default input/output.
# First run needs internet (JUCE is downloaded once) and Xcode
# command-line tools + CMake. If CMake is missing, install it with:
#   brew install cmake
# or download it from https://cmake.org/download/
cd "$(dirname "$0")" || exit 1

if ! command -v cmake >/dev/null 2>&1; then
    echo "CMake is not installed on this Mac."
    echo "Install it with:  brew install cmake"
    echo "or from https://cmake.org/download/ (then re-run this file)."
    read -p "Press Enter to close"
    exit 1
fi

if [ ! -f build/CMakeCache.txt ]; then
    echo "First run: configuring (fetching JUCE 8, one time, needs internet)..."
    cmake -S . -B build -DCMAKE_BUILD_TYPE=Release || { echo "Configure failed."; read -p "Press Enter to close"; exit 1; }
fi

echo "Building..."
cmake --build build --config Release || { echo "Build failed."; read -p "Press Enter to close"; exit 1; }

echo "Launching the board..."
open "build/Ssl4000Console_artefacts/Release/Standalone/Ssl4000Console.app"
echo "The board is open. VST3/AU versions are in build/Ssl4000Console_artefacts/Release/ if you want them in a DAW."
