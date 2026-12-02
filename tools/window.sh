#!/usr/bin/env bash
# Abre Music360 (compilación de PC) en una ventana de Windows a través de WSLg. Lo llama abrir.ps1.
set -euo pipefail
ls /usr/share/vulkan/icd.d/lvp_icd* >/dev/null 2>&1 || dpkg -i /work/debs/mesa-vulkan-drivers_*.deb >/dev/null
app=/work/music360/client/build/tube360
[[ -x $app ]] || { echo 'Primero compila: .\build.ps1 -Mode pc' >&2; exit 1; }
# Carpeta propia que se conserva entre aperturas: ajustes, cuenta y recientes.
assets=/work/ventana; mkdir -p "$assets"
cp -u /work/music360/client/assets/*.ttf "$assets/"
[[ -f $assets/settings.txt ]] || printf 'lang=es\nsound=tv\nserver=off\nerror_reports=off\n' > "$assets/settings.txt"
export HOME=$assets/home XDG_CONFIG_HOME=$assets/config XDG_CACHE_HOME=$assets/cache
export DISPLAY=:0 SDL_VIDEO_DRIVER=x11 PULSE_SERVER=unix:/mnt/wslg/PulseServer SDL_AUDIO_DRIVER=pulseaudio
export XT_CAST_DISABLE=1 XT_ASSETS=$assets
exec "$app"
