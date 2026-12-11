# Hito 4 — informe de avance

## Resultado ejecutado

- Se aplicaron los cuatro arreglos de cierre del Hito 3 a la slice: trabajo medido hasta antes de `C3D_FrameEnd` (promedio/máximo de la ventana de 120 renders), simulación con acumulador lógico a la velocidad declarada en `options/main/options_main.yy:18` (30 pasos/s), frames de `sprMutant1Idle`, `sprBullet1`, `sprBullet2` añadidos a cada atlas de área y una pasada de overlay `sprWall*Top` después de la base `sprWall*Bot`, con desplazamiento vertical de 8 px conforme a `objects/SubTopCont/Draw_0.gml:18-20`. `objects/Wall/Create_0.gml:6-8,24-33` documenta selección de sprites/índices; no se portó la selección aleatoria de variante por celda ni `sprWall*Out`.
- La unidad de simulación ahora es 1/30 s; a 60 renders/s se ejecutan normalmente un tick por cada dos renders (con acumulación de ticks en vez de atar el gameplay al VSync). Esto corresponde a `option_game_speed=30`; los frames de alarmas/recarga se cuentan a esa frecuencia lógica. No se obtuvo telemetría del juego GML para comparar speeds/per-frame más allá de esa configuración.
- Se añadió `tools/generate_enemy_data.js`, que lee la rama `area_desert` de `scrPopEnemies` y los campos estáticos de Create de los candidatos, y produce `data/nt_enemy_data.c/.h`: nueve filas de candidatos, opciones ponderadas del spawn para los seis `__spawn` calls del desierto y la tabla de drops base `Rad` para Maggot/Bandit/Scorpion. Los números se parsean del GML; perfiles sin Create presente quedan como valores nulos/TODO en el generador. El drop de ammo/vida del juego base no se encontró en muerte ordinaria; los efectos de mutaciones no se incluyeron como drops base.
- Se documentó investigación inicial en `ENEMIES_SOURCE_NOTES.md`.

## Validaciones realmente ejecutadas

### Prueba física del Hito 3 (información proporcionada por el usuario)

El usuario reportó que la build del Hito 3 arranca desde Homebrew Launcher en Old 3DS, permite L/R, movimiento y disparos con Revolver/Machinegun/Shotgun, consume munición, y que pools/ring se comportan bien; también reportó 60 FPS. El GIF adjunto se abre como cuadro negro en esta sesión, por tanto no derivé observaciones visuales adicionales de él.

### Build ARM actualizado

Comando ejecutado:

```powershell
& 'C:\Program Files\nodejs\node.exe' nt-recreated-public/nt3ds/tools/generate_enemy_data.js
& 'C:/Users/doove/AppData/Local/Python/pythoncore-3.14-64/python.exe' nt-recreated-public/nt3ds/tools/prepare_area_assets.py
$env:PATH='C:\devkitPro\devkitARM\bin;C:\devkitPro\tools\bin;C:\devkitPro\msys2\usr\bin;'+$env:PATH
& 'C:\devkitPro\msys2\usr\bin\make.exe' all PYTHON='C:/Users/doove/AppData/Local/Python/pythoncore-3.14-64/python.exe'
```

Salida final observada (resumen del proceso): generador `Generated 9 area-1 enemy records and 6 desert spawn branches from GML.`; asset tool `Generated 16 area atlases; 0 source sprites replaced by placeholders.`; Make compiló `main.c`, `nt_gameplay.c`, `nt_levelgen.c`, `nt_pool.c`, `nt_enemy_data.c`, `nt_weapon_data.c`, enlazó `nt3ds_runtime.elf` y produjo `.smdh` y `.3dsx`. El proceso terminó con exit code 0. Esto valida compilación/enlace ARM, no ejecución de la nueva build.

### Pruebas host

`make test` se ejecutó desde `nt-recreated-public/nt3ds`. Salida literal:

```text
sh tools/run_host_tests.sh
No host C compiler found (tried gcc, clang, cc).
Install GCC/Clang (e.g. MSYS2: pacman -S mingw-w64-ucrt-x86_64-gcc),
open a shell where it is on PATH, then run: make test
```

El comando terminó con código 0, pero los tests C no se compilaron ni ejecutaron.

## Alcance todavía pendiente (no afirmar como portado)

El runtime **aún no implementa enemigos, hit/damage, muertes/drops, proyectiles enemigos, vida/invulnerabilidad/muerte del jugador, spawn queue de enemigos, culling de enemigos, ni log a SD**. `nt_enemy_data.c` son datos generados, no gameplay ejecutable. Por ello el objetivo de este hito **no está completo**; `PORT_COVERAGE.md` conserva esas filas como pendientes. Tampoco se probó la corrección gráfica/timestep en emulador o consola después del build actual.

`ENEMIES_SOURCE_NOTES.md` registra los hallazgos confirmados y deja explícito `TODO(source)` donde falta inspeccionar scripts auxiliares, ranges de eventos de Scorpion, el selector `scrDrop`, filtrado de golpes, drops completos o el árbol de muerte del jugador. No se declarará paridad con aproximaciones.

## Reproducir

Desde raíz del workspace para build:

```powershell
& 'C:\Program Files\nodejs\node.exe' nt-recreated-public/nt3ds/tools/generate_enemy_data.js
$env:PATH='C:\devkitPro\devkitARM\bin;C:\devkitPro\tools\bin;C:\devkitPro\msys2\usr\bin;'+$env:PATH
& 'C:\devkitPro\msys2\usr\bin\make.exe' all PYTHON='C:/Users/doove/AppData/Local/Python/pythoncore-3.14-64/python.exe'
```

Tests host cuando GCC/Clang esté disponible:

```sh
cd nt-recreated-public/nt3ds
make test
```

Azahar/Citra: importar el `.3dsx` mediante Homebrew Launcher o SD virtual; Old 3DS: copiar `nt3ds_runtime.3dsx` a SD y abrirlo con Homebrew Launcher. No se ejecutó la build actual en ninguno de ellos.

## Siguientes pasos

1. Completar investigación de `hitme`, `scr_hit`, `scr_can_hit`, `scrDrop`, Player hurt/death y todos los eventos Create/Step/Alarm/Collision/Destroy de candidatos área 1 con referencias exactas.
2. Completar la salida de datos para odds/pool de drops y escalado por dificultad/loop, sin convertir `Rad` en ammo/vida.
3. Implementar en el core C99 spawns diferidos lógicos, enemigos seleccionados, colisiones de daño, pool crítico de drops/proyectiles y tests host antes de conectar UI.
4. Compilar de nuevo, ejecutar tests en host y validar cambios visuales/timestep/HUD/log con capturas o registro de Old 3DS.

Los originales `sprites/` y `sounds/`, atlas convertidos y ROM/build outputs continúan excluidos por `.gitignore`.
