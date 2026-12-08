<div align="center">

# MK 1 · 1992

**A from-scratch Midway T-Unit arcade engine that runs Mortal Kombat (1992) in the browser.**

[![License: CC BY-NC-SA 4.0](https://img.shields.io/badge/license-CC%20BY--NC--SA%204.0-c92a2a.svg)](LICENSE)
![C++20](https://img.shields.io/badge/C%2B%2B-20-00599C.svg?logo=cplusplus&logoColor=white)
![WebAssembly](https://img.shields.io/badge/WebAssembly-Emscripten-654FF0.svg?logo=webassembly&logoColor=white)
![Platforms](https://img.shields.io/badge/platforms-desktop%20%7C%20mobile-f2c14e.svg)
[![Release](https://img.shields.io/github/v/release/dotnexus/mk1-decomp?color=f2c14e)](https://github.com/dotnexus/mk1-decomp/releases)

[English](#english) · [Español](#español)

</div>

> [!IMPORTANT]
> No ROMs are included. You need your own legally obtained `mk.zip` (MAME romset, rev 5.0 or 4.0).

---

## English

### Overview

MK 1 · 1992 emulates the **Midway T-Unit** main board and the **Williams ADPCM** sound board in C++20 and compiles them to WebAssembly. The result is a static web page that plays Mortal Kombat (1992) on desktop and mobile browsers, with no plugins and no server-side code.

### Features

- **Accurate core:** TMS34010 CPU at 50 MHz, DMA blitter, MC6809 sound CPU, YM2151 FM, OKI6295 ADPCM and DAC, MK1 protection and CMOS NVRAM.
- **Free play by default:** press Start and fight, no coins needed.
- **Any input:** keyboard (two players), USB/Bluetooth gamepads, and a multi-touch pad overlaid on the game in landscape.
- **Video filters:** Sharp, Smooth, Scanlines, CRT and Curved CRT, all brightness-compensated.
- **In-page menu:** fighter guide with special moves and Fatalities, live cheats, DIP switches, CMOS saves in IndexedDB.
- **Bilingual UI:** English and Spanish, switchable at any time.

### Quick start (prebuilt)

1. Download `mk1-web-<version>.zip` from the [latest release](https://github.com/dotnexus/mk1-decomp/releases/latest) and extract it.
2. Copy your `mk.zip` to `roms/mk.zip` inside the extracted folder (or load it later from **Menu › Options › Load ROM**).
3. Serve the folder locally, since browsers do not load WebAssembly from `file://`:

   ```powershell
   python -m http.server 8080
   ```

4. Open <http://localhost:8080>, click the screen once to enable sound, and press **Enter** to start.

### Build from source

Requirements: [Emscripten SDK](https://emscripten.org/docs/getting_started/downloads.html), PowerShell and Python 3.

```powershell
.\build_web.ps1                               # builds web/mk1.js and web/mk1.wasm
python -m http.server 8080 --directory web    # then open http://localhost:8080
```

The script looks for Emscripten in `%USERPROFILE%\emsdk` (edit `$EmsdkDir` in `build_web.ps1` otherwise) or uses `em++` from your `PATH`. Place your romset at `web/roms/mk.zip` to have it load automatically.

### Controls

| Action | Player 1 | Player 2 |
|---|---|---|
| Move | Arrow keys | `I` `J` `K` `L` |
| High punch · Block · High kick | `A` · `S` · `D` | `U` · `O` · `P` |
| Low punch · Low kick · Block 2 | `Z` · `X` · `C` | `N` · `M` · `,` |
| Start | `Enter` / `1` | `2` |

`Esc` pause · `F3` reset board · `F4` next video filter · `F11` fullscreen.
Gamepads use the standard layout: X/Y high punch/kick, A/B low punch/kick, LB/RB block, LT/RT block 2, Start.

### ROMs

The 17 chips of the MAME `mk` set are verified by CRC-32 (`uj12`/`ug12` program, `u3`/`u12`/`u13` sound, plus the graphics ROMs). Load them as `mk.zip` or as loose files. ROMs are copyrighted and are never distributed with this project.

### Architecture

| Path | Responsibility |
|---|---|
| `engine/mk1_board` | TMS34010 bus, bit-addressed memory map, protection, CMOS, DIP switches, cheats |
| `engine/mk1_video` | 1 MB VRAM, xRGB555 palette, T-Unit DMA blitter |
| `engine/mk1_audio` | Williams ADPCM board: MC6809E, YM2151 (ymfm), OKI6295, DAC, resampling |
| `engine/mk1_rom` | ZIP and loose-file loader with CRC-32 checks (miniz) |
| `engine/gl_renderer` | WebGL presentation and shaders |
| `engine/main_web.cpp` | Fixed-rate loop, audio pacing, input, IndexedDB, JS bridge |
| `engine/mame_shim` | Minimal scheduler, timers and screen used by the vendored CPU cores |
| `web/` | Page, menu, touch pad and gamepad support |
| `third_party/` | MAME CPU/sound cores, ymfm, miniz (original licenses preserved) |

### Tests

A headless smoke test boots the game in Node and checks that it reaches the title screen with video and audio (skipped when no ROMs are present):

```powershell
.\tests\run_boot_smoke.ps1
```

### Publishing a website

`make_site.ps1` generates `dist/site`, a neutral build ("T-Unit Player") with no game name, no fighter guide and no ROMs, ready for any static host (GitHub Pages, Cloudflare Pages, Netlify):

```powershell
.uild_web.ps1
.\make_site.ps1
```

Visitors load their own romset in their browser; it is never uploaded. Do not add ROMs to the site and do not use game logos or artwork.

### Project status

This repository is **archived** and read-only: issues and pull requests are closed. Feel free to fork it.

### License

Original code is released under [CC BY-NC-SA 4.0](LICENSE) © 2026 DotNexus: you may use, modify and share it for **non-commercial** purposes, **giving credit** to DotNexus, and any derivative must be shared under the **same license**. Commercial use is not permitted. Third-party components keep their own licenses, listed in [THIRD_PARTY_LICENSES.md](THIRD_PARTY_LICENSES.md).

Mortal Kombat is a trademark of its respective owners. This project is not affiliated with or endorsed by them and does not distribute any of their content.

---

## Español

### Descripción

MK 1 · 1992 emula la placa principal **Midway T-Unit** y la placa de sonido **Williams ADPCM** en C++20 y las compila a WebAssembly. El resultado es una página web estática que corre Mortal Kombat (1992) en navegadores de escritorio y de celular, sin plugins ni servidor propio.

### Características

- **Núcleo fiel al hardware:** CPU TMS34010 a 50 MHz, blitter DMA, CPU de sonido MC6809, FM YM2151, ADPCM OKI6295 y DAC, protección de MK1 y CMOS NVRAM.
- **Juego libre por defecto:** apretás Start y peleás, sin fichas.
- **Cualquier control:** teclado (dos jugadores), joysticks USB/Bluetooth y pad multitáctil sobre el juego en horizontal.
- **Filtros de video:** Nítido, Suavizado, Scanlines, CRT y CRT curvo, todos con el brillo compensado.
- **Menú en la página:** guía de personajes con poderes y Fatalities, trucos en vivo, DIP switches y guardado de la CMOS en IndexedDB.
- **Interfaz bilingüe:** inglés y español, se cambia en cualquier momento.

### Inicio rápido (compilado)

1. Descargá `mk1-web-<versión>.zip` del [último release](https://github.com/dotnexus/mk1-decomp/releases/latest) y descomprimilo.
2. Copiá tu `mk.zip` a `roms/mk.zip` dentro de la carpeta (o cargalo después desde **Menú › Opciones › Cargar ROM**).
3. Serví la carpeta en local, porque el navegador no carga WebAssembly desde `file://`:

   ```powershell
   python -m http.server 8080
   ```

4. Abrí <http://localhost:8080>, hacé un clic en la pantalla para activar el sonido y apretá **Enter** para empezar.

### Compilar desde el código

Requisitos: [Emscripten SDK](https://emscripten.org/docs/getting_started/downloads.html), PowerShell y Python 3.

```powershell
.\build_web.ps1                               # genera web/mk1.js y web/mk1.wasm
python -m http.server 8080 --directory web    # después abrí http://localhost:8080
```

El script busca Emscripten en `%USERPROFILE%\emsdk` (si no, editá `$EmsdkDir` en `build_web.ps1`) o usa `em++` del `PATH`. Si ponés tu romset en `web/roms/mk.zip`, se carga solo.

### Controles

| Acción | Jugador 1 | Jugador 2 |
|---|---|---|
| Mover | Flechas | `I` `J` `K` `L` |
| Piña alta · Bloqueo · Patada alta | `A` · `S` · `D` | `U` · `O` · `P` |
| Piña baja · Patada baja · Bloqueo 2 | `Z` · `X` · `C` | `N` · `M` · `,` |
| Start | `Enter` / `1` | `2` |

`Esc` pausa · `F3` reiniciar placa · `F4` siguiente filtro de video · `F11` pantalla completa.
Los joysticks usan el mapeo estándar: X/Y piña/patada alta, A/B piña/patada baja, LB/RB bloqueo, LT/RT bloqueo 2, Start.

### ROMs

Se verifican por CRC-32 los 17 chips del set `mk` de MAME (`uj12`/`ug12` programa, `u3`/`u12`/`u13` sonido y las ROMs gráficas). Se cargan como `mk.zip` o como archivos sueltos. Las ROMs tienen derechos de autor y nunca se distribuyen con este proyecto.

### Arquitectura

| Ruta | Responsabilidad |
|---|---|
| `engine/mk1_board` | Bus del TMS34010, mapa de memoria por bit, protección, CMOS, DIP switches, trucos |
| `engine/mk1_video` | VRAM de 1 MB, paleta xRGB555, blitter DMA del T-Unit |
| `engine/mk1_audio` | Placa Williams ADPCM: MC6809E, YM2151 (ymfm), OKI6295, DAC, remuestreo |
| `engine/mk1_rom` | Lector de ZIP y archivos sueltos con verificación CRC-32 (miniz) |
| `engine/gl_renderer` | Presentación WebGL y shaders |
| `engine/main_web.cpp` | Bucle a frecuencia fija, sincronía de audio, controles, IndexedDB, puente JS |
| `engine/mame_shim` | Planificador, timers y pantalla mínimos para los núcleos de CPU incluidos |
| `web/` | Página, menú, pad táctil y soporte de joysticks |
| `third_party/` | Núcleos de CPU/sonido de MAME, ymfm, miniz (con sus licencias originales) |

### Pruebas

Una prueba de humo sin interfaz arranca el juego en Node y verifica que llegue a la pantalla de título con video y audio (se omite si no hay ROMs):

```powershell
.\tests\run_boot_smoke.ps1
```

### Publicar un sitio web

`make_site.ps1` genera `dist/site`, una versión neutra («T-Unit Player») sin el nombre del juego, sin la guía de personajes y sin ROMs, lista para cualquier hosting estático (GitHub Pages, Cloudflare Pages, Netlify):

```powershell
.uild_web.ps1
.\make_site.ps1
```

Cada visitante carga su propio romset en su navegador y nunca se sube a ningún lado. No agregues ROMs al sitio ni uses logos o imágenes del juego.

### Estado del proyecto

Este repositorio está **archivado** y es de solo lectura: no se aceptan issues ni pull requests. Podés hacer un fork si querés.

### Licencia

El código propio se distribuye bajo [CC BY-NC-SA 4.0](LICENSE) © 2026 DotNexus: se puede usar, modificar y compartir con fines **no comerciales**, **dando crédito** a DotNexus, y todo derivado debe compartirse bajo la **misma licencia**. No se permite el uso comercial. Los componentes de terceros conservan sus licencias, listadas en [THIRD_PARTY_LICENSES.md](THIRD_PARTY_LICENSES.md).

Mortal Kombat es una marca de sus respectivos dueños. Este proyecto no está afiliado a ellos ni respaldado por ellos, y no distribuye ningún contenido suyo.
