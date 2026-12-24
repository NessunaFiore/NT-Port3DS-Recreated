# Nuclear-Throne-3DS-Port-Recreated (Nuclear Throne - Nintendo 3DS)

![Nintendo 3DS](https://img.shields.io/badge/Platform-Nintendo_3DS_(Old_%26_New)-red)
![C99](https://img.shields.io/badge/Language-C99-blue?logo=c)
![devkitARM](https://img.shields.io/badge/Toolchain-devkitARM_%2F_libctru-orange)
![License](https://img.shields.io/badge/License-GPL--3.0-green)
[![Upstream Base](https://img.shields.io/badge/Based_on-nt--recreated--public-blue?logo=github)](https://github.com/toarch7/nt-recreated-public)

**[English](#english) | [Español](#español)**

A fan-made C99 port of **Nuclear Throne** (by [Vlambeer](https://vlambeer.com/)) for the Old and New Nintendo 3DS.

Un port hecho por fans, en C99, de **Nuclear Throne** (de [Vlambeer](https://vlambeer.com/)) para Old y New Nintendo 3DS.

---

## Download / Descarga


<p align="center">
  <img src="docs/screenshots/qr-cia.png" alt="QR: latest CIA" width="260">
</p>

**Install with FBI:** *Remote Install → Scan QR Code*, and point the console camera at the code. It always


**Instalar con FBI:** *Remote Install → Scan QR Code* y apunta la cámara de la consola al código. 

Direct links / Enlaces directos: [CIA](https://github.com/NessunaFiore/NuclearThrone-3DS-Port-Recreated/releases/latest/download/nt3ds_runtime.cia) · [3DSX](https://github.com/NessunaFiore/NuclearThrone-3DS-Port-Recreated/releases/latest/download/nt3ds_runtime.3dsx)

---

## Special thanks / Agradecimiento especial

> **Most of the work behind this port comes from toncho_ (`toarch7`) and his repository
> [Nuclear Throne Mobile (`nt-recreated-public`)](https://github.com/toarch7/nt-recreated-public):** the rebuilt
> game code, the data and the asset extractor this project relies on. Without it this port would not exist.
> Thank you!
>
> **La mayor parte del trabajo de este port sale de toncho_ (`toarch7`) y de su repositorio
> [Nuclear Throne Mobile (`nt-recreated-public`)](https://github.com/toarch7/nt-recreated-public):** el código
> reconstruido del juego, los datos y el extractor de recursos en los que se apoya este proyecto. Sin él este port
> no existiría. ¡Gracias!

---

## Screenshots / Capturas

Taken in the Azahar emulator / Tomadas en el emulador Azahar.

| Main menu / Menú principal | Mode select / Selector de modo | Character select / Personajes |
|:---:|:---:|:---:|
| <img src="docs/screenshots/main-menu.png" alt="Main menu" width="300"> | <img src="docs/screenshots/mode-select.png" alt="Mode select" width="300"> | <img src="docs/screenshots/character-select.png" alt="Character select" width="300"> |

| Desert / Desierto | Frozen City / Ciudad helada |
|:---:|:---:|
| <img src="docs/screenshots/desert.png" alt="Desert" width="300"> | <img src="docs/screenshots/frozen-city.png" alt="Frozen City" width="300"> |

| Co-op (2 players / 2 jugadores) |
|:---:|
| <img src="docs/screenshots/coop.png" alt="Co-op, one console per player" width="612"> |

| Achievements / Logros | Daily ranking / Ranking diario |
|:---:|:---:|
| <img src="docs/screenshots/achievements.png" alt="Achievements" width="300"> | <img src="docs/screenshots/ranking.png" alt="Daily ranking" width="300"> |

---

## English

The game logic is rewritten in portable C99, using the GML of **toncho_'s** open-source rebuild
[Nuclear Throne Mobile (`nt-recreated-public`)](https://github.com/toarch7/nt-recreated-public) as its reference.
It runs at 30 logic ticks per second on the Old 3DS, using both screens.

> [!IMPORTANT]
> **No images or sounds from the game are included in the source code on this repo.** You extract them from your own copy (see Installation).

### Features

* **The full run:** main and secret areas, loops, bosses, enemies, weapons, mutations, ultras and crowns.
* **Playable characters** with their passive and active abilities, chosen at the campfire.
* **Co-op for two players**, one console each:
  * **Local:** console to console, with no router or internet.
  * **Online:** through a relay server, with a room list.
* **Daily and weekly runs** with online leaderboards, also announced on Discord.
* **44 achievements**, unlockables and saved progress.
* **Music and sound effects.**
* **Controls:** touchscreen aiming, New 3DS C-Stick, Circle Pad Pro, adjustable auto aim and remappable buttons.
* **Languages:** English, Spanish, French, Italian, Portuguese and Russian (some texts only in English or Spanish).

**Online data:** co-op and the leaderboards send your console user name and the data of the run or match,
nothing else.

### Default controls

| Button | Action |
|---|---|
| Circle Pad / D-Pad | Move |
| Touchscreen / C-Stick / Circle Pad Pro | Aim |
| R or ZR | Fire |
| L or ZL | Active ability |
| A | Pick up / Confirm |
| B | Swap weapon |
| SELECT | Pause |

With a Circle Pad Pro, assign ZR in *Settings → Controls*.

### Installation and build

Everything works from this folder. You need [devkitPro](https://devkitpro.org/) (3DS development), Node.js 20+,
Python 3 with Pillow (`pip install pillow`), ffmpeg and gcc in `PATH`, and your own legal copy of Nuclear Throne.

v99 extracts more accurately, but some files only exist in the latest version, so extract twice. In Steam the
version is chosen in: right click the game → *Properties → Betas*.

1. Choose **`win7_temp_branch`** (v99r2b18), wait for the update, then run:
   ```bash
   extract.bat
   ```
2. Choose the **default public version**, wait for the update, then run:
   ```bash
   extract.bat --only-missing
   ```
3. Build:
   ```bash
   make all
   ```

If Steam is not found automatically, add `--game-path "C:\...\Nuclear Throne"`. A final report of missing
assets is normal. Do not use `--force`. Delete `nt3ds_runtime.3dsx` before `make all` if you extract again.

**CIA (optional):** put `makerom` and `bannertool` in `tools/cia/`, add your own `meta/banner.wav`
(3 seconds or less) and run `tools/make_cia.ps1`.

### Known limitations

* A few sprites and two voice lines are not produced by the extraction. The crown on the progress bar and the
  achievements button show a pink placeholder.
* Circle Pad Pro support has only been tested in an emulator.
* If the two consoles of a co-op game drift apart, the game resynchronises by restarting the current level.
* Random numbers are deterministic per seed but do not reproduce GameMaker's sequence.

---

## Español

La lógica del juego está reescrita en C99 portable, tomando como referencia el GML de la reconstrucción de código
abierto de **toncho_**, [Nuclear Throne Mobile (`nt-recreated-public`)](https://github.com/toarch7/nt-recreated-public).
Corre a 30 ciclos de lógica por segundo en Old 3DS y usa las dos pantallas.

> [!IMPORTANT]
> **No se incluyen imágenes ni sonidos del juego dentro del codigo del repositorio.** Se extraen de tu propia copia (ver Instalación).

### Características

* **La partida completa:** zonas principales y secretas, loops, jefes, enemigos, armas, mutaciones, ultras y coronas.
* **Personajes jugables** con sus habilidades pasivas y activas, elegidos en la fogata.
* **Cooperativo para dos jugadores**, cada uno en su consola:
  * **Local:** de consola a consola, sin router ni internet.
  * **En línea:** a través de un servidor de relevo, con lista de salas.
* **Partidas diarias y semanales** con clasificaciones en línea, anunciadas también en Discord.
* **44 logros**, desbloqueos y progreso guardado.
* **Música y efectos de sonido.**
* **Controles:** apuntado táctil, C-Stick de New 3DS, Circle Pad Pro, auto apuntado ajustable y botones configurables.
* **Idiomas:** español, inglés, francés, italiano, portugués y ruso (algunos textos solo en inglés o español).

**Datos en línea:** el cooperativo y las clasificaciones envían el nombre de usuario de tu consola y los datos de
la partida, nada más.

### Controles por defecto

| Botón | Acción |
|---|---|
| Circle Pad / Cruceta | Mover |
| Pantalla táctil / C-Stick / Circle Pad Pro | Apuntar |
| R o ZR | Disparar |
| L o ZL | Habilidad activa |
| A | Recoger / Confirmar |
| B | Cambiar de arma |
| SELECT | Pausa |

Con Circle Pad Pro, asigna ZR en *Ajustes → Controles*.

### Instalación y compilación

Todo funciona desde esta carpeta. Necesitas [devkitPro](https://devkitpro.org/) (desarrollo 3DS), Node.js 20+,
Python 3 con Pillow (`pip install pillow`), ffmpeg y gcc en el `PATH`, y tu propia copia legal de Nuclear Throne.

La v99 extrae con más precisión, pero algunos archivos solo existen en la última versión, así que se extrae dos
veces. En Steam la versión se elige en: clic derecho en el juego → *Propiedades → Betas*.

1. Elige **`win7_temp_branch`** (v99r2b18), espera la actualización y ejecuta:
   ```bash
   extract.bat
   ```
2. Elige la **versión pública predeterminada**, espera la actualización y ejecuta:
   ```bash
   extract.bat --only-missing
   ```
3. Compila:
   ```bash
   make all
   ```

Si no encuentra Steam, añade `--game-path "C:\...\Nuclear Throne"`. Es normal que al final liste recursos que
faltan. No uses `--force`. Si vuelves a extraer, borra `nt3ds_runtime.3dsx` antes de `make all`.

**CIA (opcional):** pon `makerom` y `bannertool` en `tools/cia/`, añade tu propio `meta/banner.wav` (3 segundos o
menos) y ejecuta `tools/make_cia.ps1`.

### Limitaciones conocidas

* La extracción no produce algunos sprites ni dos voces. La corona de la barra de progreso y el botón de logros
  muestran un cuadro rosa.
* El soporte de Circle Pad Pro solo se ha probado en emulador.
* Si las dos consolas de una partida cooperativa se desincronizan, el juego se resincroniza reiniciando el nivel.
* Los números aleatorios son deterministas por semilla, pero no replican la secuencia de GameMaker.

---

## Credits and disclaimer / Créditos y aviso

* **Vlambeer:** creators of the original **Nuclear Throne**, owners of its art, characters and design.
  Creadores del juego original y dueños de su arte, personajes y diseño.
* **toncho_ (`toarch7`):** [Nuclear Throne Mobile](https://github.com/toarch7/nt-recreated-public)
  ([itch.io](https://toncho.itch.io/nuclear-throne-mobile/)), the base and reference of this port.
  La base y referencia de este port.
* **devkitPro, libctru, Citro2D and Citro3D:** toolchain and graphics libraries / herramientas y librerías gráficas.

Fan-made, non-commercial port for educational and preservation purposes. You must own a legal copy of the game.
Port hecho por fans, sin fines de lucro, con fines educativos y de preservación. Necesitas una copia legal del juego.
