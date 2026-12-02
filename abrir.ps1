# Abre Music360 en una ventana para usarla con el teclado (necesita Docker Desktop y haber compilado con .\build.ps1).
# Flechas = mover, Enter = A, Esc = B, Retroceso = X, Tab = Y, F2 = Start, F10 = Back, RePág/AvPág = LB/RB, Q/E = LT/RT.
$ErrorActionPreference = 'Stop'
$image = (Get-Content "$PSScriptRoot\.github\devkit-image.txt" -Raw).Trim()
docker run --rm --memory 2g -v music360-build:/work `
  -v /run/desktop/mnt/host/wslg/.X11-unix:/tmp/.X11-unix -v /run/desktop/mnt/host/wslg:/mnt/wslg `
  $image bash /work/music360/tools/window.sh
