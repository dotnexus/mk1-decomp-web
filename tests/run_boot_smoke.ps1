# Builds tests/boot_smoke.cpp with Emscripten (Node target) and runs it.
# Needs the Emscripten SDK and your own MK1 ROM set in web/roms (or pass -RomsDir).
param([string]$RomsDir = "web/roms")

$Root = Split-Path -Parent $PSScriptRoot
$OutDir = Join-Path $Root "build\tests"
$EmsdkDir = Join-Path $env:USERPROFILE "emsdk"

if (-not (Get-Command em++ -ErrorAction SilentlyContinue)) {
    $env:EMSDK_QUIET = "1"
    & (Join-Path $EmsdkDir "emsdk_env.ps1") | Out-Null
}

New-Item -ItemType Directory -Force -Path $OutDir | Out-Null
Set-Location $Root

$Sources = @(
    "tests/boot_smoke.cpp",
    "engine/mame_shim/emu.cpp",
    "third_party/mame/cpu/tms34010/tms34010.cpp",
    "third_party/mame/cpu/tms34010/34010dsm.cpp",
    "third_party/mame/cpu/m6809/m6809.cpp",
    "third_party/mame/cpu/m6809/6x09dasm.cpp",
    "third_party/mame/sound/okiadpcm.cpp",
    "third_party/ymfm/ymfm_opm.cpp",
    "engine/mk1_rom.cpp",
    "engine/mk1_audio.cpp",
    "engine/mk1_video.cpp",
    "engine/mk1_board.cpp"
)

# miniz is C; compile it separately so the C++ flags do not apply.
$Miniz = Join-Path $OutDir "miniz.o"
if (-not (Test-Path $Miniz)) {
    & emcc -O2 -Wno-version-check -c third_party/miniz/miniz.c -o $Miniz
    if ($LASTEXITCODE -ne 0) { throw "miniz build failed" }
}

$Out = Join-Path $OutDir "boot_smoke.js"
& em++ -std=c++20 -O2 -Wno-version-check -sSTACK_SIZE=4194304 -sALLOW_MEMORY_GROWTH=1 -sINITIAL_MEMORY=67108864 -sNODERAWFS=1 `
    -Iengine -Iengine/mame_shim -Ithird_party/mame -Ithird_party/ymfm -Ithird_party/miniz `
    @Sources $Miniz -o $Out
if ($LASTEXITCODE -ne 0) { throw "boot_smoke build failed" }

& node $Out $RomsDir
exit $LASTEXITCODE
