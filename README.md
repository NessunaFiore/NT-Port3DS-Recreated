# NT-Port3DS-Recreated (Nuclear Throne - Nintendo 3DS)

![Nintendo 3DS](https://img.shields.io/badge/Platform-Nintendo_3DS_(Old_%26_New)-red)
![C99](https://img.shields.io/badge/Language-C99-blue?logo=c)
![devkitARM](https://img.shields.io/badge/Toolchain-devkitARM_%2F_libctru-orange)
![Citro2D](https://img.shields.io/badge/Graphics-Citro2D_%2F_Citro3D-purple)
![License](https://img.shields.io/badge/License-GPL--3.0-green)
[![Upstream Base](https://img.shields.io/badge/Based_on-nt--recreated--public-blue?logo=github)](https://github.com/toarch7/nt-recreated-public)

**[English](#english) | [Español](#español)**

---

## English

**NT-Port3DS-Recreated** is an Open Source C99 port of **Nuclear Throne** (original game by [Vlambeer](https://vlambeer.com/)) targeting the **Old & New Nintendo 3DS** hardware (`ARM11 268 MHz`, `30 FPS` logic simulation, `400x240` top screen and `320x240` bottom touchscreen).

*📌 This project is built using the GML source code and logic from **toncho_'s** open-source rebuild [Nuclear Throne Mobile (`nt-recreated-public`)](https://github.com/toarch7/nt-recreated-public) as its 1:1 reference foundation.*

> [!WARNING]
> **Raw `.png` sprite sheets and original audio from Nuclear Throne are not included in this repository.** Precompiled `.t3x` area atlases, `.t3s` descriptors, and the `.3dsx` binary are included for convenience; to regenerate atlases from scratch, extract raw `.png` sprites from your own legal copy of Nuclear Throne (Update 100+) using the upstream `nt-recreated-public` scripts.

---

### Features

* **Portable C99 Simulation Core (30 Ticks/sec):**
  * Static memory architecture (`NtPool`, `NtRing`, `NtSpawnQueue`) with zero per-frame heap allocations, engineered for Old 3DS memory and CPU budgets (`<= 20 ms` avg / `<= 28 ms` max).
  * 10 automated host test suites (including a headless smoke test) and a static `snprintf` format guard (`check_hud_formats.js`).
* **1:1 GML Level Generation & World Progression:**
  * Procedural generation across all main and secret areas (Desert, Sewers, Scrapyards, Crystal Caves, Frozen City, Labs, Palace, Vault, Oasis, Pizza Sewers, Y.V.'s Mansion, Cursed Caves, Jungle, IDPD HQ, Y.V.'s Crib), including fixed layouts for Palace 7-3 and Crib.
  * Faithful Pre-Loop (`L0`) and Loop (`L1+`) difficulty scaling, enemy spawn tables, loop clusters, and portal absorption/terrain destruction sequence.
* **All Non-Boss Enemies & Combat Props:**
  * Full non-boss enemy roster from all areas and loops with GML-derived AI, weapons, projectiles, explosions, ambushes (`MeleeFake`, `JungleAssassinHide`, `BecomeTurret`), shields, teleportation, IDPD faction rules, and animated corpses.
  * Destructible props (`Barrel`, `GoldBarrel`, `ToxicBarrel`, `SnowMan`, `WaterMine`, `RadChest`, `RadMaggotChest`).
* **7 Playable Weapons & Faithful Melee Rules:**
  * Revolver, Machinegun, Shotgun, Crossbow (with aim line), Grenade Launcher (wall bounce & terrain-destroying explosions), Plasma/Energy weapon, and Shovel (3-slash fan).
  * GML-accurate melee interactions: reflects deflectable projectiles keeping their original sprite, bats grenades & thrown cars, destroys energy/green/guardian projectiles, and detonates rockets.
* **Chests & Mimics:**
  * `WeaponChest`, `BigWeaponChest`, `CursedBigChest`, `GiantWeaponChest`, `AmmoChest`, `AmmoChestMystery`, `HealthChest`, fixed Palace 7-3 chests, plus `Mimic`, `WepMimic`, and `SuperMimic` with disguise/tell animations.
* **Character Select & Game Modes:**
  * **Start Game (Normal Run):** Standard run with remapped gameplay controls and debug shortcuts disabled.
  * **Debug Run:** Full run with invulnerability, infinite ammo, and area/subarea/seed/stress shortcuts enabled.
  * **Enemy Debug Map:** Closed testing cell with an immortal dummy to inspect every enemy and weapon.
  * **Sprite Gallery:** Interactive viewer for enemy and playable character animations (`L`/`R` to switch sections).
  * **12 Playable Characters** selectable with full sprite sets and GML portraits/info (character abilities are not implemented yet).
* **Dual-Screen HUD & Extended Controller Support:**
  * Bottom-screen HP bar, live 5-type ammo icons, `L0`/`L1+` stage info, FPS/CPU/GPU metrics, and a right-side controls guide.
  * Full **Touchscreen**, **Old 3DS Circle Pad Pro**, and **New 3DS C-Stick** aiming support (`irrstInit` / `hidCstickRead`), plus `SELECT` pause.
  * Built-in **Spanish / English** UI localization.

---

### Controls

#### Normal Run (`Start game`)
* **Circle Pad / D-Pad:** Move
* **Touchscreen / Circle Pad Pro / New 3DS C-Stick:** Aim
* **R:** Fire
* **A:** Pick up / Confirm (also restarts on Game Over)
* **B:** Swap weapon
* **SELECT:** Pause / Resume
* **START:** Return to menu

#### Debug Run (`Debug run` — Invulnerable & Infinite Ammo)
* **Circle Pad / D-Pad:** Move
* **Touchscreen / Circle Pad Pro / New 3DS C-Stick:** Aim
* **A:** Fire | **B:** Pick up | **Y:** Swap weapon
* **R:** Next area | **L:** Next subarea | **X:** New seed
* **SELECT:** Pause / Resume | **SELECT + Y:** Stress spawn
* **START:** Return to menu

---

### Tech Stack & Architecture

* **Core Engine:** Portable C99 (`include/`, `source/`, `data/`) with zero `libctru` dependencies so every gameplay system can be unit-tested natively on PC.
* **3DS Platform Layer:** Thin hardware shell in `source/platform/` using **devkitARM**, **libctru**, **Citro3D**, and **Citro2D** (`GPU_NEAREST` rendering, `lz11`-compressed `.t3x` area atlases).
* **Data & Asset Pipeline:** Node.js (`tools/generate_*.js`) and Python + Pillow (`tools/prepare_area_assets.py`) scripts that extract constants, spawn tables, masks, and sprite atlases directly from `../nt-recreated-public/`.

---

### Installation & Build Setup

#### Prerequisites
* [devkitPro](https://devkitpro.org/) with `devkitARM`, `libctru`, `citro2d`, `citro3d`, and `tex3ds`.
* **GCC / Clang** (for PC host tests, e.g. MSYS2 UCRT64 on Windows).
* **Node.js 20+** and **Python 3** with **Pillow** (`pip install pillow`).
* Your own legal copy of **Nuclear Throne (Update 100+)**.

#### Workspace Layout & Asset Extraction
1. Create a parent directory (e.g. `NT_3DS/`) and place both repositories side by side:
   ```text
   NT_3DS/
   ├── nt-recreated-public/     # toncho_'s upstream GML repo (with extracted sprites)
   └── Port 3DS de NT/          # this repository (NT-Port3DS-Recreated)
   ```
2. Clone `nt-recreated-public` and extract the game assets from your own copy of Nuclear Throne following [toncho_'s extraction instructions](https://github.com/toarch7/nt-recreated-public#resource-extraction):
   ```bash
   git clone https://github.com/toarch7/nt-recreated-public.git
   cd nt-recreated-public/node-scripts
   npm ci
   npm run regen
   ```
3. Clone this repository alongside `nt-recreated-public`:
   ```bash
   git clone https://github.com/NessunaFiore/NT-Port3DS-Recreated.git "Port 3DS de NT"
   cd "Port 3DS de NT"
   ```
4. Run host tests and compile the 3DS `.3dsx` (this automatically packs the 18 `.t3x` atlases into `romfs/gfx/`):
   ```bash
   make test
   node tools/check_hud_formats.js
   make all PYTHON=python NODE=node
   ```
5. Copy `nt3ds_runtime.3dsx` to your 3DS SD card (`/3ds/`) or launch it in **Azahar / Citra**.

---

### Known Limitations & Out of Scope (Current Milestone)

* **Not yet implemented:** Bosses, active/passive character abilities, mutations, XP/rad leveling, audio/SFX/music, and full secret-area portal entry mechanics.
* **RNG:** The portable C xorshift RNG is deterministic per seed but does not reproduce GameMaker's internal RNG sequence.
* **No raw PNG sprite sheets bundled:** Raw `.png` frames (`gfx/nt3ds_area_sprites/`) are gitignored; compiled `.t3x` atlases (`romfs/gfx/`), `.t3s` descriptors (`gfx/`), and the `.3dsx` binary are included so you can test or build right away, and `make all` can regenerate them locally from `../nt-recreated-public/sprites/`.

---

### Disclaimer

NT-Port3DS-Recreated is a fan-made, non-commercial Open Source port created for **educational and preservation purposes**.
* **Nuclear Throne** and all its original art, characters, and design belong to **Vlambeer**.
* No copyrighted assets from Nuclear Throne are distributed in this repository. You must own a legal copy of the game to extract assets and compile the project.

---

### Acknowledgements & Credits

* **Vlambeer:** Creators of the original **Nuclear Throne**.
* **toncho_ (`toarch7`):** Creator of [Nuclear Throne Mobile (`nt-recreated-public`)](https://github.com/toarch7/nt-recreated-public) ([itch.io](https://toncho.itch.io/nuclear-throne-mobile/)), whose open-source GML rebuild serves as the direct foundation and 1:1 reference for this Nintendo 3DS port.
* **devkitPro & libctru / Citro2D / Citro3D teams:** For the Nintendo 3DS homebrew toolchain and graphics libraries.

---

## Español

**NT-Port3DS-Recreated** es un port Open Source en **C99** de **Nuclear Throne** (juego original de [Vlambeer](https://vlambeer.com/)) diseñado para **Old y New Nintendo 3DS** (`ARM11 268 MHz`, simulación lógica a `30 FPS`, pantalla superior `400x240` y pantalla inferior táctil `320x240`).

*📌 Este proyecto toma como base y referencia 1:1 el código fuente GML de la reconstrucción Open Source de **toncho_**: [Nuclear Throne Mobile (`nt-recreated-public`)](https://github.com/toarch7/nt-recreated-public).*

> [!WARNING]
> **Este repositorio no incluye sprite sheets `.png` crudos ni audio original de Nuclear Throne.** Se incluyen los atlas compilados `.t3x`, descriptores `.t3s` y el binario `.3dsx` como base lista para probar/compilar; para regenerar los atlas desde cero, debes extraer los `.png` desde tu propia copia legal de Nuclear Throne (Update 100+) usando los scripts de `nt-recreated-public`.

---

### Características

* **Núcleo portable en C99 (30 ticks/seg):**
  * Arquitectura de memoria estática (`NtPool`, `NtRing`, `NtSpawnQueue`) sin asignaciones dinámicas por frame, pensada para las limitaciones de memoria y CPU de Old 3DS (`<= 20 ms` promedio / `<= 28 ms` máximo).
  * 10 suites de pruebas automáticas en PC (incluido smoke test headless) y verificador estático de formatos `snprintf` (`check_hud_formats.js`).
* **Generación de niveles y progresión fieles al GML:**
  * Generación procedural de todas las zonas principales y secretas (Desert, Sewers, Scrapyards, Crystal Caves, Frozen City, Labs, Palace, Vault, Oasis, Pizza Sewers, Y.V.'s Mansion, Cursed Caves, Jungle, IDPD HQ, Y.V.'s Crib), incluyendo estructuras fijas de Palace 7-3 y Crib.
  * Escalado fiel de Pre-Loop (`L0`) y Loop (`L1+`), tablas de spawn por zona, clústeres de loop y secuencia completa del portal (destrucción de terreno, arrastre de loot y absorción).
* **Todos los enemigos no-jefe y props de combate:**
  * Plantilla completa de enemigos no-jefe de todas las zonas y loops con IA, armas, proyectiles, explosiones, emboscadas (`MeleeFake`, `JungleAssassinHide`, `BecomeTurret`), escudos, teletransporte, reglas de facción IDPD y cadáveres animados fieles al GML.
  * Props destructibles (`Barrel`, `GoldBarrel`, `ToxicBarrel`, `SnowMan`, `WaterMine`, `RadChest`, `RadMaggotChest`).
* **7 armas jugables y reglas melee fieles al GML:**
  * Revolver, Machinegun, Shotgun, Crossbow (con línea de puntería), Grenade Launcher (rebote y explosiones que destruyen terreno), arma de energía (Plasma) y Shovel (abanico de 3 slashes).
  * Interacciones melee 1:1: refleja proyectiles reflejables conservando su sprite original, batea granadas y autos arrojados, destruye proyectiles verdes/de energía/de Guardian y detona misiles.
* **Cofres y Mimics:**
  * `WeaponChest`, `BigWeaponChest`, `CursedBigChest`, `GiantWeaponChest`, `AmmoChest`, `AmmoChestMystery`, `HealthChest`, cofres fijos en Palace 7-3, además de `Mimic`, `WepMimic` y `SuperMimic` con sus animaciones de disfraz y delación.
* **Selector de personajes y modos de juego:**
  * **Iniciar partida (Normal Run):** Partida estándar con controles remapeados y sin atajos de debug.
  * **Partida debug (Debug Run):** Partida completa con invulnerabilidad, munición infinita y atajos de cambio de área/subárea/semilla y modo estrés.
  * **Mapa de enemigos:** Celda cerrada con muñeco inmortal para probar cada enemigo y arma.
  * **Galería de sprites:** Visor interactivo de animaciones de enemigos y personajes jugables (`L`/`R` cambia de sección).
  * **12 personajes jugables** seleccionables con sus sprites completos y retratos/textos del GML (habilidades aún no implementadas).
* **HUD en doble pantalla y soporte extendido de controles:**
  * Barra de vida en pantalla inferior, iconos dinámicos de los 5 tipos de munición, indicador `L0`/`L1+`, métricas FPS/CPU/GPU y guía de controles en el lado derecho.
  * Apuntado con **pantalla táctil**, **Circle Pad Pro (Old 3DS)** y **C-Stick (New 3DS)** (`irrstInit` / `hidCstickRead`), además de pausa con `SELECT`.
  * Interfaz localizada en **Español / Inglés**.

---

### Controles

#### Partida Normal (`Iniciar partida`)
* **Circle Pad / Cruceta:** Mover
* **Pantalla táctil / Circle Pad Pro / C-Stick (New 3DS):** Mover la mira
* **R:** Disparar
* **A:** Agarrar / Confirmar (también reinicia en Game Over)
* **B:** Cambiar de arma
* **SELECT:** Pausa / Reanudar
* **START:** Volver al menú

#### Partida Debug (`Partida debug` — Invulnerable y Munición Infinita)
* **Circle Pad / Cruceta:** Mover
* **Pantalla táctil / Circle Pad Pro / C-Stick (New 3DS):** Mover la mira
* **A:** Disparar | **B:** Agarrar | **Y:** Cambiar de arma
* **R:** Siguiente área | **L:** Siguiente subárea | **X:** Nueva semilla
* **SELECT:** Pausa / Reanudar | **SELECT + Y:** Modo estrés
* **START:** Volver al menú

---

### Arquitectura y Tecnologías

* **Núcleo del motor:** C99 portable (`include/`, `source/`, `data/`) sin dependencias de `libctru`, permitiendo probar toda la lógica de forma nativa en PC.
* **Capa de plataforma 3DS:** Capa fina de hardware en `source/platform/` con **devkitARM**, **libctru**, **Citro3D** y **Citro2D** (filtrado `GPU_NEAREST` y atlas `.t3x` comprimidos con `lz11`).
* **Pipeline de datos y assets:** Scripts en Node.js (`tools/generate_*.js`) y Python + Pillow (`tools/prepare_area_assets.py`) que extraen constantes, tablas de spawn, máscaras y atlas directamente desde `../nt-recreated-public/`.

---

### Instalación y Compilación

#### Requisitos Previos
* [devkitPro](https://devkitpro.org/) con `devkitARM`, `libctru`, `citro2d`, `citro3d` y `tex3ds`.
* **GCC / Clang** (para pruebas en PC, p. ej. MSYS2 UCRT64 en Windows).
* **Node.js 20+** y **Python 3** con **Pillow** (`pip install pillow`).
* Una copia legal de **Nuclear Throne (Update 100+)**.

#### Estructura de Carpetas y Extracción de Assets
1. Crea una carpeta contenedora (p. ej. `NT_3DS/`) y coloca ambos repositorios al mismo nivel:
   ```text
   NT_3DS/
   ├── nt-recreated-public/     # Repo GML original de toncho_ (con sprites extraídos)
   └── Port 3DS de NT/          # Este repositorio (NT-Port3DS-Recreated)
   ```
2. Clona `nt-recreated-public` y extrae los assets desde tu copia de Nuclear Throne siguiendo las [instrucciones de toncho_](https://github.com/toarch7/nt-recreated-public#resource-extraction):
   ```bash
   git clone https://github.com/toarch7/nt-recreated-public.git
   cd nt-recreated-public/node-scripts
   npm ci
   npm run regen
   ```
3. Clona este repositorio junto a `nt-recreated-public`:
   ```bash
   git clone https://github.com/NessunaFiore/NT-Port3DS-Recreated.git "Port 3DS de NT"
   cd "Port 3DS de NT"
   ```
4. Ejecuta las pruebas en PC y compila el `.3dsx` (esto genera automáticamente los 18 atlas `.t3x` en `romfs/gfx/`):
   ```bash
   make test
   node tools/check_hud_formats.js
   make all PYTHON=python NODE=node
   ```
5. Copia `nt3ds_runtime.3dsx` a la tarjeta SD de tu 3DS (`/3ds/`) o pruébalo en **Azahar / Citra**.

---

### Limitaciones Conocidas (Hito Actual)

* **Pendiente para próximos hitos:** Jefes, habilidades activas/pasivas de personajes, mutaciones, sistema de XP/rads, audio/música y entradas completas a zonas secretas.
* **RNG:** El generador xorshift en C es determinista por semilla, pero no replica la secuencia interna de GameMaker.
* **Sin sprite sheets `.png` crudos:** Los `.png` crudos (`gfx/nt3ds_area_sprites/`) están excluidos en `.gitignore`; los atlas compilados `.t3x` (`romfs/gfx/`), descriptores `.t3s` (`gfx/`) y el binario `.3dsx` sí están incluidos como base, y pueden regenerarse localmente desde `../nt-recreated-public/sprites/`.

---

### Descargo de Responsabilidad

NT-Port3DS-Recreated es un port Open Source hecho por fans, sin fines de lucro, con **propósitos educativos y de preservación**.
* **Nuclear Throne** y todo su arte, personajes y diseño original pertenecen a **Vlambeer**.
* Este repositorio no distribuye material con derechos de autor de Nuclear Throne. Es necesario poseer una copia legal del juego para extraer los recursos y compilar el proyecto.

---

### Agradecimientos y Créditos

* **Vlambeer:** Creadores del **Nuclear Throne** original.
* **toncho_ (`toarch7`):** Creador de [Nuclear Throne Mobile (`nt-recreated-public`)](https://github.com/toarch7/nt-recreated-public) ([itch.io](https://toncho.itch.io/nuclear-throne-mobile/)), cuya reconstrucción Open Source en GML constituye la base directa y referencia 1:1 de este port para Nintendo 3DS.
* **Equipos de devkitPro, libctru, Citro2D y Citro3D:** Por el toolchain homebrew y las librerías gráficas para Nintendo 3DS.
