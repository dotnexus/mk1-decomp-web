(() => {
  "use strict";

  const ACT = {
    UP: 0, DOWN: 1, LEFT: 2, RIGHT: 3,
    HP: 4, BL: 5, HK: 6, LP: 7, LK: 8, B6: 9,
    START: 10, COIN: 11
  };

  // Public-site mode (see make_site.ps1): neutral branding, no game-specific guide or cheats.
  const PUBLIC_SITE = !!(window.MK1_CONFIG && window.MK1_CONFIG.publicSite);
  const SITE_NAME = "T-Unit Player";

  // ---- Language (ES / EN) ----
  const I18N = {
    es: {
      loading: "Cargando MK 1 (1992)...", drop: "Soltá tu archivo mk.zip acá",
      rotate: "Girá el celular para jugar en horizontal", fullscreen: "Pantalla completa", menu: "Menú", close: "Cerrar",
      pause_short: "PAUSA", tab_options: "Opciones", tab_moves: "Fatalities", tab_controls: "Controles", tab_cheats: "Trucos",
      tab_about: "Acerca de", game: "Partida", restart: "Reiniciar", pause: "Pausa (Esc)", load_rom: "Cargar ROM",
      video_audio: "Imagen y sonido", video_filter: "Filtro de video", sh_sharp: "Nítido", sh_smooth: "Suavizado",
      sh_curved: "CRT curvo", volume: "Volumen", interface: "Interfaz", touch_pad: "Controles táctiles sobre el juego",
      language: "Idioma", p1_keys: "Jugador 1 (Teclado)", p2_keys: "Jugador 2 (Teclado)", hp: "Piña alta", bl: "Bloqueo",
      hk: "Patada alta", lp: "Piña baja", bl2: "Bloqueo 2", lk: "Patada baja", pause_menu: "Pausa", move: "Mover",
      pad_title: "Joystick y atajos",
      pad_help: "Joystick USB/Bluetooth: se detecta solo al apretar un botón. X piña alta · Y patada alta · A piña baja · B patada baja · LB/RB bloqueo · LT/RT bloqueo 2 · Start.",
      reset_board: "Reiniciar placa", live_cheats: "Trucos en vivo",
      energy1: "Energía infinita J1", energy2: "Energía infinita J2 / CPU", pit: "Pelear siempre en The Pit (para Reptile)",
      dips: "Interruptores de la placa (DIP)", blood: "Sangre activada", violence: "Violencia y Fatalities",
      free_play: "Juego libre (sin fichas)", progress: "Progreso y placa", save_cmos: "Guardar CMOS",
      autosave: "Guardado automático activo en IndexedDB.",
      about_desc: "Motor propio que emula la placa arcade Midway T-Unit de Mortal Kombat (1992) y corre en el navegador con WebAssembly. No incluye ROMs: tenés que cargar tu propio mk.zip.",
      license: "Licencia", third_party: "Licencias de terceros",
      license_text: "Código del proyecto bajo CC BY-NC-SA 4.0 © 2026 DotNexus: uso no comercial, con crédito y misma licencia en los derivados. Mortal Kombat es una marca de sus respectivos dueños; este proyecto no está afiliado a ellos ni distribuye su contenido.",
      missing_rom: "Cargá o arrastrá tu archivo mk.zip para jugar MK 1 (1992).", missing_short: "Falta mk.zip",
      rom_not_found: "No se encontró el romset mk.zip. Cargalo desde Menú › Opciones o arrastralo acá.",
      load_first: "Primero cargá mk.zip para iniciar el juego.", pad_connected: "Joystick conectado: ",
      sync_fail: "No se pudo sincronizar IndexedDB.", saved_at: "Guardado en IndexedDB", facing_right: "(mirando a la derecha)",
      fatality: "Fatality", specials: "Poderes especiales", requirements: "Requisitos", paused: "PAUSA", in_menu: "MENÚ"
    },
    en: {
      loading: "Loading MK 1 (1992)...", drop: "Drop your mk.zip file here",
      rotate: "Rotate your phone to play in landscape", fullscreen: "Fullscreen", menu: "Menu", close: "Close",
      pause_short: "PAUSE", tab_options: "Options", tab_moves: "Fatalities", tab_controls: "Controls", tab_cheats: "Cheats",
      tab_about: "About", game: "Game", restart: "Restart", pause: "Pause (Esc)", load_rom: "Load ROM",
      video_audio: "Video and sound", video_filter: "Video filter", sh_sharp: "Sharp", sh_smooth: "Smooth",
      sh_curved: "Curved CRT", volume: "Volume", interface: "Interface", touch_pad: "Touch controls over the game",
      language: "Language", p1_keys: "Player 1 (Keyboard)", p2_keys: "Player 2 (Keyboard)", hp: "High punch", bl: "Block",
      hk: "High kick", lp: "Low punch", bl2: "Block 2", lk: "Low kick", pause_menu: "Pause", move: "Move",
      pad_title: "Gamepad and shortcuts",
      pad_help: "USB/Bluetooth gamepad: detected as soon as you press a button. X high punch · Y high kick · A low punch · B low kick · LB/RB block · LT/RT block 2 · Start.",
      reset_board: "Reset board", live_cheats: "Live cheats",
      energy1: "Infinite energy P1", energy2: "Infinite energy P2 / CPU", pit: "Always fight on The Pit (for Reptile)",
      dips: "Board switches (DIP)", blood: "Blood on", violence: "Violence and Fatalities",
      free_play: "Free play (no coins)", progress: "Progress and board", save_cmos: "Save CMOS",
      autosave: "Autosave to IndexedDB is on.",
      about_desc: "A from-scratch engine that emulates the Midway T-Unit arcade board of Mortal Kombat (1992) and runs in the browser with WebAssembly. No ROMs included: load your own mk.zip.",
      license: "License", third_party: "Third-party licenses",
      license_text: "Project code under CC BY-NC-SA 4.0 © 2026 DotNexus: non-commercial use, with credit, and derivatives under the same license. Mortal Kombat is a trademark of its respective owners; this project is not affiliated with them and does not distribute their content.",
      missing_rom: "Load or drop your mk.zip file to play MK 1 (1992).", missing_short: "mk.zip missing",
      rom_not_found: "The mk.zip romset was not found. Load it from Menu › Options or drop it here.",
      load_first: "Load mk.zip first to start the game.", pad_connected: "Gamepad connected: ",
      sync_fail: "Could not sync IndexedDB.", saved_at: "Saved to IndexedDB", facing_right: "(facing right)",
      fatality: "Fatality", specials: "Special moves", requirements: "Requirements", paused: "PAUSED", in_menu: "MENU"
    }
  };
  if (PUBLIC_SITE) {
    Object.assign(I18N.es, {
      loading: "Cargando...", missing_rom: "Cargá o arrastrá tu propio romset (.zip) para jugar.",
      missing_short: "Falta la ROM", rom_not_found: "No se encontró un romset compatible. Cargalo desde Menú › Opciones o arrastralo acá.",
      load_first: "Primero cargá tu romset.", drop: "Soltá tu archivo .zip acá", violence: "Violencia extrema",
      about_desc: "Reproductor de navegador para placas arcade Midway T-Unit, hecho desde cero con WebAssembly. No incluye juegos ni ROMs: tus archivos se procesan en tu propio navegador y nunca se suben a ningún servidor. Usalo solo con ROMs que tengas derecho a usar.",
      license_text: "Código bajo CC BY-NC-SA 4.0 © 2026 DotNexus: uso no comercial, con crédito y misma licencia en los derivados. Proyecto independiente, sin afiliación con los titulares de ningún juego, marca o personaje."
    });
    Object.assign(I18N.en, {
      loading: "Loading...", missing_rom: "Load or drop your own romset (.zip) to play.",
      missing_short: "ROM missing", rom_not_found: "No compatible romset found. Load it from Menu › Options or drop it here.",
      load_first: "Load your romset first.", drop: "Drop your .zip file here", violence: "Extreme violence",
      about_desc: "A browser player for Midway T-Unit arcade boards, built from scratch with WebAssembly. It includes no games or ROMs: your files are processed in your own browser and never uploaded to any server. Only use ROMs you have the right to use.",
      license_text: "Code under CC BY-NC-SA 4.0 © 2026 DotNexus: non-commercial use, with credit, and derivatives under the same license. Independent project, not affiliated with the owners of any game, trademark or character."
    });
  }
  let lang = (() => {
    try { const v = localStorage.getItem("mk1.lang"); if (v === "es" || v === "en") return v; } catch (_) {}
    return (navigator.language || "es").toLowerCase().startsWith("es") ? "es" : "en";
  })();
  const t = (key) => (I18N[lang] && I18N[lang][key]) || I18N.es[key] || key;
  // Bilingual data values: plain strings are language-neutral, {es, en} pairs are translated.
  const L = (v) => (v && typeof v === "object" && !Array.isArray(v) ? (v[lang] || v.es) : v);

  const FIGHTERS = [
    {
      id: "subzero", name: "Sub-Zero",
      sub: { es: "Lin Kuei · Clásico de MK1", en: "Lin Kuei · MK1 classic" },
      specials: [
        { name: { es: "Congelar (Ice Blast)", en: "Ice Blast" }, keys: ["↓", "→", "Z"], arc: { es: "↓ → PB", en: "↓ → LP" } },
        { name: { es: "Barrida (Slide)", en: "Slide" }, keys: ["←", "+", "Z", "+", "C", "+", "S"], arc: { es: "← + PB + PtB + BL", en: "← + LP + LK + BL" } }
      ],
      fatality: {
        name: { es: "Arrancar cabeza y columna", en: "Spine rip" }, dist: { es: "Pegado", en: "Close" },
        keys: ["→", "↓", "→", "A"], arc: { es: "→ ↓ → PA", en: "→ ↓ → HP" },
        tip: { es: "Apretalo pegado al rival apenas diga FINISH HIM.", en: "Do it right next to the opponent as soon as FINISH HIM appears." }
      }
    },
    {
      id: "scorpion", name: "Scorpion",
      sub: { es: "Espectro Shirai Ryu", en: "Shirai Ryu specter" },
      specials: [
        { name: { es: "Arpón (Get Over Here)", en: "Spear (Get Over Here)" }, keys: ["←", "←", "Z"], arc: { es: "← ← PB", en: "← ← LP" } },
        { name: { es: "Teletransporte", en: "Teleport punch" }, keys: ["↓", "←", "A"], arc: { es: "↓ ← PA", en: "↓ ← HP" } }
      ],
      fatality: {
        name: { es: "¡Toasty! (Calavera de fuego)", en: "Toasty! (Fire breath)" }, dist: { es: "2 pasos", en: "2 steps" },
        keys: [{ es: "Mantener S", en: "Hold S" }, "+", "↑", "↑"], arc: { es: "Mantener BL + ↑ ↑", en: "Hold BL + ↑ ↑" },
        tip: { es: "Mantené Bloqueo (S) para no saltar mientras tocás Arriba dos veces.", en: "Hold Block (S) so you don't jump while tapping Up twice." }
      }
    },
    {
      id: "cage", name: "Johnny Cage",
      sub: { es: "Actor marcial", en: "Martial arts actor" },
      specials: [
        { name: { es: "Bola verde", en: "Green bolt" }, keys: ["←", "→", "Z"], arc: { es: "← → PB", en: "← → LP" } },
        { name: { es: "Patada sombra", en: "Shadow kick" }, keys: ["←", "→", "C"], arc: { es: "← → PtB", en: "← → LK" } },
        { name: { es: "Golpe bajo", en: "Split punch" }, keys: ["S", "+", "Z"], arc: { es: "BL + PB", en: "BL + LP" } }
      ],
      fatality: {
        name: { es: "Decapitación (Uppercut)", en: "Decapitation (Uppercut)" }, dist: { es: "Pegado", en: "Close" },
        keys: ["→", "→", "→", "A"], arc: { es: "→ → → PA", en: "→ → → HP" },
        tip: { es: "En esta rev 5.0 podés repetir el comando rápido para sacar varias cabezas.", en: "On rev 5.0 you can repeat the command quickly to knock off several heads." }
      }
    },
    {
      id: "kano", name: "Kano",
      sub: "Black Dragon",
      specials: [
        { name: { es: "Lanzar cuchillo", en: "Knife throw" }, keys: [{ es: "Mantener S", en: "Hold S" }, "+", "←", "→"], arc: { es: "Mantener BL + ← →", en: "Hold BL + ← →" } },
        { name: { es: "Bola giratoria", en: "Cannonball" }, keys: ["→", "↓", "←", "↑"], arc: { es: "360° (empezando →)", en: "360° (starting →)" } }
      ],
      fatality: {
        name: { es: "Arrancar el corazón", en: "Heart rip" }, dist: { es: "Pegado", en: "Close" },
        keys: ["←", "↓", "→", "Z"], arc: { es: "← ↓ → PB", en: "← ↓ → LP" },
        tip: { es: "Pegado al oponente, terminando con Piña baja (Z).", en: "Right next to the opponent, finishing with Low punch (Z)." }
      }
    },
    {
      id: "sonya", name: "Sonya",
      sub: { es: "Fuerzas Especiales", en: "Special Forces" },
      specials: [
        { name: { es: "Anillos de energía", en: "Energy rings" }, keys: ["←", "←", "Z"], arc: { es: "← ← PB", en: "← ← LP" } },
        { name: { es: "Vuelo onda cuadrada", en: "Square wave punch" }, keys: ["→", "←", "A"], arc: { es: "→ ← PA", en: "→ ← HP" } },
        { name: { es: "Toma de piernas", en: "Leg grab" }, keys: ["↓", "+", "Z", "+", "C", "+", "S"], arc: { es: "↓ + PB + PtB + BL", en: "↓ + LP + LK + BL" } }
      ],
      fatality: {
        name: { es: "Beso mortal", en: "Kiss of death" }, dist: { es: "Media distancia", en: "Mid range" },
        keys: ["→", "→", "←", "←", "S"], arc: { es: "→ → ← ← BL", en: "→ → ← ← BL" },
        tip: { es: "Dejá un paso o distancia de barrida y cerrá con Bloqueo (S).", en: "Stand a step or a sweep away and finish with Block (S)." }
      }
    },
    {
      id: "raiden", name: "Raiden",
      sub: { es: "Dios del Trueno", en: "God of Thunder" },
      specials: [
        { name: { es: "Rayo", en: "Lightning" }, keys: ["↓", "→", "Z"], arc: { es: "↓ → PB", en: "↓ → LP" } },
        { name: { es: "Vuelo torpedo", en: "Torpedo" }, keys: ["←", "←", "→"], arc: "← ← →" },
        { name: { es: "Teletransporte", en: "Teleport" }, keys: ["↓", "↑"], arc: "↓ ↑" }
      ],
      fatality: {
        name: { es: "Electrocución", en: "Electrocution" }, dist: { es: "Pegado", en: "Close" },
        keys: ["→", "←", "←", "←", "A"], arc: { es: "→ ← ← ← PA", en: "→ ← ← ← HP" },
        tip: { es: "Pegado al rival.", en: "Right next to the opponent." }
      }
    },
    {
      id: "liukang", name: "Liu Kang",
      sub: { es: "Monje Shaolin", en: "Shaolin monk" },
      specials: [
        { name: { es: "Bola de fuego", en: "Fireball" }, keys: ["→", "→", "A"], arc: { es: "→ → PA", en: "→ → HP" } },
        { name: { es: "Patada voladora", en: "Flying kick" }, keys: ["→", "→", "D"], arc: { es: "→ → PtA", en: "→ → HK" } }
      ],
      fatality: {
        name: { es: "Giro Shaolin + Uppercut", en: "Cartwheel + Uppercut" }, dist: { es: "Media distancia", en: "Mid range" },
        keys: ["→", "↓", "←", "↑", "→"], arc: "360° (→ ↓ ← ↑ →)",
        tip: { es: "Girá las flechas completo sin saltar al final.", en: "Roll the full circle without jumping at the end." }
      }
    },
    {
      id: "reptile", name: { es: "Secretos", en: "Secrets" },
      sub: { es: "Reptile en The Pit", en: "Reptile on The Pit" },
      specials: [
        { name: { es: "Condición: escenario The Pit", en: "Condition: The Pit stage" }, keys: ["The Pit"], arc: { es: "Truco en Menú › Trucos", en: "Cheat in Menu › Cheats" } },
        { name: { es: "Condición: sombras en la luna", en: "Condition: shadows across the moon" }, keys: ["Double Flawless"], arc: { es: "2 rounds sin recibir daño", en: "2 rounds without taking damage" } },
        { name: { es: "Condición: sin bloquear + Fatality", en: "Condition: no blocking + Fatality" }, keys: [{ es: "Sin S / X", en: "No S / X" }, "+", "Fatality"], arc: { es: "No tocar Bloqueo en el combate", en: "Never press Block during the fight" } }
      ],
      fatality: {
        name: { es: "Combate secreto contra Reptile", en: "Secret fight against Reptile" }, dist: "The Pit",
        keys: ["Double Flawless", "+", "Fatality"], arc: { es: "Tiene poderes de Sub-Zero y Scorpion", en: "Has Sub-Zero's and Scorpion's moves" },
        tip: { es: "Activá Energía infinita J1 + Pelear siempre en The Pit para probarlo más fácil.", en: "Turn on Infinite energy P1 + Always fight on The Pit to try it more easily." }
      }
    }
  ];

  const statusEl = document.getElementById("status");
  const fpsEl = document.getElementById("fps-badge");
  const canvasEl = document.getElementById("canvas");
  const stageEl = document.getElementById("stage");
  const bootOverlay = document.getElementById("boot-overlay");
  const dropHint = document.getElementById("drop-hint");
  const romInput = document.getElementById("rom-input");
  const restartBtn = document.getElementById("restart-btn");
  const pauseBtn = document.getElementById("pause-btn");
  const menuBtn = document.getElementById("menu-btn");
  const langSelect = document.getElementById("lang-select");
  const shaderSelect = document.getElementById("shader-select");
  const muteBtn = document.getElementById("mute-btn");
  const volumeSlider = document.getElementById("volume-slider");
  const touchToggle = document.getElementById("touch-toggle");
  const fsBtn = document.getElementById("fs-btn");
  const touchPad = document.getElementById("touch-pad");
  const desktopSidebar = document.getElementById("desktop-sidebar");
  const guideRoot = document.getElementById("guide-root");
  const guideDialog = document.getElementById("guide-dialog");
  const dialogHost = document.getElementById("dialog-guide-host");
  const closeDialogBtn = document.getElementById("close-dialog-btn");
  const saveStatusEl = document.getElementById("save-status");

  let runtimeReady = false;
  let lastVolumeBeforeMute = 0.8;
  let touchMask = 0;
  let pulseMask = 0;
  let selectedFighter = "subzero";
  const pendingFiles = [];

  function isMobileLayout() {
    return window.innerWidth < 1024;
  }

  function setStatus(text, ready = false) {
    statusEl.textContent = text;
    statusEl.classList.toggle("ready", ready);
  }

  function unlockAudio() {
    if (window.SDL2 && window.SDL2.audioContext && window.SDL2.audioContext.state === "suspended") {
      window.SDL2.audioContext.resume().catch(() => {});
    }
  }

  function focusGame() {
    unlockAudio();
    canvasEl.focus();
  }

  function sendInputMask() {
    if (runtimeReady && Module._web_set_input_mask) {
      Module._web_set_input_mask((touchMask | pulseMask) >>> 0);
    }
  }

  // ---- IndexedDB persistence sync ----
  let syncTimer = null;
  let syncing = false;
  window.syncMkFs = function syncMkFs(immediate = false) {
    if (!runtimeReady || !Module.FS) return;
    const runSync = () => {
      if (syncing) return;
      syncing = true;
      Module.FS.syncfs(false, (err) => {
        syncing = false;
        if (saveStatusEl) {
          saveStatusEl.textContent = err
            ? t("sync_fail")
            : t("saved_at") + " (" + new Date().toLocaleTimeString() + ")";
        }
      });
    };
    if (immediate) {
      clearTimeout(syncTimer);
      runSync();
      return;
    }
    clearTimeout(syncTimer);
    syncTimer = setTimeout(runSync, 350);
  };

  document.addEventListener("visibilitychange", () => {
    if (document.visibilityState === "hidden") window.syncMkFs(true);
  });
  window.addEventListener("pagehide", () => window.syncMkFs(true));

  // ---- ROM loading ----
  function ensureRomsDir() {
    try { Module.FS.mkdir("/roms"); } catch (_) {}
  }

  function writeRomFiles(files) {
    if (!runtimeReady) {
      pendingFiles.push(...files);
      return;
    }
    ensureRomsDir();
    for (const f of files) {
      Module.FS.writeFile("/roms/" + f.name, f.data);
    }
    Module._web_refresh_roms();
    setStatus("ROMs: " + files.map((f) => f.name).join(", "), true);
    const ok = Module.ccall("web_start_game", "number", ["string"], ["mk"]);
    if (ok) {
      bootOverlay.hidden = true;
      refreshUiFromWasm();
    } else {
      bootOverlay.textContent = t("rom_not_found");
      bootOverlay.hidden = false;
    }
    focusGame();
  }

  async function readAndLoadFileList(fileList) {
    const loaded = [];
    for (const file of fileList) {
      const buf = await file.arrayBuffer();
      loaded.push({ name: file.name, data: new Uint8Array(buf) });
    }
    if (loaded.length > 0) writeRomFiles(loaded);
  }

  async function tryAutoloadMkZip() {
    try {
      const res = await fetch("roms/mk.zip", { cache: "no-store" });
      if (!res.ok) {
        setStatus(t("missing_short"));
        bootOverlay.textContent = t("missing_rom");
        bootOverlay.hidden = false;
        return;
      }
      const buf = await res.arrayBuffer();
      writeRomFiles([{ name: "mk.zip", data: new Uint8Array(buf) }]);
    } catch (_) {
      setStatus(t("missing_short"));
      bootOverlay.textContent = t("missing_rom");
      bootOverlay.hidden = false;
    }
  }

  // ---- Fighter Moves & Fatalities ----
  function renderFighterPills() {
    const host = document.getElementById("fighter-pills");
    host.replaceChildren();
    for (const f of FIGHTERS) {
      const btn = document.createElement("button");
      btn.type = "button";
      btn.className = "fighter-pill" + (f.id === selectedFighter ? " active" : "");
      btn.textContent = L(f.name);
      btn.addEventListener("click", () => {
        selectedFighter = f.id;
        renderFighterPills();
        renderFighterCard();
      });
      host.appendChild(btn);
    }
  }

  function makeMoveRow(item, isFatality) {
    const row = document.createElement("div");
    row.className = "move-row" + (isFatality ? " fatality" : "");

    const head = document.createElement("div");
    head.className = "move-head";
    const title = document.createElement("span");
    title.className = "move-name";
    title.textContent = L(item.name);
    head.appendChild(title);

    if (item.dist) {
      const dist = document.createElement("span");
      dist.className = "dist-tag";
      dist.textContent = L(item.dist);
      head.appendChild(dist);
    }
    row.appendChild(head);

    const keysEl = document.createElement("div");
    keysEl.className = "move-keys";
    for (const k of item.keys) {
      if (k === "+") {
        const plus = document.createElement("span");
        plus.textContent = "+";
        keysEl.appendChild(plus);
      } else {
        const kbd = document.createElement("kbd");
        kbd.textContent = L(k);
        keysEl.appendChild(kbd);
      }
    }
    if (item.arc) {
      const arc = document.createElement("kbd");
      arc.className = "kbd-arc";
      arc.textContent = L(item.arc);
      keysEl.appendChild(arc);
    }
    row.appendChild(keysEl);

    if (item.tip) {
      const tip = document.createElement("p");
      tip.className = "move-tip";
      tip.textContent = L(item.tip);
      row.appendChild(tip);
    }
    return row;
  }

  function renderFighterCard() {
    const f = FIGHTERS.find((x) => x.id === selectedFighter) || FIGHTERS[0];
    const card = document.getElementById("fighter-card");
    card.replaceChildren();

    const h2 = document.createElement("h2");
    h2.textContent = L(f.name);
    const sub = document.createElement("p");
    sub.className = "fighter-sub";
    sub.textContent = L(f.sub) + " " + t("facing_right");

    const fatGroup = document.createElement("div");
    fatGroup.className = "move-group";
    const fh3 = document.createElement("h3");
    fh3.textContent = t("fatality");
    fatGroup.appendChild(fh3);
    fatGroup.appendChild(makeMoveRow(f.fatality, true));

    const spGroup = document.createElement("div");
    spGroup.className = "move-group";
    const sh3 = document.createElement("h3");
    sh3.textContent = f.id === "reptile" ? t("requirements") : t("specials");
    spGroup.appendChild(sh3);
    for (const sp of f.specials) spGroup.appendChild(makeMoveRow(sp, false));

    card.append(h2, sub, fatGroup, spGroup);
  }

  function applyPublicBranding() {
    document.title = SITE_NAME;
    const main = document.querySelector(".title-main");
    const year = document.querySelector(".title-year");
    if (main) main.textContent = "T-Unit";
    if (year) year.textContent = "Player";
    const about = document.getElementById("about-title");
    if (about) about.textContent = SITE_NAME;
    for (const sel of ['[data-tab="moves"]', "#panel-moves"]) {
      const el = document.querySelector(sel);
      if (el) el.remove();
    }
    const pit = document.querySelector('[data-cheat="pit"]');
    if (pit && pit.closest("label")) pit.closest("label").remove();
    const bar = document.querySelector(".tab-bar");
    if (bar) bar.style.gridTemplateColumns = "repeat(4, 1fr)";
  }

  function applyLanguage() {
    document.documentElement.lang = lang;
    document.querySelectorAll("[data-i18n]").forEach((el) => { el.textContent = t(el.dataset.i18n); });
    document.querySelectorAll("[data-i18n-title]").forEach((el) => { el.title = t(el.dataset.i18nTitle); });
    langSelect.value = lang;
    if (!PUBLIC_SITE) {
      renderFighterPills();
      renderFighterCard();
    }
  }
  if (PUBLIC_SITE) applyPublicBranding();
  applyLanguage();
  langSelect.addEventListener("change", () => {
    lang = langSelect.value === "en" ? "en" : "es";
    try { localStorage.setItem("mk1.lang", lang); } catch (_) {}
    applyLanguage();
  });

  // ---- Tabs & Desktop/Mobile Guide Container ----
  document.querySelectorAll(".tab-btn").forEach((btn) => {
    btn.addEventListener("click", () => {
      const tab = btn.dataset.tab;
      document.querySelectorAll(".tab-btn").forEach((b) => {
        const on = b === btn;
        b.classList.toggle("active", on);
        b.setAttribute("aria-selected", String(on));
      });
      document.querySelectorAll(".tab-panel").forEach((p) => {
        const on = p.id === "panel-" + tab;
        p.classList.toggle("active", on);
        p.hidden = !on;
      });
    });
  });

  // The menu lives in the side panel on wide screens and in a modal on phones/tablets.
  function syncGuidePlacement() {
    if (isMobileLayout()) {
      if (!guideDialog.open && guideRoot.parentElement !== desktopSidebar) desktopSidebar.appendChild(guideRoot);
      menuBtn.setAttribute("aria-expanded", String(guideDialog.open));
    } else {
      if (guideDialog.open) guideDialog.close();
      if (guideRoot.parentElement !== desktopSidebar) desktopSidebar.appendChild(guideRoot);
      menuBtn.setAttribute("aria-expanded", String(!desktopSidebar.classList.contains("collapsed")));
    }
  }

  menuBtn.addEventListener("click", () => {
    if (isMobileLayout()) {
      dialogHost.appendChild(guideRoot);
      guideDialog.showModal();
      menuBtn.setAttribute("aria-expanded", "true");
    } else {
      const collapsed = desktopSidebar.classList.toggle("collapsed");
      menuBtn.setAttribute("aria-expanded", String(!collapsed));
      focusGame();
    }
  });

  closeDialogBtn.addEventListener("click", () => guideDialog.close());
  guideDialog.addEventListener("close", () => {
    desktopSidebar.appendChild(guideRoot);
    menuBtn.setAttribute("aria-expanded", "false");
    focusGame();
  });

  // ---- Touch Pad (8-way D-Pad + Multi-touch 6 buttons) ----
  function setTouchPadVisible(show) {
    touchPad.hidden = !show;
    touchToggle.checked = show;
  }

  setTouchPadVisible(window.matchMedia("(pointer: coarse)").matches || isMobileLayout());
  syncGuidePlacement();

  touchToggle.addEventListener("change", () => setTouchPadVisible(touchToggle.checked));

  window.addEventListener("resize", () => {
    syncGuidePlacement();
  });

  const dpadEl = document.getElementById("dpad");
  const dpadKnob = document.getElementById("dpad-knob");
  let dpadBits = 0;

  function updateDpadFromPointer(e) {
    const rect = dpadEl.getBoundingClientRect();
    const cx = rect.left + rect.width / 2;
    const cy = rect.top + rect.height / 2;
    const dx = e.clientX - cx;
    const dy = e.clientY - cy;
    const dist = Math.hypot(dx, dy);
    const maxR = rect.width * 0.34;
    const clamped = Math.min(dist, maxR);
    const ang = Math.atan2(dy, dx);
    dpadKnob.style.transform = `translate(${Math.cos(ang) * clamped}px, ${Math.sin(ang) * clamped}px)`;

    let bits = 0;
    if (dist > rect.width * 0.14) {
      if (dy < -rect.height * 0.13) bits |= (1 << ACT.UP);
      if (dy > rect.height * 0.13) bits |= (1 << ACT.DOWN);
      if (dx < -rect.width * 0.13) bits |= (1 << ACT.LEFT);
      if (dx > rect.width * 0.13) bits |= (1 << ACT.RIGHT);
    }
    dpadBits = bits;
    recomputeTouchMask();
  }

  function resetDpad() {
    dpadBits = 0;
    dpadKnob.style.transform = "translate(0px, 0px)";
    recomputeTouchMask();
  }

  let dpadPointer = null;
  dpadEl.addEventListener("pointerdown", (e) => {
    e.preventDefault();
    unlockAudio();
    dpadPointer = e.pointerId;
    dpadEl.setPointerCapture(e.pointerId);
    updateDpadFromPointer(e);
  });
  dpadEl.addEventListener("pointermove", (e) => {
    if (e.pointerId === dpadPointer) updateDpadFromPointer(e);
  });
  dpadEl.addEventListener("pointerup", (e) => {
    if (e.pointerId === dpadPointer) { dpadPointer = null; resetDpad(); }
  });
  dpadEl.addEventListener("pointercancel", (e) => {
    if (e.pointerId === dpadPointer) { dpadPointer = null; resetDpad(); }
  });

  const activeButtonPointers = new Map();
  let gamepadBits = 0;
  function recomputeTouchMask() {
    let m = dpadBits | gamepadBits;
    for (const bit of activeButtonPointers.values()) m |= (1 << bit);
    touchMask = m;
    sendInputMask();
  }

  document.querySelectorAll("[data-bit]").forEach((btn) => {
    const bit = Number(btn.dataset.bit);
    const release = (e) => {
      if (activeButtonPointers.delete(e.pointerId)) {
        btn.classList.remove("pressed");
        recomputeTouchMask();
      }
    };
    btn.addEventListener("pointerdown", (e) => {
      e.preventDefault();
      unlockAudio();
      btn.setPointerCapture(e.pointerId);
      activeButtonPointers.set(e.pointerId, bit);
      btn.classList.add("pressed");
      recomputeTouchMask();
    });
    btn.addEventListener("pointerup", release);
    btn.addEventListener("pointercancel", release);
  });

  // ---- Joysticks (USB / Bluetooth) via the Gamepad API ----
  // Standard mapping: buttons 0-3 = A/B/X/Y, 4/5 = LB/RB, 6/7 = LT/RT, 8 = Select, 9 = Start,
  // 12-15 = D-pad. Any pad works for player 1, merged with keyboard and touch input.
  const PAD_BUTTONS = [
    [0, ACT.LP], [1, ACT.LK], [2, ACT.HP], [3, ACT.HK],
    [4, ACT.BL], [5, ACT.BL], [6, ACT.B6], [7, ACT.B6],
    [8, ACT.COIN], [9, ACT.START],
    [12, ACT.UP], [13, ACT.DOWN], [14, ACT.LEFT], [15, ACT.RIGHT]
  ];
  let padAnnounced = false;
  function pollGamepads() {
    let bits = 0;
    const pads = navigator.getGamepads ? navigator.getGamepads() : [];
    for (const pad of pads) {
      if (!pad || !pad.connected) continue;
      for (const [idx, bit] of PAD_BUTTONS) {
        const b = pad.buttons[idx];
        if (b && (b.pressed || b.value > 0.5)) bits |= (1 << bit);
      }
      const ax = pad.axes[0] || 0;
      const ay = pad.axes[1] || 0;
      if (ax < -0.5) bits |= (1 << ACT.LEFT);
      if (ax > 0.5) bits |= (1 << ACT.RIGHT);
      if (ay < -0.5) bits |= (1 << ACT.UP);
      if (ay > 0.5) bits |= (1 << ACT.DOWN);
      if (!padAnnounced) {
        padAnnounced = true;
        setStatus(t("pad_connected") + pad.id.slice(0, 40), true);
      }
    }
    if (bits !== gamepadBits) {
      gamepadBits = bits;
      if (bits) unlockAudio();
      recomputeTouchMask();
    }
    requestAnimationFrame(pollGamepads);
  }
  window.addEventListener("gamepadconnected", () => { padAnnounced = false; });
  requestAnimationFrame(pollGamepads);

  document.getElementById("touch-menu-btn").addEventListener("click", () => {
    if (runtimeReady && Module._web_action) {
      Module.ccall("web_action", null, ["string"], ["menu"]);
    }
    focusGame();
  });

  // ---- Toolbar & WASM Bridge Controls ----
  function refreshUiFromWasm() {
    if (!runtimeReady) return;
    if (Module._web_get_shader) shaderSelect.value = String(Module._web_get_shader());
    if (Module._web_get_volume) {
      const vol = Module._web_get_volume();
      volumeSlider.value = String(Math.round(vol * 100));
      muteBtn.textContent = vol <= 0.01 ? "🔇" : "🔊";
    }
    document.querySelectorAll("[data-cheat]").forEach((cb) => {
      cb.checked = Module.ccall("web_get_cheat", "number", ["string"], [cb.dataset.cheat]) !== 0;
    });
    document.querySelectorAll("[data-dip]").forEach((cb) => {
      cb.checked = Module.ccall("web_get_dip", "number", ["string"], [cb.dataset.dip]) !== 0;
    });
  }

  restartBtn.addEventListener("click", () => {
    focusGame();
    if (!runtimeReady) return;
    const state = Module._web_get_state ? Module._web_get_state() : 0;
    if (state !== 0) {
      Module.ccall("web_action", null, ["string"], ["reset"]);
    } else {
      const ok = Module.ccall("web_start_game", "number", ["string"], ["mk"]);
      if (ok) bootOverlay.hidden = true;
      else setStatus(t("load_first"));
    }
    refreshUiFromWasm();
  });

  pauseBtn.addEventListener("click", () => {
    if (runtimeReady) Module.ccall("web_action", null, ["string"], ["menu"]);
    focusGame();
  });

  shaderSelect.addEventListener("change", () => {
    if (runtimeReady) Module._web_set_shader(Number(shaderSelect.value));
    focusGame();
  });

  volumeSlider.addEventListener("input", () => {
    const v = Number(volumeSlider.value) / 100;
    if (v > 0.01) lastVolumeBeforeMute = v;
    muteBtn.textContent = v <= 0.01 ? "🔇" : "🔊";
    if (runtimeReady) Module._web_set_volume(v);
  });

  muteBtn.addEventListener("click", () => {
    const cur = Number(volumeSlider.value) / 100;
    const next = cur > 0.01 ? 0 : (lastVolumeBeforeMute > 0.05 ? lastVolumeBeforeMute : 0.8);
    volumeSlider.value = String(Math.round(next * 100));
    muteBtn.textContent = next <= 0.01 ? "🔇" : "🔊";
    if (runtimeReady) Module._web_set_volume(next);
    focusGame();
  });

  document.querySelectorAll("[data-cheat]").forEach((cb) => {
    cb.addEventListener("change", () => {
      if (!runtimeReady) return;
      Module.ccall("web_set_cheat", "number", ["string", "number"], [cb.dataset.cheat, cb.checked ? 1 : 0]);
      focusGame();
    });
  });

  document.querySelectorAll("[data-dip]").forEach((cb) => {
    cb.addEventListener("change", () => {
      if (!runtimeReady) return;
      Module.ccall("web_set_dip", "number", ["string", "number"], [cb.dataset.dip, cb.checked ? 1 : 0]);
      focusGame();
    });
  });

  document.getElementById("save-nv-btn").addEventListener("click", () => {
    if (runtimeReady) Module.ccall("web_action", null, ["string"], ["save_nvram"]);
    window.syncMkFs(true);
    focusGame();
  });
  document.getElementById("reset-btn").addEventListener("click", () => {
    if (runtimeReady) Module.ccall("web_action", null, ["string"], ["reset"]);
    focusGame();
  });

  // Fullscreen covers the whole page (game + touch pad) and, on phones, locks landscape.
  fsBtn.addEventListener("click", async () => {
    const root = document.documentElement;
    try {
      if (document.fullscreenElement) {
        await document.exitFullscreen();
      } else if (root.requestFullscreen) {
        await root.requestFullscreen({ navigationUI: "hide" });
        if (screen.orientation && screen.orientation.lock && window.matchMedia("(pointer: coarse)").matches) {
          await screen.orientation.lock("landscape").catch(() => {});
        }
      }
    } catch (_) { /* fullscreen not allowed: ignore */ }
    focusGame();
  });

  // ---- Prevent page scroll on arrow keys & space while playing; F4 cycles the video filter ----
  window.addEventListener("keydown", (e) => {
    unlockAudio();
    if (e.key === "F4" && !e.repeat && runtimeReady && Module._web_set_shader) {
      e.preventDefault();
      const next = (Number(shaderSelect.value) + 1) % shaderSelect.options.length;
      shaderSelect.value = String(next);
      Module._web_set_shader(next);
      return;
    }
    const tag = document.activeElement ? document.activeElement.tagName : "";
    if (tag === "INPUT" || tag === "SELECT" || tag === "TEXTAREA") return;
    if (["ArrowUp", "ArrowDown", "ArrowLeft", "ArrowRight", " "].includes(e.key)) {
      e.preventDefault();
    }
  }, { passive: false });

  canvasEl.addEventListener("contextmenu", (e) => e.preventDefault());
  canvasEl.addEventListener("pointerdown", () => focusGame());

  romInput.addEventListener("change", (e) => {
    if (e.target.files && e.target.files.length > 0) readAndLoadFileList(e.target.files);
  });

  stageEl.addEventListener("dragover", (e) => {
    e.preventDefault();
    dropHint.hidden = false;
  });
  stageEl.addEventListener("dragleave", () => { dropHint.hidden = true; });
  stageEl.addEventListener("drop", (e) => {
    e.preventDefault();
    dropHint.hidden = true;
    if (e.dataTransfer && e.dataTransfer.files && e.dataTransfer.files.length > 0) {
      readAndLoadFileList(e.dataTransfer.files);
    }
  });

  // Periodic FPS & shader sync
  setInterval(() => {
    if (PUBLIC_SITE && document.title !== SITE_NAME) document.title = SITE_NAME; // the engine resets it
    if (!runtimeReady) return;
    const state = Module._web_get_state ? Module._web_get_state() : 0;
    const fps = Module._web_get_fps ? Module._web_get_fps() : 0;
    fpsEl.textContent = state === 1 && fps > 0 ? fps + " FPS" : (state === 2 ? t("paused") : t("in_menu"));
    if (Module._web_get_shader) {
      const sh = String(Module._web_get_shader());
      if (document.activeElement !== shaderSelect && shaderSelect.value !== sh) shaderSelect.value = sh;
    }
  }, 500);

  // ---- Emscripten Module Config + IDBFS preRun ----
  // Bump together with the ?v= query strings in index.html so browsers fetch fresh builds.
  const ASSET_VERSION = "8";

  window.Module = {
    canvas: canvasEl,
    locateFile: (path) => (path.endsWith(".wasm") ? path + "?v=" + ASSET_VERSION : path),
    print: (txt) => console.log(txt),
    printErr: (txt) => console.warn(txt),
    preRun: [() => {
      try {
        Module.FS.mkdir("/saves");
      } catch (_) {}
      try {
        Module.FS.mount(Module.IDBFS, {}, "/saves");
        Module.addRunDependency("idbfs");
        Module.FS.syncfs(true, (err) => {
          if (err) console.warn("IDBFS load error:", err);
          Module.removeRunDependency("idbfs");
        });
      } catch (err) {
        console.warn("IDBFS unavailable:", err);
      }
    }],
    onRuntimeInitialized: () => {
      runtimeReady = true;
      refreshUiFromWasm();
      if (pendingFiles.length > 0) {
        writeRomFiles(pendingFiles.splice(0, pendingFiles.length));
      } else {
        tryAutoloadMkZip();
      }
      focusGame();
    }
  };
})();
