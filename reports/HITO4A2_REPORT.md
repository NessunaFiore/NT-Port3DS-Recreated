# Hito 4A.2 — controles temporales, HUD y pickups

## Implementado

- Añadí `nt_input_resolve` como función pura C99, aislada de libctru. Combina circle pad y cruceta y normaliza el vector; el apuntado usa toque o conserva/actualiza el ángulo con la última dirección de movimiento. El único binding table de botones físicos está en `source/platform/input_controls.h`; `main.c` lee HID y entrega el estado abstracto.
- Controles: Circle Pad/cruceta mueven; A dispara (mantener queda sujeto al campo `automatic` generado desde GML); B recoge; R avanza área; L avanza subárea; START sale; X regenera; Y cicla el arma. SELECT conserva el cambio 30/30 ↔ 60/30.
- El HUD se compactó, separó la leyenda en renglones y ahora mide el bloque de texto mediante `C2D_TextGetDimensions`, reduciendo escala si hace falta para no exceder 308 px de ancho útil y 232 px de alto. El renglón más largo de formato es inferior a 60 caracteres; en la escala base 0.36 el chequeo real de dimensiones prevalece sobre esa estimación. El primer segundo muestra `FPS --`, nunca FPS 0 como dato medido.
- Agregué pool crítico fijo para pickups (`NtPool`), swap de arma y limpieza al regenerar/cambiar. Revolver, Machinegun y Shotgun de depuración se colocan en las celdas candidatas prop/cofre más cercanas al inicio. Son fixtures del port, no una afirmación sobre el spawn original. Se dibujan con sus sprites del atlas de área.
- El hook `nt_game_add_pickup` permite tipo, posición, radio y carga; las armas usan colisión de máscaras fuente, mientras los tipos genéricos pueden declarar radio. B ejecuta una única acción sobre el pickup elegible más cercano. `NT_DEBUG_PICKUPS_WITH_B` queda en 1. Ammo/HP no se implementan en este hito.
- Las transiciones llevan una pantalla de carga y separan clear pools, descarga del atlas, carga del nuevo atlas y generación en frames distintos. Cada fase escribe `transition from->to phase=... us=...` en `sdmc:/nt3ds_log.txt`; los HUD de carga siguen dibujándose durante la transición.

La base de recogida GML y sus excepciones están documentadas con ruta/línea en [PICKUPS_SOURCE_NOTES.md](./PICKUPS_SOURCE_NOTES.md). El port reproduce máscara/interacción cercana, intercambio simple y reservas por tipo. No implementa maldiciones, armas secundarias, extra-weapons, sonidos, curación por crown ni lógica `cuz_fun` fuera del alcance.

## Verificación ejecutada

Compilación ARM con devkitARM/libctru/citro2d, desde la raíz del workspace:

```powershell
$env:PATH='C:\devkitPro\devkitARM\bin;C:\devkitPro\tools\bin;C:\devkitPro\msys2\usr\bin;'+$env:PATH
& 'C:\devkitPro\msys2\usr\bin\make.exe' all
```

La última compilación forzada rehízo los atlas y fuentes; su salida final fue:

```text
nt_pool.c
nt_enemy_data.c
nt_weapon_data.c
linking nt3ds_runtime.elf
built ... nt3ds_runtime.smdh
built ... nt3ds_runtime.3dsx
```

`4070832` bytes es el tamaño del `.3dsx` observado por `Get-Item`, no una prueba de ejecución.

Intenté `make test` en `nt-recreated-public/nt3ds`. Salida literal:

```text
sh tools/run_host_tests.sh
No host C compiler found (tried gcc, clang, cc).
Install GCC/Clang (e.g. MSYS2: pacman -S mingw-w64-ucrt-x86_64-gcc),
open a shell where it is on PATH, then run: make test
```

Por tanto, **no se compiló ni ejecutó ningún test host**. Quedaron añadidas pruebas de entrada y de spawn/recogida/intercambio/radio genérico/limpieza, pero no están validadas en host. El `.3dsx` compila; no pude probar Azahar/Citra ni la consola en esta sesión. Los tiempos de transición, ajuste visual del HUD, mapeo físico y recogida tampoco están confirmados en hardware.

## Reproducir

Pruebas host después de instalar GCC en PATH (MSYS2 UCRT64):

```powershell
make -C nt-recreated-public/nt3ds test
```

Build ARM desde la raíz:

```powershell
$env:PATH='C:\devkitPro\devkitARM\bin;C:\devkitPro\tools\bin;C:\devkitPro\msys2\usr\bin;'+$env:PATH
& 'C:\devkitPro\msys2\usr\bin\make.exe' all
```

Prueba en Azahar/Citra: copiar `nt3ds_runtime.3dsx` a la SD virtual y abrirlo desde Homebrew Launcher. En Old 3DS: copiarlo a `sdmc:/3ds/nt3ds_runtime.3dsx` y abrirlo desde Homebrew Launcher. El log queda en `sdmc:/nt3ds_log.txt`.

## Checklist Old 3DS

1. Inicio: arriba aparece `runtime C99`; HUD abajo enseña `FPS --` inicialmente y luego el contador, sin texto recortado.
2. Circle Pad y cruceta solo mueven, combinados en diagonal sin aumentar velocidad; no cambian áreas. Tocar la pantalla inferior apunta; sin toque, moverse actualiza el apuntado y dejar de moverse conserva ese ángulo.
3. A dispara; mantener A con Machinegun sostiene el auto-fire. B junto a un arma visible la recoge/intercambia; validar reservas de balas y shells separadas. Y sigue siendo el selector de depuración.
4. R avanza áreas y L subáreas con vuelta al final; X regenera semilla; START sale; SELECT conserva su alternancia de frecuencia.
5. Cambiar área: confirmar pantalla de carga visible y leer en log las fases `clear-pools`, `unload-atlas`, `load-atlas`, `generate-level` con origen/destino y microsegundos. Verificar que no aparece una pausa en negro ni un HUD congelado.
6. Confirmar que los tres pickups aparecen en candidatos cercanos al inicio, que se limpian con regenerar/cambio de área y que la memoria lineal sigue estable.

## Siguiente paso

Instalar/poner GCC host en PATH y ejecutar las pruebas nuevas antes de continuar. Resolver fallos de test, correr la lista de hardware y ajustar el comportamiento/mediciones con sus observaciones. No se comenzó Hito 4B.
