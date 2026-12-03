# Music360: auditoría de M360 y Tube360

Fecha: 2026-12-01. Base: Tube360 `upstream/main` (d4324c5, v0.3.3) y M360 0.2.0.

## Hallazgo principal

M360 nació de una versión anterior del código de Tube360, así que comparten el núcleo:

| Archivo | Diferencia M360 ↔ Tube360 |
|---|---|
| `gfx.hpp` (Vulkan, texto, rectángulos, degradados) | 27 líneas |
| `net.hpp` | idéntico |
| `yt/https.cpp`, `yt/thread.hpp` | misma base, Tube360 más nuevo |
| `startup*.hpp`, `boot_*`, `video_policy.*`, `display_layout.hpp` | misma base |

Y Tube360 ya tiene un **modo YouTube Music** completo (`WEB_REMIX` en `yt/catalog.hpp`): inicio de música,
biblioteca, «Música que te gusta», historial (`FEmusic_last_played`), listas, letras de texto plano
(`/api/nav/lyrics`, `musicDescriptionShelfRenderer`) y un reproductor solo de audio (`music_player.hpp`, AAC).

Conclusión: **Music360 = Tube360 arrancando en su modo música, con las pantallas de M360 encima.**
No hay que portar un catálogo ni un motor de audio; hay que portar la interfaz y las letras sincronizadas.

## Mapa de módulos

| M360 | Tube360 | Decisión |
|---|---|---|
| `ui.hpp` (113 l.: glass, label, spinner, hints, Input, Keyboard) | `namespace ui` dentro de `main.cpp`, `icons.hpp`, `search_ui.hpp` | **Portar** las funciones de dibujo de M360 a un `music_ui.hpp`; usar `Input` y teclado de Tube360. |
| `main.cpp` (1393 l.: pantallas Inicio/Explorar/Buscar/Biblioteca/Reproductor/Cola) | `main.cpp` (2900 l.: bucle, rail, ajustes, cuenta, Cast, Nest, actualizaciones) | **Mantener** el bucle de Tube360; **mover** cada pantalla de M360 a funciones de dibujo llamadas desde ahí. |
| `audio.hpp` (FFmpeg + SDL, MP3/M4A/FLAC, local y Audius) | `music_player.hpp` + `player.hpp` + `yt/media.hpp` (`PackedAudio`, `RangeFile`) | **Usar Tube360.** De M360 solo interesa la lectura de archivos locales; Tube360 ya tiene `local_library*.hpp`. |
| `music.hpp` (Audius) | `yt/catalog.hpp` (WEB_REMIX) + `yt/search.hpp` | **Usar Tube360.** Audius queda fuera de Music360 (sigue en M360). |
| `lyrics.hpp` (LRCLIB, LRC sincronizado, `current(position)`) | `/api/nav/lyrics` (texto plano, sin tiempos) | **Portar M360** como fuente sincronizada; YouTube Music como texto plano. |
| `queue.hpp` (56 l.: aleatorio, repetir) | `Navigation::queue`, `MusicNavigation` (`queueIndex`, `localQueue`) | **Usar Tube360** y añadir aleatorio/repetir de M360 si faltan. |
| `art.hpp` (color de acento de la carátula, ruido y deformación) | `music_shortcut_art.hpp`, miniaturas en `navigation.hpp` | **Portar M360** (fondo animado del reproductor). Sin dependencias de red. |
| `local.hpp` (carpeta `musica`, `validPath`) | `local_library.hpp`, `local_library_worker.hpp`, `local_library_ui.hpp` | **Usar Tube360**; revisar que valide rutas igual que `local::validPath`. |
| `store.hpp` (favoritos/historial locales) | cuenta de YouTube (TV-code) + `local_library` | **Usar Tube360**: favoritos e historial vienen de la cuenta. |

## Dependencias de vídeo que hay que conservar al principio

`music::Player` hereda de `player::Player` (vídeo). Por eso en la fase 3 no se borra nada de vídeo:
`player.hpp`, `player_h264.hpp`, `h264*.hpp`, `decoded_video.hpp`, `gfx_video_memory.hpp`,
`video_policy.*` y el shader `video.frag` siguen enlazados hasta que el reproductor de audio se separe (fase 7).

Módulos que **no** usa la música y se pueden quitar en la fase 7 si nada más los llama:
`sponsorblock*`, `captions.hpp`, `quality_*`, `player_ui*.hpp`, `seek_hold.hpp`, `audio_tempo.hpp`,
`h264*`, `cast/` (Cast del móvil, a decidir), `nest*` (altavoz Nest, a decidir).

## Servicios del autor original

| Servicio | Estado en Music360 |
|---|---|
| Reglas de YouTube firmadas (`raw.githubusercontent.com/revive360/tube360/rules/`) | **Se mantienen**: son las que hacen que YouTube siga funcionando y van firmadas. |
| Actualizaciones de la app (`app.json` del mismo sitio) | **Desactivadas**: instalarían Tube360 encima de Music360. |
| Informes de error (`tube360.hypermind.space/api/report`) | **Desactivados**: llegarían al servidor de Tube360 con datos de otra app. |

Si el autor quiere otra cosa (por ejemplo, un canal de reglas o de informes para Music360), se cambia aquí.

## Plan de migración

1. **Fase 3.** Nombre, Title ID `0x4D553336` ("MU36"; distinto de Tube360 `0x58545542` y de M360 `0x584D3336`),
   arranque directo en el modo música, barra lateral sin Suscripciones ni Biblioteca de vídeo.
2. **Fase 4.** `music_ui.hpp` con el dibujo de M360 → Inicio, Explorar, Buscar, Biblioteca, Reproductor, Cola,
   alimentados por `yt::catalog::Page`.
3. **Fase 5.** Ya existe en Tube360; solo conectar cada pantalla a su `browseId` y mostrar los errores de `catalog`.
4. **Fase 6.** `lyrics.hpp` de M360 con el reloj `pl.position()`; ajuste `lyrics = youtube|lrclib`.
5. **Fase 7.** Separar `music::Player` de `player::Player` y borrar lo que quede sin llamadas.
6. **Fase 8.** Solo en consola real.

## Estado de la Fase 4 (2026-12-01)

Hecho, sin copiar código de M360 (solo su aspecto: colores, medidas y disposición), así que Music360 sigue siendo MIT:

- Paleta de M360 en `ui::` (fondo violeta casi negro, acento naranja).
- Barra lateral con el logo; Inicio, Buscar, Explorar (pestaña Listas de éxitos), Biblioteca, Teléfono, Configuración, Salir.
- Inicio: caja de búsqueda, pestañas como chips y dos estanterías de tarjetas de 148 px con foco claro.
- Reproductor: portada grande, fondo con el color medio de la portada, barra inferior con controles
  (reproducir, siguiente, letra, cola) y panel de cola o letra a la derecha. «Mostrar vídeo» ya no está.
- Capturas de PC en `docs/capturas/`.

Pendiente para la Fase 6: la barra de reproducción fija mientras se navega (hoy B en el reproductor para la música),
anterior, aleatorio, repetir y me gusta. Sin probar visualmente: Biblioteca (necesita iniciar sesión) y 4:3.

## Estado de la Fase 6 (2026-12-02)

- La música sigue sonando al pulsar B en el reproductor; abajo queda una barra fija (X pausa, LB/RB canción,
  View vuelve al reproductor). La cola avanza también en segundo plano. View en el reproductor detiene la música.
- Controles del reproductor: me gusta, aleatorio, anterior (pasados 5 s, vuelve al inicio), reproducir/pausa,
  siguiente, repetir (cola / canción), letra y cola. X y LB/RB funcionan también dentro del reproductor.
- Letras (`lyrics.hpp`, código propio, MIT): LRCLIB con tiempos, resaltada según `pl.position()`.
  Ajuste «Letras» (ocupa la fila de Shorts): sincronizada primero y luego YouTube Music (por defecto),
  solo YouTube Music, o solo LRCLIB. Prueba: `tests/lyrics/test.cpp`.
- YouTube Music solo entrega letra con tiempos a su app móvil; a los clientes que usa Tube360 les da texto plano.
  Por eso la letra sincronizada viene de LRCLIB.

### Letras (actualización)

Orden de fuentes (el de Better Lyrics, limitado a las abiertas): Better Lyrics por sílaba → Unison por sílaba/palabra →
Better Lyrics por línea → Unison por línea → LRCLIB por línea → YouTube Music sin tiempos → Unison/LRCLIB sin tiempos.
- Better Lyrics: API pública `api.betterlyrics.org/getLyrics` (TTML por sílaba). Sin clave solo responde lo que ya
  tiene en caché (401 en lo demás) y limita a 15 peticiones por IP. Pide enlazar a https://better-lyrics.boidu.dev/.
- Unison: `unison.betterlyrics.org/lyrics?v=<id>`, catálogo de la comunidad; responde sin clave.
- No se usan Spicy Lyrics, BiniLyrics, Portato ni Legato: la extensión los obtiene de un servidor que exige superar
  un control anti-bots (Cloudflare Turnstile). YouTube Captions queda pendiente.
- Dibujo: verso actual en blanco, encendiéndose sílaba a sílaba (o palabra a palabra con tiempo estimado si la fuente
  solo da líneas), con brillo; segundo cantante (agent v2) alineado a la derecha; coros de fondo omitidos.

## Estado de la Fase 7 (2026-12-02)

- Apagado en tiempo de ejecución: inicio de vídeo (ya no se pide al arrancar), SponsorBlock (sin hilo),
  votos y comentarios de cada reproducción, y Cast (sin servicio escuchando en la red).
- Configuración solo con filas de música: cuenta, idioma, letras, temporizador, sonido, sincronía y búsqueda de
  altavoz, salida de TV y texto grande.
- Borrado del repositorio (solo eran de Tube360): `server/`, `site/`, `deploy/`, `cast/` (Node),
  `tools/install-services.sh`, `tools/update-ytdlp.sh` y `README.pt-BR.md`.
- Memoria: la reserva de vídeo es perezosa (no gasta sin vídeo) y las miniaturas tienen tope de 64 (≈15 MB).
- Licencias: README propio, MIT conservado, créditos de Better Lyrics, Unison y LRCLIB en THIRD_PARTY.md.
- Credenciales: el token de la cuenta solo va a las peticiones de YouTube del catálogo; las letras usan una
  conexión aparte sin cookies ni token. El archivo se guarda con 0600 en PC; en la consola (FATX, sin permisos)
  cualquiera con el USB podría leerlo, así que la carpeta no debe compartirse.

Pendiente a propósito:
- El código de vídeo (`player_h264`, subtítulos, SponsorBlock, Cast) sigue compilado: `music::Player` hereda de
  `player::Player` y separarlo es un cambio grande que conviene probar primero en la consola.
- `tube360.xex` conserva su nombre (el lanzador lo busca así) y `tools/ffmpeg-x360/relink.sh` usa el Title ID de
  Tube360: cambiarlo altera la receta de FFmpeg de la imagen del devkit.
