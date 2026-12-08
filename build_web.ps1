# Native tools (em++/emcc) print warnings to stderr; under "Stop" Windows PowerShell 5.1 turns those into
# terminating errors. Failures are detected through $LASTEXITCODE checks after each native call instead.
$ErrorActionPreference = "Continue"

$Root = Split-Path -Parent $MyInvocation.MyCommand.Path
$ObjDir = Join-Path $Root "build\web\obj"
$WebDir = Join-Path $Root "web"
$EmsdkDir = Join-Path $env:USERPROFILE "emsdk"

if (-not (Get-Command em++ -ErrorAction SilentlyContinue)) {
    $EnvScript = Join-Path $EmsdkDir "emsdk_env.ps1"
    if (-not (Test-Path $EnvScript)) {
        throw "Emscripten SDK not found at $EmsdkDir"
    }
    $env:EMSDK_QUIET = "1"
    & $EnvScript
}

New-Item -ItemType Directory -Force -Path $ObjDir | Out-Null
New-Item -ItemType Directory -Force -Path $WebDir | Out-Null

$ThirdPartyInc = @(
    "-I$Root/engine/mame_shim",
    "-I$Root/third_party/mame",
    "-I$Root/third_party/ymfm"
)

$EngineInc = @(
    "-I$Root/engine",
    "-I$Root/engine/mame_shim",
    "-isystem", "$Root/third_party/mame",
    "-isystem", "$Root/third_party/ymfm",
    "-isystem", "$Root/third_party/miniz"
)

$ThirdPartyCpp = @(
    "engine/mame_shim/emu.cpp",
    "third_party/mame/cpu/tms34010/tms34010.cpp",
    "third_party/mame/cpu/tms34010/34010dsm.cpp",
    "third_party/mame/cpu/m6809/m6809.cpp",
    "third_party/mame/cpu/m6809/6x09dasm.cpp",
    "third_party/mame/sound/okiadpcm.cpp",
    "third_party/ymfm/ymfm_opm.cpp"
)

$EngineCpp = @(
    "engine/mk1_rom.cpp",
    "engine/mk1_audio.cpp",
    "engine/mk1_video.cpp",
    "engine/mk1_board.cpp",
    "engine/gl_renderer.cpp",
    "engine/main_web.cpp"
)

$Objects = @()

$MinizSrc = Join-Path $Root "third_party/miniz/miniz.c"
$MinizObj = Join-Path $ObjDir "miniz.o"
if (-not (Test-Path $MinizObj) -or ((Get-Item $MinizSrc).LastWriteTime -gt (Get-Item $MinizObj).LastWriteTime)) {
    Write-Host "CC   third_party/miniz/miniz.c"
    & emcc -O3 -flto -Wno-version-check -Wno-#pragma-messages -c $MinizSrc -o $MinizObj
    if ($LASTEXITCODE -ne 0) { throw "Failed compiling miniz.c" }
}
$Objects += $MinizObj

$ShimHeaders = Get-ChildItem (Join-Path $Root "engine/mame_shim") -Filter *.h
$NewestShim = ($ShimHeaders | Sort-Object LastWriteTime -Descending | Select-Object -First 1).LastWriteTime

foreach ($Rel in $ThirdPartyCpp) {
    $SrcPath = Join-Path $Root $Rel
    $ObjPath = Join-Path $ObjDir (($Rel -replace "[/\\]", "_") + ".o")
    $Objects += $ObjPath
    $SrcTime = (Get-Item $SrcPath).LastWriteTime
    if ($NewestShim -gt $SrcTime) { $SrcTime = $NewestShim }
    if (-not (Test-Path $ObjPath) -or ($SrcTime -gt (Get-Item $ObjPath).LastWriteTime)) {
        Write-Host "CXX  $Rel"
        & em++ -std=c++20 -O3 -flto -Wno-version-check -Wno-deprecated-declarations @ThirdPartyInc -c $SrcPath -o $ObjPath
        if ($LASTEXITCODE -ne 0) { throw "Failed compiling $Rel" }
    }
}

foreach ($Rel in $EngineCpp) {
    $SrcPath = Join-Path $Root $Rel
    $ObjPath = Join-Path $ObjDir (($Rel -replace "[/\\]", "_") + ".o")
    $Objects += $ObjPath
    $Headers = Get-ChildItem (Join-Path $Root "engine") -Filter *.h -Recurse
    $NewestDep = ($Headers | Sort-Object LastWriteTime -Descending | Select-Object -First 1).LastWriteTime
    $SrcTime = (Get-Item $SrcPath).LastWriteTime
    if ($NewestDep -gt $SrcTime) { $SrcTime = $NewestDep }

    if (-not (Test-Path $ObjPath) -or ($SrcTime -gt (Get-Item $ObjPath).LastWriteTime)) {
        Write-Host "CXX  $Rel"
        & em++ -std=c++20 -O3 -flto -Wno-version-check -Wall -Wextra -Werror=return-type -sUSE_SDL=2 @EngineInc -c $SrcPath -o $ObjPath
        if ($LASTEXITCODE -ne 0) { throw "Failed compiling $Rel" }
    }
}

$OutJs = Join-Path $WebDir "mk1.js"
Write-Host "LD   $OutJs"
& em++ -O3 -flto -Wno-version-check -sUSE_SDL=2 -sMIN_WEBGL_VERSION=1 -sMAX_WEBGL_VERSION=2 "-lidbfs.js" `
    -sSTACK_SIZE=4194304 -sALLOW_MEMORY_GROWTH=1 -sINITIAL_MEMORY=67108864 -sFORCE_FILESYSTEM=1 `
    "-sEXPORTED_FUNCTIONS=_main,_web_refresh_roms,_web_set_input_mask,_web_start_game,_web_set_shader,_web_get_shader,_web_set_volume,_web_get_volume,_web_set_cheat,_web_get_cheat,_web_set_dip,_web_get_dip,_web_action,_web_get_state,_web_get_fps" `
    "-sEXPORTED_RUNTIME_METHODS=FS,ccall,cwrap,IDBFS" `
    @Objects -o $OutJs
if ($LASTEXITCODE -ne 0) { throw "Linking failed" }

$MkZipDir = Join-Path $Root "mkzip"
$WebRomsDir = Join-Path $WebDir "roms"
$MkZipOut = Join-Path $WebRomsDir "mk.zip"
if ((Test-Path $MkZipDir) -and -not (Test-Path $MkZipOut)) {
    New-Item -ItemType Directory -Force -Path $WebRomsDir | Out-Null
    Write-Host "ZIP  mkzip -> web/roms/mk.zip"
    python -c "import os, zipfile; d = r'$MkZipDir'; out = r'$MkZipOut'; z = zipfile.ZipFile(out, 'w', zipfile.ZIP_DEFLATED); [z.write(os.path.join(d, f), f) for f in sorted(os.listdir(d)) if os.path.isfile(os.path.join(d, f))]; z.close()"
    if ($LASTEXITCODE -ne 0) { throw "Failed creating web/roms/mk.zip" }
}

Write-Host "Build complete -> $OutJs"
