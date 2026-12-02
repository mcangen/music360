# Compila Music360 dentro de la imagen oficial del devkit. Necesita Docker Desktop abierto.
#   .\build.ps1          pruebas de PC + XEX, deja lista la carpeta dist\Music360
#   .\build.ps1 -Mode pc solo pruebas de PC
param([ValidateSet('build','pc')][string]$Mode = 'build')
$ErrorActionPreference = 'Stop'
$image = (Get-Content "$PSScriptRoot\.github\devkit-image.txt" -Raw).Trim()
# El volumen guarda la compilacion dentro de Linux: es mucho mas rapido que una carpeta de Windows.
docker run --rm --memory 4g --cpus 2 -v "${PSScriptRoot}:/src" -v music360-build:/work $image bash /src/tools/docker-build.sh $Mode
if ($LASTEXITCODE -ne 0) { throw "La compilacion fallo (codigo $LASTEXITCODE)" }
