#!/bin/zsh
# Configure + build. Usage: ./build.sh [target]   (default: all)
#   INSTALL=1 ./build.sh   also copies AU/VST3 to ~/Library/Audio/Plug-Ins
set -e
cd "$(dirname "$0")"

# Workaround for this machine: the Command Line Tools carry a stale, partial
# libc++ header directory (usr/include/c++/v1) that shadows the complete one
# inside the SDK, so <algorithm> etc. are "not found". Point the compiler at
# the SDK's libc++ explicitly. Harmless on a healthy toolchain.
SDK="${SDKROOT:-$(ls -d /Library/Developer/CommandLineTools/SDKs/MacOSX26*.sdk 2>/dev/null | tail -1)}"
[[ -d "$SDK" ]] || SDK="$(xcrun --show-sdk-path)"
export SDKROOT="$SDK"
export CXXFLAGS="-stdlib++-isystem $SDK/usr/include/c++/v1"
export OBJCXXFLAGS="$CXXFLAGS"

cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_OSX_SYSROOT="$SDK" \
      -DTAPEA80_INSTALL=${INSTALL:-0}
cmake --build build ${1:+--target $1}
