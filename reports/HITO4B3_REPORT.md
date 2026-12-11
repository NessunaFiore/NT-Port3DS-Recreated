# Hito 4B-3 — Punto de Prueba 1

## Alcance y resultado

Se cerraron las etapas 0–2: endurecimiento del HUD/build y pruebas host, correcciones visuales disponibles para proyectiles/armas/casquillos/pickups y orden de muro superior, además de la verificación host de colisiones. No se inició la etapa 3 ni los Puntos de Prueba 2/3. El `.3dsx` compiló; no se ejecutó esta build en Azahar/Citra ni en una Old 3DS. La prueba de consola queda pendiente del usuario.

## Etapa 0 — infraestructura

- `make test` encontró GCC 16 UCRT64. MinGW no soportó ASan/UBSan en el probe; el runner lo informó y ejecutó las suites sin sanitizers, con `-Wall -Wextra -Werror -pedantic`.
- El runner incluye `source/platform/` para `language.h/.c`, no aborta ante una suite fallida, da PASS/FAIL por suite y devuelve código no cero si hay fallos.
- Se eliminó `NT_TEXT_HUD_TEMPLATE`: el HUD ya no pasa argumentos variables a un formato almacenado en la tabla ES/EN. `nt_hud_format` del núcleo tiene formatos `snprintf` literales y recibe de la tabla solo etiquetas. Cada línea se prueba a máximo 32 caracteres (límite de ancho conservador de esta UI; no es una medición física de píxeles). La primera muestra muestra `FPS --`, no `FPS 0`.
- `check_hud_formats.js` revisó las llamadas actuales en el runtime: 10 llamadas, formatos literales y conteo de argumentos coincidentes. Los tipos se validan también al compilar ARM con `-Wformat=2 -Werror=format -Werror=int-conversion -Werror=incompatible-pointer-types`.
- Smoke test headless: init, nivel, 30 ticks, HUD ES/EN en estados jugando/muerto/portal/cargando, muerte de enemigo, siguiente nivel y muerte/reinicio de jugador.
- El log conserva checkpoints con `fflush`; no escribe por frame.
- En la primera compilación apareció un campo `portal_open` inexistente; se cambió a `portal_active`. La compilación siguiente llegó a enlazar, pero reveló inicializadores de atlas con ocho campos duplicados. Se corrigió el generador y se recompiló sin warnings.
- El análisis `-fstack-usage` encontró que `nt_game_spawn_test_weapons` reservaba 8192 bytes en pila para un bitmap. Se quitó el array local y se usa el pool fijo ya existente para detectar celdas ocupadas; el test de armas de prueba vuelve a comprobar tres colocaciones deterministas.

Salida literal final de `make test`:

```text
sh tools/run_host_tests.sh
Host compiler: gcc
Sanitizers unavailable; running tests without sanitizers.
[test] test_pool ... PASS
[test] test_input ... PASS
[test] test_language ... PASS
[test] test_hud ... PASS
[test] test_entity ... PASS
[test] test_levelgen ... PASS
[test] test_gameplay ... PASS
[test] smoke_test ... PASS
Headless smoke passed: init, level, 30 ticks, ES/EN HUD states, enemy death, next level, player death/restart.
[test] test_world_collision ... PASS
9 de 9 suites PASS; 0 FAIL.
```

Salida literal final de `check_hud_formats.js`:

```text
printf format check passed: 10 calls; literal formats and argument counts match.
```

Salida literal del smoke test (impresa por la suite `smoke_test`):

```text
Headless smoke passed: init, level, 30 ticks, ES/EN HUD states, enemy death, next level, player death/restart.
```

## Etapa 1 — proyectiles y armas

- El GML de `Bullet2/Other_7.gml:1-6` destruye el objeto solo si el sprite actual es `spr_fade`; si no, congela el sprite normal en el frame 1. `Bullet2/Step_0.gml:6-10` activa `spr_fade` cuando speed cae bajo 6 e inicia la animación a 0.4; `Bullet2/Create_0.gml:1-15` configura fricción y rebote. La animación termina por el evento Animation End (Other_7), no por una alarma de vida fija. `projectile/Destroy_0.gml:1` crea el FX de fade si el sprite anterior no era ya el fade.
- Un addendum en `WEAPONS_SOURCE_NOTES.md` corrige la interpretación anterior: Other_7 sí destruye el perdigón al terminar su sprite de desaparición. El runtime respeta fricción por tick, umbral de fade y vida de la animación. El rebote por ejes sigue siendo una adaptación de `move_bounce_solid(false)`; el test no afirma equivalencia exacta de las esquinas con GameMaker.
- `test_200_shotgun_pellets_drain_pool_in_all_directions` dispara 29 volleys (203 perdigones) en cuatro direcciones hacia los límites con paredes y verifica el pool vacío y los contadores de destrucción. También se conservan pruebas de borde abierto para Bullet1: el GML no define Outside Room ni vida temporal, por lo que el test espera que siga vivo hasta tocar una pared/impactar.
- El generador extrae recoil de `scr_weapon_post` para Revolver, Machinegun y Shotgun. El caso Shotgun selecciona su rama normal (no el primer `scr_weapon_post` de las variantes Double/Sawed-off). Valores de origen: `scrFire.gml:85`, `:120`, `:147`. El render aplica el retroceso al sprite del arma; el decaimiento es **adaptado** a un tick lógico por `Player/Draw_0.gml:138` (`approach(wkick, 0, timescale)`). `test_weapon_recoil_matches_gml_profiles` verifica inicio y decaimiento de los tres perfiles.
- No se encontró un muzzle flash temporal disparado por estas ramas de `scrFire`. `Player/Draw_0.gml:103-111,129-138` usa `trigger_fingers_shine`; su valor inicial es cero (`Player/Create_0.gml:81`) y el Step lo decrementa (`Player/Step_0.gml:607-612`). No se añadió un flash inventado.
- El atlas generado por área incluye Bullet1/Bullet2, desaparición, casing, BulletHit animado y sprites de pickup de HP/ammo. La capa de draw muestra `sprBulletHit` después de los impactos de los proyectiles del jugador; el FX ocupa `NtRing` y su número de frames/velocidad salen del `.yy` y Create de `BulletHit`. `test_bullet_wall_destroy_spawns_animated_hit_fx` comprueba el FX después de colisión con muro. La generación reportó 16 atlas y 0 fuentes requeridas sustituidas por placeholders. Los recursos de conversión siguen excluidos de Git.

## Etapa 2 — mundo, colisiones y orden

- El pase de `WallTop` se dibuja después de las entidades, conforme al orden de `objects/SubTopCont/Draw_0.gml:12-32` (paredes altas en la pasada posterior). Las colisiones de proyectiles y actores consultan las celdas `NT_TILE_WALL` de la misma cuadrícula que alimenta el dibujo; los límites sin suelo no se reinterpretan como paredes.
- `test_world_collision` ejecutó 200 semillas de nivel Desert con movimiento aleatorio del jugador y persecución del Maggot durante 60 ticks por semilla; comprueba que las máscaras fuente de ambos no se solapan con las celdas muro. El RNG es propio y no reproduce la secuencia de GameMaker.
- Persisten adaptaciones: la reflexión por ejes no equivale bit a bit a `move_bounce_solid`, la prueba de host no verifica capas de profundidad/píxeles en hardware y el spawn completo de la población GML corresponde a la siguiente etapa.

## Build ARM y uso

Última compilación ejecutada con `make all`: código 0, sin `warning:`/`error:`, produjo `nt3ds_runtime.elf`, `.smdh` y `.3dsx`. `arm-none-eabi-size`:

```text
   text    data     bss     dec     hex filename
 239320    7536  129080  375936   5bc80 nt3ds_runtime.elf
```

Mayores usos de pila reportados por `-fstack-usage` después del arreglo: `main` 768 bytes; `nt_game_step` 216 bytes; `draw_game_entity` 168 bytes. `nt_game_spawn_test_weapons` bajó de 8,280 a 112 bytes. No queda una función por encima de 2 KiB en las tablas `.su` generadas por este build.

Comandos:

```powershell
# Host, desde nt-recreated-public/nt3ds
$env:PATH = "C:\msys64\ucrt64\bin;C:\devkitPro\msys2\usr\bin;" + $env:PATH
make test

# Checker, desde nt-recreated-public
node nt3ds/tools/check_hud_formats.js

# Build, desde NT_3DS
$env:PATH = "C:\devkitPro\devkitARM\bin;C:\devkitPro\tools\bin;C:\devkitPro\msys2\usr\bin;" + $env:PATH
& 'C:\devkitPro\msys2\usr\bin\make.exe' all PYTHON='C:/Users/doove/OneDrive/Documentos/NT_3DS/.venv/Scripts/python.exe'
```

## Checklist de la prueba en Old 3DS (Punto de Prueba 1)

1. Abrir `nt3ds_runtime.3dsx` desde Homebrew Launcher y confirmar selector de idioma y que no crashea al aparecer el primer HUD.
2. Ver `runtime C99`; primer HUD debe decir `FPS --` brevemente, luego mostrar FPS válido. Revisar que cada línea inferior cabe en 320 px en ES y EN.
3. Disparar Revolver, Machinegun y Shotgun: revisar sprites de armas, balas, perdigones, casquillos e impactos/desaparición; dejar de disparar y confirmar que `NtPool` vuelve a cero. Para Bullet2, verificar que ya no quedan puntos blancos fijos después de que termine el fade.
4. Confirmar movimiento y disparos junto a paredes; el jugador/enemigos no deben aparecer dibujados por delante del top de muro en el orden observado.
5. Cambiar área y regenerar: confirmar que no quedan proyectiles ni casquillos del nivel anterior. Mirar que la memoria lineal se mantiene estable.
6. Si una comprobación falla, anotar área, semilla, idioma, arma y el último checkpoint de `sdmc:/nt3ds_log.txt`; no continuar a población hasta corregirlo.

No se probó en emulador ni consola desde esta sesión. Esperaré la confirmación de hardware antes de abordar la etapa 3, como pide el flujo por puntos de prueba.

## Continuación — población/animación y regresión MaggotSpawn (2026-12-10)

### Hecho en esta continuación

- Se corrigió la máscara del MaggotSpawn: su `.yy` tiene `spriteMaskId:null`, sprite por defecto `sprMSpawnIdle`, por lo que el generador ahora toma bbox y origen desde ese sprite en vez de emitir una hitbox vacía. Evidencia GML en `objects/MaggotSpawn/MaggotSpawn.yy:39-43` y detalle en `ENEMIES_SOURCE_NOTES.md`.
- Se cotejó el ciclo del Nest: `Create_0.gml:1-14` (`max_hp=12`, daño de contacto 0), `Destroy_0.gml:1-8` crea `MaggotExplosion` y drops, `MaggotExplosion/Create_0.gml:1-3` programa alarma a 2, y `Alarm_0.gml:1-13` crea seis Maggots `givekill=0` en abanico de 60 grados con speed 4. El runtime ahora usa temporizador estático de 2 ticks, NtPool/NtSpawnQueue y suprime crédito de baja a los hijos. Secuencia RNG, `move_contact_solid` y efectos visuales son adaptación; la secuencia exacta de GameMaker no se replica.
- Regresión nueva: extents no nulos, matar Nest con 12 HP, temporización de burst, seis descendientes, kills del Nest y ningún kill credit por los hijos.
- El usuario reporta además que se pide todo enemigo de toda zona excepto jefes. Se creó `tools/inventory_world_enemies.js` y se ejecutó: identifica **69 objetos no-jefe** descendientes de `enemy`, **13 áreas** con nombres de candidatos `__spawn`, y **11 objetos** bajo `bossenemy` excluidos. El catálogo resultante está en `WORLD_ENEMY_INVENTORY.md`. El inventario no implica que todos esos perfiles se hayan portado; IA y eventos de la mayoría siguen pendientes. Las variantes creadas dinámicamente también requieren revisión.
- Se inició galería de animaciones de prueba accesible con SELECT+X, atlas con orígenes por estado y selección de frame. Estos cambios compilan, pero no se revisó visualmente en 3DS; no se afirma como comportamiento verificado en hardware.

### Pruebas reales de esta continuación

Salida literal de `make test` (ejecutada en Windows con GCC 16 UCRT64; sanitizers no disponibles):

```text
sh tools/run_host_tests.sh
Host compiler: gcc
Sanitizers unavailable; running tests without sanitizers.
[test] test_pool ... PASS
[test] test_input ... PASS
[test] test_language ... PASS
[test] test_hud ... PASS
[test] test_entity ... PASS
[test] test_levelgen ... PASS
[test] test_gameplay ... PASS
[test] smoke_test ... PASS
Headless smoke passed: init, level, 30 ticks, ES/EN HUD states, enemy death, next level, player death/restart.
[test] test_world_collision ... PASS
[test] test_population ... PASS
10 de 10 suites PASS; 0 FAIL.
```

Salida literal del checker HUD:

```text
printf format check passed: 12 calls; literal formats and argument counts match.
```

El build ARM se ejecutó con `make all PYTHON=...` desde la raíz `NT_3DS`; código 0, enlazó `nt3ds_runtime.elf` y generó `nt3ds_runtime.3dsx`. No se ejecutó esta build en Azahar/Citra ni en una Old 3DS. En particular faltan comprobar visualmente el área tocable del Nest, el retraso de dos ticks, los seis Maggots, sus salidas de muros y la galería de frames.

### Estado / continuación

- Punto 2 no está cerrado: no se revisaron e implementaron todas las IA de Desert, la galería no tiene validación visual y GameOver sigue siendo simple. El requerimiento nuevo de todos los enemigos de todas las zonas supera el contenido del punto 2: hay inventario, pero no existe aún port fiel de sus 69 perfiles.
- Antes de ampliar simulación/animaciones que alteran la presentación, probar este `.3dsx` en Old 3DS con el checklist siguiente. No marcar los 69 como portados.
- Checklist: (1) el sprite MaggotSpawn recibe disparos en el cuerpo completo, no requiere impactos a pixel; (2) al destruirse aparece el efecto, tras el intervalo de dos ticks salen seis Maggots y no cuentan como bajas; (3) el test SELECT+X permite inspeccionar idle/walk/hurt/dead/fire y los orígenes se ven alineados; (4) confirmar idioma/HUD, arranque y memoria; (5) revisar que el resto de enemigos no fue afectado.

## Continuación — confirmación consola, frame final de cadáver y hurt de Fish

### Observación recibida del usuario

El usuario confirma que los cinco checks de la build anterior pasaron en Old 3DS y que se mantiene estable. Único defecto visual reportado: enemigos eliminados quedan en blanco/intermedio de idle, en vez de mostrar y retener el último frame de muerte. Esta observación corresponde a la build anterior; no es validación del build recién compilado aquí.

### Fuente y cambios

- GML muerte: `objects/enemy/Destroy_0.gml:9-27` crea CorpseActive con `spr_dead`; `objects/CorpseActive/Step_0.gml:4-13` cambia a Corpse conservando índice y velocidad; `objects/Corpse/Create_0.gml:4-5` configura `image_speed=0.4`; `objects/Corpse/Other_7.gml:1-3` fija `image_index=image_number-1`, `image_speed=0` al terminar. El bug era que el callback dibujaba todos los cadáveres con índice 0. Ahora el generador `generate_enemy_data.js` extrae la cantidad de frames de `spr_dead` desde el asset `.yy`, el core anima corpse a 0.4/tick, lo fija en el último y el renderer no aplica modulo para DEAD. `test_enemy_corpse_finishes_and_holds_dead_animation` verifica que avance y permanezca en ese índice.
- GML hurt Fish: `objects/Player/Create_0.gml:38-41,131`, `scripts/scrPlayerCreate/scrPlayerCreate.gml:61-64`, `scripts/scr_hit/scr_hit.gml:19-27`, `objects/Player/Step_0.gml:191-202`. Runtime conserva el estado HURT y el frame float, usa `sprMutant1Hurt` en todos los atlas de área y luego retorna a idle según `image_index>2`. El arma sigue dibujándose por su pase normal. `test_player_hurt_animation_uses_gml_state` cubre estado, avance y retorno; no extiende esto a otras razas.
- `AGENTS.md` ahora establece que toda respuesta de trabajo se documente en el handoff raíz y que los enemigos futuros no vuelvan a idle/blank al morir, sino que alcancen y congelen el último frame GML.

### Verificación de esta continuación

`make test` ejecutado en GCC UCRT64, salida literal:

```text
sh tools/run_host_tests.sh
Host compiler: gcc
Sanitizers unavailable; running tests without sanitizers.
[test] test_pool ... PASS
[test] test_input ... PASS
[test] test_language ... PASS
[test] test_hud ... PASS
[test] test_entity ... PASS
[test] test_levelgen ... PASS
[test] test_gameplay ... PASS
[test] smoke_test ... PASS
Headless smoke passed: init, level, 30 ticks, ES/EN HUD states, enemy death, next level, player death/restart.
[test] test_world_collision ... PASS
[test] test_population ... PASS
10 de 10 suites PASS; 0 FAIL.
```

Checker HUD: `printf format check passed: 12 calls; literal formats and argument counts match.` Build ARM desde raíz, código 0; preparó 16 atlas y reportó 0 sprites fuente sustituidos por placeholders; enlazó `nt3ds_runtime.elf` y produjo `nt3ds_runtime.3dsx`. MinGW no ofreció ASan/UBSan. No se ejecutó el build actual en consola/emulador; hace falta revisar la animación final del enemigo y el hurt del personaje.

### Estado

- Corpse final/hurt Fish: **adaptado, probado en PC y compilado ARM**; pendiente validación visual Old 3DS.
- Los cinco checks previos se registran como observación del usuario sobre la build anterior, no como prueba del build actual.
- Continúan pendientes el resto de animaciones/IA/GameOver y la expansión del usuario a todos los enemigos no-jefe de todas las zonas. El inventario de 69 objetos sigue siendo catálogo, no port. Consultar `WORLD_ENEMY_INVENTORY.md` y `PORT_NEXT_STEPS.md`.
