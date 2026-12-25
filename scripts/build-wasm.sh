#!/bin/sh
# Builds the web version into bin/wasm-out. The sources and compiler flags come
# from CMakeLists.txt, like in every other build.
set -e
cd "$(dirname "$0")/.."

case "$(uname -s)" in
  Darwin) shdc=osx ;;
  *) shdc=linux ;;
esac

mkdir -p bin/wasm-build bin/wasm-out
lib/sokol-tools-bin/bin/$shdc/sokol-shdc --input catedu/shaders/amalgamation.glsl --output catedu/shaders.hxx --slang glsl300es
emcmake cmake -S . -B bin/wasm-build -DCMAKE_BUILD_TYPE=Release -DENV_TYPE=NORMAL
cmake --build bin/wasm-build -j"${JOBS:-4}"
