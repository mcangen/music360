#!/usr/bin/env bash
# Se ejecuta dentro del devkit (ver build.ps1). /src es el proyecto y /work un volumen de Linux.
set -euo pipefail
mode=${1:-build}
export JOBS=2 TUBE360_BUILD_ENV=/dev/null
deps=/opt/devkit/.deps/tube360/.work

# Copia las fuentes sin tocar lo compilado. rsync no viene en la imagen.
mkdir -p /work/music360
cd /work/music360
rm -rf client/src client/third_party client/shaders client/assets tests tools bench
(cd /src && tar cf - --exclude=.git --exclude=dist --exclude=.work --exclude='client/build*' --exclude=site --exclude=cast/node_modules .) | tar xf -
mkdir -p .work/src
cp -an "$deps"/src/mbedtls-3.6.8* "$deps"/src/curl-xenon* .work/src/

echo '== PC: pruebas'
cmake -S client -B client/build -DCMAKE_BUILD_TYPE=Release >/dev/null
cmake --build client/build -j"$JOBS"
tools/ci/checks.sh
[[ $mode != pc ]] || exit 0

echo '== Xbox 360: XEX'
export FFMPEG_PREFIX=$deps/ffmpeg-xbox
recipe=$(python3 tools/ffmpeg-x360/source-id.py --cc "$XSDK_TOOLCHAIN/bin/powerpc-xsdk-elf-gcc")
[[ $(cat "$FFMPEG_PREFIX/.tube360-source-id") == "$recipe" ]] || { echo 'La receta de FFmpeg no coincide con la imagen' >&2; exit 1; }
APP_NAME=${APP_NAME:-Music360} bash tools/build-xbox.sh
out=/src/dist/Music360
mkdir -p "$out"
cp client/build-x360/tube360-launcher.xex "$out/default.xex"
cp client/build-x360/tube360.xex "$out/tube360.xex"
cp client/assets/*.ttf LICENSE THIRD_PARTY.md README.md "$out/"
ls -l "$out"
sha256sum "$out"/*.xex
