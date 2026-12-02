#!/usr/bin/env bash
# Captura de pantalla en PC, dentro del devkit, tras ./build.ps1.
#   bash /src/tools/shot.sh <nombre> [teclas XT_KEYS] [ms]
# Usa la red real (inicio público de YouTube Music); deja /src/dist/shots/<nombre>.png.
set -euo pipefail
# Vulkan por software (lavapipe): el .deb vive en el volumen, la imagen no lo trae.
ls /usr/share/vulkan/icd.d/lvp_icd* >/dev/null 2>&1 || dpkg -i /work/debs/mesa-vulkan-drivers_*.deb >/dev/null
name=${1:?nombre}; keys=${2:-}; ms=${3:-9000}
assets=/work/shots/$name; rm -rf "$assets"; mkdir -p "$assets" /src/dist/shots
cp /work/music360/client/assets/*.ttf "$assets/"
printf 'lang=es\nsound=tv\nserver=off\nerror_reports=off\n' > "$assets/settings.txt"
HOME=$assets/home XDG_CONFIG_HOME=$assets/config XDG_CACHE_HOME=$assets/cache SDL_VIDEO_DRIVER=offscreen \
SDL_AUDIO_DRIVER=dummy XT_CAST_DISABLE=1 XT_ASSETS=$assets XT_KEYS=$keys XT_KEYS_MS=400 \
XT_SHOT=$assets/screen.ppm XT_SHOT_MS=$ms timeout 100 /work/music360/client/build/tube360 > "$assets/app.log" 2>&1 || true
grep -a "captura nav" "$assets/app.log" || tail -5 "$assets/app.log"
python3 /src/tools/ppm2png.py "$assets/screen.ppm" "/src/dist/shots/$name.png"
