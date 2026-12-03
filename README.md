# Music360

Reproductor de YouTube Music para Xbox 360 (RGH/JTAG), con la interfaz de M360.

Music360 es un fork de [Tube360](https://github.com/revive360/tube360) (MIT), hecho con el visto bueno de su autor.
Usa el cliente de YouTube, el reproductor de audio y la cuenta de Tube360, y arranca directamente en música.

> Estado: se compila y se prueba en PC. **Todavía no está probado en una consola real.**

## Qué hace

- Inicio, Explorar (listas de éxitos), Buscar y Biblioteca de YouTube Music.
- Artistas, álbumes, listas, música que te gusta e historial (estos tres últimos con la cuenta iniciada).
- Reproductor con portada, letra grande y cola; la música sigue sonando mientras navegas.
- Letras sincronizadas con el audio (ver «Letras»).

## Instalar

1. Copia la carpeta `dist/Music360` entera a un USB o al disco duro de la consola.
2. Abre `default.xex` desde Aurora, FSD o XeXMenu.
3. Para tu biblioteca: Configuración > Cuenta, y sigue el código en el teléfono o el ordenador.

## Mando

| Botón | Navegando | Reproductor |
|---|---|---|
| A | Abrir | Usar el botón elegido |
| B | Volver | Volver a navegar (la música sigue) |
| X | Pausa (con música sonando) | Pausa |
| Y | Buscar | — |
| LB / RB | Canción anterior / siguiente | Canción anterior / siguiente |
| View | Abrir el reproductor | Detener la música |

## Letras

Se buscan en este orden y se usa la primera con tiempos:

1. [Better Lyrics](https://better-lyrics.boidu.dev/): API pública, letras por sílaba (sin clave solo responde lo que ya tiene en caché).
2. Unison: catálogo de la comunidad de Better Lyrics.
3. [LRCLIB](https://lrclib.net): letras por línea.
4. YouTube Music: texto sin tiempos.

Configuración > Letras permite usar solo YouTube Music o solo LRCLIB.

## Diferencias con Tube360

- Sin vídeo, Shorts, SponsorBlock, Cast desde el teléfono ni servidor auxiliar.
- No instala actualizaciones de Tube360 (pondrían Tube360 encima) ni envía informes de error a su servidor.
- Sí recibe las reglas de YouTube firmadas por Tube360, que mantienen la reproducción funcionando.
- Title ID propio: `0x4D553336`.

## Compilar

Necesita Docker Desktop. Usa la imagen oficial del devkit de Tube360.

```powershell
.\build.ps1           # pruebas de PC + XEX en dist\Music360
.\build.ps1 -Mode pc  # solo pruebas de PC
.\abrir.ps1           # abre la versión de PC en una ventana (teclado: flechas, Enter = A, Esc = B)
```

La auditoría y el plan de migración están en [docs/MUSIC360-AUDITORIA.md](docs/MUSIC360-AUDITORIA.md).

## Licencia

MIT, como Tube360 (ver [LICENSE](LICENSE) y [THIRD_PARTY.md](THIRD_PARTY.md)). El código y los avisos de Tube360 se conservan.
