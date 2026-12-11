# Hito 4B — reporte incremental

No se declara terminado el hito. 0A/0B compilan para ARM. Las pruebas host no se pudieron ejecutar porque el sistema no tiene compilador C host; no hay un fallo de prueba observado, sino un resultado no ejecutable. Se continúa con la siguiente etapa registrando esta limitación por etapa.

## Etapa 0A — investigación y datos

- Reemplacé las notas parciales por una investigación de Desert, subáreas, spawns, objetos base, Maggot/Bandit/Scorpion, daño, muerte y `scrDrop` en `ENEMIES_SOURCE_NOTES.md`, con referencias de archivo/línea y límites/exclusiones.
- Corregí el parser de ramas de `generate_enemy_data.js` para respetar paréntesis anidados y `else`; ahora genera los 10 objetos/candidatos (ocho clases de la tabla Desert + GoldScorpion y Barrel), las seis llamadas de spawn y nueve llamadas `scrDrop` encontradas. Las tablas se derivan de GML y se regeneran como parte del target de assets/build (`NODE` configurable).
- Amplié el atlas de área 1 con animaciones presentes (idle/walk/hurt/dead/fire) de los enemigos fuente y proyectiles del área 1. Assets faltantes se sustituyen por placeholder y van al audit. La ejecución real de `prepare_area_assets.py` dijo: `Generated 16 area atlases; 0 source sprites replaced by placeholders.` Productos siguen ignorados por Git.
- No se verificaron eventos completos de los otros seis perfiles (JungleFly, MeleeBandit, Sniper, MaggotSpawn, BigMaggot, GoldScorpion) contra el futuro runtime; notas identifican el trabajo pendiente. No hay test de generación de datos con host.

## Etapa 0B — selector de idioma de la build

- Añadí `source/platform/language.c/.h`: tabla ES/EN única para selector y plantilla de HUD inferior; el selector acepta cruceta/Circle Pad y A. No cambia la pantalla superior ni la lógica del juego. Los textos son función de build, no del GML.
- Añadí `tests/test_language.c` para presencia de ambas traducciones, selección y límite de 48 caracteres por línea; agregué el test al runner. No pudo ejecutarse por falta de compilador host.
- El render HUD mantiene ajuste de escala por dimensiones de texto de citro2d; no se midió físicamente en pantalla de 320 px.

## Etapa 1 — enemigo base + Maggot

- Implementé `NtGameEnemy` en pool fijo y callbacks update/draw/destroy, Maggot desde una celda candidata del generador en Desert, daño de proyectiles de Revolver/Machinegun/Shotgun, knockback, lock hurt de 6 ticks según `scr_hit.gml`, colisión contra Wall y cadáver reciclable en `NtRing`. Integración y referencias en `ENEMIES_SOURCE_NOTES.md`.
- `generate_enemy_data.js` ahora exporta también extents de máscaras a partir de `spriteMaskId` y `.yy`; Maggot extents quedan derivados de `mskMaggot`, no digitados en runtime. El atlas de área 1 incluye los estados/sprites.
- Tests añadidos a `tests/test_gameplay.c`: daño/muerte por cada arma, bloqueo de invulnerability frames, knockback, cadáver y colisión con muro. **No ejecutados** por ausencia de GCC/Clang host.
- Salida literal de `make test` de esta etapa:
  ```text
  sh tools/run_host_tests.sh
  No host C compiler found (tried gcc, clang, cc).
  Install GCC/Clang (e.g. MSYS2: pacman -S mingw-w64-ucrt-x86_64-gcc),
  open a shell where it is on PATH, then run: make test
  ```
  El runner termina sin compilar tests.
- Build ARM repetida tras arreglar la declaración adelantada de `rng_range`; salida final: `nt_gameplay.c`, `nt_enemy_data.c`, `linking nt3ds_runtime.elf`, `built ... nt3ds_runtime.3dsx` (exit code 0). Hubo un primer intento fallido de compilación con error de declaración implícita de `rng_range`; se corrigió y se volvió a compilar.
- No validé la slice en Azahar/Citra ni Old 3DS. El movimiento de Maggot usa update de ticks C y RNG propio no equivalente a GameMaker; `move_bounce_solid` se aproxima con colisión por ejes. Los sprites usan un frame por estado todavía.

## Etapa 2 — daño al jugador y reinicio

- Añadí daño de contacto usando `meleedamage` generado, overlap de máscara de Maggot/Player, retroceso, cooldown de melee 30 ticks, invulnerabilidad Player `current_frame + 6`, y HUD de vida ES/EN.
- Al llegar hp a cero, la slice single-player limpia proyectiles/pickups/cadáveres, restaura Fish al punto de inicio y repone los enemigos guardados en la lista estática de spawn. Esto es una adaptación; GML solo destruye al Player cuando no hay la rama de Strong Spirit/Chicken/coop (`Player/Step_0.gml:222-...`).
- Tests host añadidos para daño, invulnerabilidad, contacto, muerte/reinicio y conservar el spawn Maggot. No ejecutados.
- Salida literal de `make test` en esta etapa:
  ```text
  sh tools/run_host_tests.sh
  No host C compiler found (tried gcc, clang, cc).
  Install GCC/Clang (e.g. MSYS2: pacman -S mingw-w64-ucrt-x86_64-gcc),
  open a shell where it is on PATH, then run: make test
  ```
- Build ARM devkitPro ejecutada: `language.c`, `main.c`, `nt_gameplay.c`, `linking nt3ds_runtime.elf`, `built ... nt3ds_runtime.3dsx`; exit code 0. No runtime en emulador/consola.

## Validación real de esta actualización

Salida literal de `make test` en `nt-recreated-public/nt3ds`:

```text
sh tools/run_host_tests.sh
No host C compiler found (tried gcc, clang, cc).
Install GCC/Clang (e.g. MSYS2: pacman -S mingw-w64-ucrt-x86_64-gcc),
open a shell where it is on PATH, then run: make test
```

Build devkitARM ejecutada desde el workspace con `make -B all`: terminó con `linking nt3ds_runtime.elf`, `built ... nt3ds_runtime.smdh` y `built ... nt3ds_runtime.3dsx`. No se ejecutó el `.3dsx` en Azahar/Citra ni en hardware durante esta sesión; el selector y el atlas no tienen validación visual.

## Etapas 4–5 — pendientes`n`nDrops, población procedural completa, `NtSpawnQueue`, contador lógico, culling, cuadrícula espacial, estrés y desglose de rendimiento siguen pendientes. Hito 4B no está terminado.
## Etapa 3 — perfiles enemigos del área 1 (implementación inicial)

- Se añadió un spawner por nombre respaldado por `nt_enemy_data.c`; el reinicio conserva nombre, posición y semilla de los spawns iniciales. Hay rutinas de movimiento/alarma para Bandit, Scorpion/GoldScorpion, JungleFly, MeleeBandit, Sniper, MaggotSpawn y BigMaggot, además de proyectiles enemigos con impacto contra el jugador y sprites del atlas. GoldScorpion usa el perfil separado generado desde su Create.
- El atlas Desert incluye EnemyBullet4. `prepare_area_assets.py` lo agrega a recursos/coordenadas; la regeneración informó `Generated 16 area atlases; 0 source sprites replaced by placeholders.`
- Añadí un test host de creación/daño de los nueve perfiles. `make test` se ejecutó y devolvió literalmente:
  ```text
  sh tools/run_host_tests.sh
  No host C compiler found (tried gcc, clang, cc).
  Install GCC/Clang (e.g. MSYS2: pacman -S mingw-w64-ucrt-x86_64-gcc),
  open a shell where it is on PATH, then run: make test
  ```
  El runner retornó 0 pero no compiló ni ejecutó pruebas; no es un resultado de tests aprobados.
- La compilación forzada ARM `make -B all` terminó con código 0 y creó `nt3ds_runtime.3dsx`. Un primer intento falló porque faltaba una variable local en `update_other_enemy`; se corrigió y la compilación repetida terminó correctamente.
- No probado en Azahar/Citra ni Old 3DS. La IA requiere cotejo por test; varias alarmas/máscaras siguen siendo aproximaciones y no se declaran fieles. La slice todavía instancia solo un Maggot de demostración; no valida población aleatoria ni máximo de enemigos.

## Etapas 4–5 — pendientes

Drops, población procedural completa, `NtSpawnQueue`, contador lógico, culling, cuadrícula espacial, estrés y desglose de rendimiento no están implementados/verificados. No considerar completo el hito ni pasar a 4C. Para continuar: disponer de GCC/Clang host, ejecutar `make test`, corregir fallos antes de seguir y completar cada etapa con una compilación ARM exitosa.

## Comandos y checklist de dispositivo (slice actual)

- Host tests (requiere gcc/clang/cc): desde `nt-recreated-public/nt3ds`, ejecutar `make test`. En esta máquina el runner no encontró compilador y no ejecutó tests.
- Build Old 3DS: desde la raíz NT_3DS, en PowerShell con devkitPro: `$env:PATH='C:\devkitPro\devkitARM\bin;C:\devkitPro\tools\bin;C:\devkitPro\msys2\usr\bin;'+$env:PATH; & 'C:\devkitPro\msys2\usr\bin\make.exe' all`.
- Azahar/Citra: abrir el `.3dsx` `nt3ds_runtime.3dsx` mediante Homebrew Launcher en el emulador, igual que en hardware. Consola: copiarlo a `sd:/3ds/nt3ds_runtime/nt3ds_runtime.3dsx` e iniciarlo desde Homebrew Launcher.
- Checklist pendiente: selector ES/EN solo abajo; Desert muestra el Maggot demo y sprite del perfil; dispararle con Revolver/Machinegun/Shotgun; confirmar contacto, pérdida de vida, reinicio; mirar que proyectiles enemigos (cuando sean instanciados) y el FPS/HUD no se corrompan. El runtime aún no tiene población real ni stress y no se deben probar como funcionalidad terminada.
- Compilé sintácticamente `tests/test_gameplay.c` con `arm-none-eabi-gcc -std=gnu99 -Wall -Wextra -fsyntax-only -Int3ds/include -Int3ds/data nt3ds/tests/test_gameplay.c` (exit code 0). Esto verifica sintaxis bajo el compilador ARM, no ejecuta ni sustituye las pruebas host.
