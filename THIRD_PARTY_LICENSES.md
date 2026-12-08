# Third-Party Licenses

This project statically links or incorporates the following official upstream open-source libraries under `third_party/`:

## 1. MAME CPU & Sound Cores (`third_party/mame/`)
- **Components**: TMS34010 CPU core + disassembler, MC6809E CPU core + disassembler, OKI ADPCM decoder, Midway T-Unit DMA table header.
- **Upstream**: <https://github.com/mamedev/mame>
- **License**: GPL-2.0-or-later / BSD-3-Clause (see `third_party/mame/COPYING`).

## 2. ymfm (`third_party/ymfm/`)
- **Components**: YM2151 (OPM) FM sound synthesizer core.
- **Upstream**: <https://github.com/aaronsgiles/ymfm>
- **License**: BSD-3-Clause (see `third_party/ymfm/LICENSE`).

## 3. miniz (`third_party/miniz/`)
- **Components**: ZIP archive reader and CRC-32 verification (`v3.1.2`).
- **Upstream**: <https://github.com/richgel999/miniz>
- **License**: MIT License (see `third_party/miniz/LICENSE`).

## 4. SDL2 & Emscripten
- **SDL2**: Provided via Emscripten Ports (`-sUSE_SDL=2`), licensed under the zlib License.
- **Emscripten SDK**: Runtime and WebGL/IDBFS bindings licensed under MIT / NCSA Open Source License.
