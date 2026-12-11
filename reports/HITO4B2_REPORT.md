# HITO 4B-2 — reporte de avance verificable

## Resultado general

El runtime C99 y la capa de plataforma compilan para ARM con devkitARM. Se añadieron correcciones y adaptaciones de A-H, pero el hito **no está cerrado**: la suite host nunca se ejecutó (este entorno no encontró gcc/clang/cc), no hubo prueba en Azahar/Citra/Old 3DS, y algunas etapas siguen siendo subconjuntos aproximados del GML. No se declara paridad ni presupuesto de rendimiento medido.

Los resúmenes históricos anteriores de este reporte se consolidan aquí: esta tabla de estado es la referencia actual.

| Etapa | Estado | Límite principal |
|---|---|---|
| A | Adaptado, ARM compila | HUD/selector ES-EN no comprobados visualmente; pruebas host no ejecutadas. |
| B | Adaptado, ARM compila | Colisión/rebote C aproxima `move_bounce_solid(false)`; no se probó trayectoria en host/dispositivo. |
| C | Adaptado, ARM compila | Animaciones se conectaron, pero IA/estados de todos los enemigos no están validados contra todos los eventos. |
| D | Adaptado, ARM compila | Cinco iconos/reservas conectados; no se comprobó layout real inferior. |
| E | Adaptado, ARM compila | Pool/cola/lógico/grid/culling/stress integrados; RNG no es GameMaker y ramas de loop/styleb/crown/TutCont/props no están completas. |
| F | Parcial, ARM compila | Drops HP/ammo básicos de Fish; falta selección fiel `scrAmmoDecideType`, reservas no portadas, coronas/mutaciones y tablas probabilísticas completas. |
| G | Parcial, ARM compila | Animación Fish y resumen de muerte de build; no reproduce roadmap, causa, save/desbloqueos ni menú GameOver original. |
| H | Parcial, ARM compila | Portal lógico/transición normal; no sprite/audio/FX/desaparición completa ni rutas secretas/Oasis/HQ/Cursed Caves. |

## A — interfaz ES/EN

Selector de idioma en filas separadas. La tabla de plataforma contiene textos legibles ES/EN y el HUD emplea el idioma elegido; hay tests host de claves/traducción/ancho. La suite no se ejecutó, y el ancho físico en pantalla de 320 px queda pendiente de dispositivo.

## B — proyectiles

Las notas comparativas GML/port están en `WEAPONS_SOURCE_NOTES.md`. Se mantienen las diferencias expresamente documentadas: secuencia RNG C, rebote de pared aproximado y sin validación host/visual. El atlas se regeneró (16 áreas, 0 sustituciones por placeholder) durante el build/pipeline.

## C-D — sprites y munición

El build incluye secuencias de sprites de estados y animación de muerte Fish según datos derivados, además de iconos/fondos de los cinco tipos de munición y reservas/capacidades generadas. Compila para ARM. No hubo ejecución visual ni host para verificar animación, cantidades o encaje.

## E — población, cola, culling y stress

- Sustituí el Maggot fijo de demo por `nt_game_spawn_area1_population`, usando flags candidatos de `nt_levelgen` y la tabla generada `nt_area1_spawn_choices`.
- La fuente normal usa cap `3 + difficulty/1.5` (`scripts/scrPopulate/scrPopulate.gml:183`) y `GameCont.hard=0` (`objects/GameCont/Create_0.gml:9`). Las ramas de Desert y pesos están en `scripts/scrPopEnemies/scrPopEnemies.gml:17-41`; el filtro 160 px en `:7-10`. Excluí Barrel por ser prop, fuera del alcance.
- Integré cola estática de 512 requests, contador lógico, servicio tras liberar pool y limpieza por nivel. Una cola fija de pickups conserva entidades si el pool de pickups está lleno. Grid fija 64x128 para candidatos de colisiones y culling activo/cercano/congelado. Los límites de memoria/radio de culling son parámetros de plataforma, no datos del juego.
- SELECT+Y invoca stress de hasta 96 Maggots; selección ES/EN y stress no son funciones del original.
- La población sigue siendo aproximada: no porta secuencia RNG de GameMaker, `styleb`, branches por loops/crown/TutCont, segunda pasada especial ni bloqueo exacto por props. El HUD/log no ofrece aún breakdown CPU de update/colisiones/draw.
- Tests host escritos para determinismo/cola/lógico/culling pero no ejecutados. `tests/test_gameplay.c` sí pasó comprobación sintáctica ARM (`arm-none-eabi-gcc -fsyntax-only`, exit 0). Esto no es ejecución de test.

## F — drops

`enemy_destroy` consulta registros generados y crea pickups de HP/munición para el subset soportado. Valores fuente y exclusiones están en `ENEMIES_SOURCE_NOTES.md`: faltan AmmoDecideType completo, tipos Bolt/Explosive/Energy, ramas de armas, Rabbit Paw, crowns, mutations, Confiscate, Birthday y coop. La visual de pickup es placeholder verde/amarillo. B mantiene el override de recogida de la build; el GML recoge AmmoPickup por proximidad (`objects/AmmoPickup/Step_0.gml:27-30`). El roll C no reproduce el RNG de GML y no se declara probabilidad equivalente.

## G — muerte / estadísticas

Fish mantiene animación de muerte y el HUD inferior presenta área/subárea y bajas; A confirma reinicio simple. Source GameOver revisado en `objects/GameOver/Create_0.gml:1-49`, `objects/GameOver/Draw_0.gml:15-60`; bajas se incrementan en `objects/enemy/Destroy_0.gml:1-2`. El port no implementa roadmap, causa, save/unlocks, daily ni botones originales. Reinicio por A es una adaptación de la build.

## H — portal y transición

Implementé estado de portal en el núcleo: aparece cuando el total lógico llega a cero, usa el exit candidate, atrae al jugador según distancia/velocidad documentadas y espera 90 ticks tras entrar; la plataforma transita a la siguiente subárea/área usando la pantalla de carga existente. La secuencia normal de macros es 0..7, y después de Palace vuelve a Campfire con loop incrementado (`objects/GameCont/Other_5.gml:90-141`, `scripts/macros_general/macros_general.gml:538-552`). Areas vacías producen portal inmediato como modo debug solicitado.

El visual es un anillo placeholder; no están integrados los sprites `sprPortalSpawn`/`sprPortal`/`sprPortalDisappear`, sonidos, shocks/FX, cierre/desaparición, ocultado/animación de entrada y recargas. Tampoco están modeladas las rutas secretas, HQ/Oasis, Cursed Caves ni dificultad de loop completa. Referencias evento por evento en `ENEMIES_SOURCE_NOTES.md`.

## Validaciones reales

`make test` se intentó repetidamente desde `nt-recreated-public/nt3ds`. Salida literal (el runner retorna 0, pero no compila/ejecuta nada):

```text
sh tools/run_host_tests.sh
No host C compiler found (tried gcc, clang, cc).
Install GCC/Clang (e.g. MSYS2: pacman -S mingw-w64-ucrt-x86_64-gcc),
open a shell where it is on PATH, then run: make test
```

La fuente `tests/test_gameplay.c` pasó `arm-none-eabi-gcc -std=gnu99 -Wall -Wextra -fsyntax-only -Iinclude -Idata tests/test_gameplay.c` (exit 0). Solo es comprobación sintáctica.

La última compilación ARM tras H terminó con exit 0: `main.c`, `linking nt3ds_runtime.elf`, `built ... nt3ds_runtime.3dsx`. Builds incrementales anteriores a E, F y G también devolvieron exit 0. No se ejecutó emulador ni Old 3DS; no se midió el objetivo ≤20 ms promedio/≤28 ms máximo con stress.

## Comandos

```powershell
# Suite host (requiere gcc/clang/cc instalado y en PATH)
cd C:\Users\doove\OneDrive\Documentos\NT_3DS\nt-recreated-public\nt3ds
make test

# Build ARM
cd C:\Users\doove\OneDrive\Documentos\NT_3DS
$env:PATH='C:\devkitPro\devkitARM\bin;C:\devkitPro\tools\bin;C:\devkitPro\msys2\usr\bin;'+$env:PATH
& 'C:\devkitPro\msys2\usr\bin\make.exe' all
```

Para Azahar/Citra, lanzar `nt3ds_runtime.3dsx` desde Homebrew Launcher. Para Old 3DS, copiar a `sd:/3ds/nt3ds_runtime/nt3ds_runtime.3dsx` y abrirlo desde Homebrew Launcher. No se probó ninguno de estos pasos aquí.

## Checklist de hardware pendiente

- **A:** selector sin solapamiento; confirmar ES y EN y revisar todas las líneas al borde derecho.
- **B:** disparar cada arma a pared y vacío; revisar sprite, impacto/rebote, fade y desaparición.
- **C:** revisar idle/walk/hurt/dead del área 1 y muerte animada del Fish.
- **D:** comprobar iconos/cantidad/capacidad tras disparar y recoger.
- **E:** verificar población por semilla, logical = vivos + cola; mover cámara para revisar culling; cambiar nivel y comprobar limpieza; SELECT+Y debe solicitar stress, cola drenar al morir; revisar log y medir presupuesto.
- **F:** matar perfiles con `scrDrop`, recoger HP/ammo con B, verificar que se conserva si pool se llena.
- **G:** morir, revisar animación y resumen ES/EN; A reinicia y restaura la partida de prueba.
- **H:** en Desert limpiar la población, esperar portal y transición a la subárea siguiente; en áreas vacías observar portal inmediato debug; probar Palace→Campfire solo como secuencia normal.

Siguiente: habilitar un compilador host, ejecutar/corregir toda la suite; completar primero los TODO de F/E, integrar portal assets/efectos y validar todas las checklist en consola. No iniciar 4C antes de esas verificaciones.

## Cierre parcial G/H y correcciones solicitadas (build 2026-12-10)

La consulta del usuario confirmó que el checklist anterior estaba completo en Old 3DS, pero observó deriva del jugador sin input, drops recogibles con B y portal sin ancla en el último cadáver. Esa confirmación corresponde al build anterior, no al build de esta actualización.

### Qué se modificó

- `nt_input_resolve` aplica un deadzone de plataforma de 0.12 al Circle Pad si no hay cruceta; no es un dato de gameplay del GML. Regresión host comprueba que el ruido pequeño no mueve ni cambia el apuntado.
- Ammo/HP pasan a atracción y recogida automática; B solo busca armas. Se aplican 32 px de radio de atracción, 6 px/tick y efecto de desaparición `sprSmallChestFade` según GML citado en `PICKUPS_SOURCE_NOTES.md`. El contacto exacto de máscara y colisión de drops con muros siguen adaptados.
- El portal ahora requiere que el evento de fin de animación de un cadáver ocurra con el contador lógico de enemigos en cero, espera 30 ticks y usa la posición actual del cadáver al vencer la espera. No utiliza la salida procedural. Si no hay cadáver elegible, no aparece portal.
- Los cadáveres conservan movimiento/fricción antes de fijar ancla; colisión de la máscara muerta se aproxima con grid.
- Atlas integra sprites de spawn/idle/disappear del portal y de SmallChestFade. Draw usa las secuencias fuente; fuentes requeridas: 16 atlas, cero placeholders en la conversión reportada.
- HUD de muerte muestra resumen ES/EN (área/subárea, kills/deaths existentes) y el control A de reinicio; contador de muerte se incrementa al morir, antes del reinicio. Esto adapta una porción de GameOver; roadmap, causa de muerte, guardado, desbloqueos y botones originales siguen pendientes/fuera de alcance.
- Portal implementa spawn/idle/disappear, atracción 96 px con velocidades 2/5 px/tick, ocultación del jugador a los ~30 ticks y transición a 90 ticks. Ruta normal de área se mantiene; blockers, rutas secretas, HQ/Oasis y efectos/audio completos no están portados.

### Pruebas ejecutadas realmente

En `nt-recreated-public/nt3ds`, `make test` terminó con `10 de 10 suites PASS; 0 FAIL.`. GCC UCRT64 no tuvo sanitizer disponible; se ejecutó sin ASan/UBSan. Incluye input/deadzone, auto pickup y bloqueo de B para drops, animación fade, portal ausente sin cadáver, ancla desde cadáver, ocultación/entrada, death stats y smoke headless.

`node tools/check_hud_formats.js` terminó con `printf format check passed: 12 calls; literal formats and argument counts match.`

Desde raíz, `make all PYTHON=...` terminó con código 0 y generó `nt3ds_runtime.3dsx`; salida final: `main.c`, `nt_gameplay.c`, `linking nt3ds_runtime.elf`, `built ... nt3ds_runtime.3dsx`. No se ejecutó este build nuevo en Azahar/Citra ni en Old 3DS.

### Siguiente paso obligatorio

Probar este `.3dsx` en Old 3DS con el checklist de `PORT_NEXT_STEPS.md`. No empezar 4C hasta recibir el resultado porque esta build toca entrada, HUD, muertes, pickups, atlas y portal.
