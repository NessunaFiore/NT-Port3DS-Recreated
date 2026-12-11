# Hito 4A — correcciones de la slice Old 3DS

## Cambios realizados

- Proyectiles Bullet1 ahora se prueban contra el segmento recorrido por frame y contra el bbox rectangular de su máscara GML; solo las celdas `NT_TILE_WALL` producen colisión. Void/out-of-level no es un `Wall` y no destruye proyectiles: el GML no declara un evento Outside Room para Bullet1/Bullet2. El HUD distingue los que están vivos fuera del mapa y conserva el contador de “destruidos fuera” en cero mientras no exista una regla fuente que los destruya.
- Bullet2 rebota con la geometría de pared y la decadencia fuente; bajo velocidad 6 cambia a `sprBullet2Disappear` con `image_speed=0.4` y se libera cuando termina la secuencia de 5 frames / llega `Other_7`. No se inventó un timer. Las máscaras/extensiones y los datos de fade salen de `mskBullet1.yy`, `mskBullet2.yy`, `Bullet2/Step_0.gml` y `sprBullet2Disappear.yy`, mediante `generate_weapon_data.js`.
- Los proyectiles y casquillos se vacían al cambiar de área y al regenerar, antes de la pantalla de carga.
- CPU se mide desde el retorno de `C3D_FrameBegin` hasta antes de `C3D_FrameEnd`, excluyendo la espera/sincronización de FrameEnd. Citro3D instalado declara `C3D_GetDrawingTime`, `C3D_GetProcessingTime` y `C3D_GetCmdBufUsage`; los dos primeros se reportan en microsegundos (valores ms de la API × 1000) y el buffer como porcentaje. HUD muestra promedios/máximos de la ventana móvil de 120 renders y porcentaje del presupuesto activo. El log SD agrega una línea cada 5 s con FPS min/prom/max, CPU/GPU prom/max, proyectiles, máximos >20 ms por CPU/GPU y causa etiquetada (área, disparo, regenerar).
- El modo por defecto presenta un render cada dos VBlank (30 renders/s); la simulación acumula ticks a 30 Hz. SELECT cambia a render 60 Hz con actualización lógica igualmente limitada a 30 Hz. El valor de referencia es `options/main/options_main.yy:18` (`option_game_speed: 30`). El test añadido verifica que 30 ticks mueven una bala `velocidad * 30` unidades en un segundo lógico. Esto prueba la conversión del port cuando se ejecute el test; aún no hay ejecución host disponible.
- Se unificó la transformación visual mundo→pantalla con la decisión de port `NT_WORLD_SCALE=1.0` (no es un valor GML): 1 píxel de room GML equivale a 1 píxel de pantalla. El paso 32 px aparece en `scripts/scrMakeFloor/scrMakeFloor.gml:2-3`; Floor es 32×32 (`sprites/sprFloor0/sprFloor0.yy:22,104`), Fish idle/walk son 24×24 (`sprMutant1Idle.yy:22,93`, `sprMutant1Walk.yy:24,97`) y las balas 16×16 (`sprBullet1.yy:32,178`, `sprBullet2.yy:20,93`). La máscara Fish mide 8×10, bbox `[4..11]×[4..13]`, en sprite 16×16 (`sprites/mskPlayer/mskPlayer.yy:5-8,19,80-81,91`); movimiento/colisión ahora usa esas extents rectangulares generadas, no el círculo aproximado anterior. Las máscaras de bala también conservan extents rectangulares generadas desde sus `.yy`. Se añadió test de proporción máscara/celda. En 400×240 se ve una ventana equivalente a 400×240 píxeles GML = 12.5×7.5 celdas de 32 px. No se halló una resolución de cámara fija en la configuración consultada que permita afirmar equivalencia de encuadre al original; la slice usa el tamaño físico top de 400×240.
- El atlas de cada área incluye Fish idle/walk y Revolver/Machinegun/Shotgun. El dibujo del cuerpo voltea horizontalmente según `gunangle` y dibuja el arma delante/detrás según `back`; las orientaciones/orígenes salen de los `.yy`. `Player/Draw_0.gml:103-135` no define un muzzle flash genérico. `trigger_fingers_shine` se inicializa a 0 (`Player/Create_0.gml:81`) y solo decrece (`Player/Step_0.gml:607-612`); el subset no tiene una fuente que lo incremente, por lo que se usa el frame 0 del arma.
- Palace: el GML da `goal=420` (`scripts/scrArea/scrArea.gml:131`), pero su última subárea no sigue el bucle normal de FloorMaker. `objects/FloorMaker/Step_0.gml:4-66` crea una matriz fija de 8×48 menos 8 celdas de borde (=376), y luego cuatro `BigGeneratorInactive`; `:51-60` intenta añadir 2×3 Floors bajo cada uno. `Floor/Create_0.gml:1-4` destruye duplicados. El C anterior imitaba solo la matriz y por eso mostraba 376/420. Se añadió la huella GML de los cuatro generadores, calculada con `sprBigGeneratorInactive.yy` (bbox_top=1, yorigin=32); seis celdas se superponen con la matriz y las restantes son celdas nuevas. El test host espera 394 en esta traducción. **394 es una expectativa derivada del código, no un resultado ejecutado**, y queda por confirmar con host/Old 3DS antes de declararla correcta.

## Pruebas y compilación ejecutadas

`make test` se ejecutó desde `nt-recreated-public/nt3ds`. Salida literal:

```text
make: Entering directory '/home/doove/OneDrive/Documentos/NT_3DS/nt-recreated-public/nt3ds'
sh tools/run_host_tests.sh
No host C compiler found (tried gcc, clang, cc).
Install GCC/Clang (e.g. MSYS2: pacman -S mingw-w64-ucrt-x86_64-gcc),
open a shell where it is on PATH, then run: make test
make: Leaving directory '/home/doove/OneDrive/Documentos/NT_3DS/nt-recreated-public/nt3ds'
```

El proceso termina con exit code 0, pero **ninguna prueba C se compiló o ejecutó**. Tampoco se generó `LEVELGEN_STATS.md`; hacerlo sin haber corrido las 200 semillas sería inventar resultados. `tests/test_levelgen.c` ahora genera esa tabla al ejecutarse.

Se regeneraron las tablas de armas/máscaras y los 16 atlas con el script de assets (0 sprites requeridos faltantes/placeholders). Se compiló y enlazó el `.3dsx` con devkitARM/libctru/citro2d, exit code 0:

```powershell
& 'C:\Program Files\nodejs\node.exe' nt-recreated-public/nt3ds/tools/generate_weapon_data.js
& 'C:/Users/doove/AppData/Local/Python/pythoncore-3.14-64/python.exe' nt-recreated-public/nt3ds/tools/prepare_area_assets.py
$env:PATH='C:\devkitPro\devkitARM\bin;C:\devkitPro\tools\bin;C:\devkitPro\msys2\usr\bin;'+$env:PATH
& 'C:\devkitPro\msys2\usr\bin\make.exe' all PYTHON='C:/Users/doove/AppData/Local/Python/pythoncore-3.14-64/python.exe'
```

El resultado observado fue `built ... nt3ds_runtime.3dsx` (4,067,292 bytes). **No** se ejecutó ese binario en Azahar/Citra ni en hardware; no se dispone de esos emuladores ni de una consola en esta sesión. Por tanto, CPU/GPU, FPS, borrado visual de proyectiles, animación/arma, el layout Palace 394 y ausencia de degradación de memoria no están verificados en runtime.

## Reproducir

Desde la raíz del workspace, pruebas host:

```powershell
make -C nt-recreated-public/nt3ds test
```

En Windows, instalar un GCC host (por ejemplo `pacman -S mingw-w64-ucrt-x86_64-gcc` en MSYS2 UCRT64), añadir `C:\msys64\ucrt64\bin` al `PATH` y repetir. El test de nivel escribe `nt-recreated-public/nt3ds/LEVELGEN_STATS.md` al ejecutarse.

Build ARM desde raíz (comandos exactos):

```powershell
& 'C:\Program Files\nodejs\node.exe' nt-recreated-public/nt3ds/tools/generate_weapon_data.js
& 'C:/Users/doove/AppData/Local/Python/pythoncore-3.14-64/python.exe' nt-recreated-public/nt3ds/tools/prepare_area_assets.py
$env:PATH='C:\devkitPro\devkitARM\bin;C:\devkitPro\tools\bin;C:\devkitPro\msys2\usr\bin;'+$env:PATH
& 'C:\devkitPro\msys2\usr\bin\make.exe' all PYTHON='C:/Users/doove/AppData/Local/Python/pythoncore-3.14-64/python.exe'
```

Azahar/Citra: copiar `nt3ds_runtime.3dsx` a la SD virtual del emulador y arrancarlo desde Homebrew Launcher; no es posible dar un comando CLI específico sin conocer/instalar la edición del emulador disponible. Consola: copiar el archivo a `sdmc:/3ds/nt3ds_runtime.3dsx` y arrancar desde Homebrew Launcher. Log: `sdmc:/nt3ds_log.txt`.

## Checklist para la Old 3DS

1. En arranque: etiqueta `runtime C99`; caminar y verificar Fish idle/walk, arma visible y que apunte/voltee según dirección.
2. Disparar una ráfaga de Machinegun hacia las cuatro paredes y fuera del mapa: balas no quedan atrapadas dentro del muro; las Bullet1 se destruyen al tocar Wall. Los disparos al vacío permanecen vivos porque el GML no incluye evento Outside Room; confirmarlo en `fuera-mapa` y `destruidas fuera=0`.
3. Seleccionar Shotgun, observar rebote Bullet2 y que desaparezca después de ralentizarse; regenerar con X y cambiar área L/R: pools de proyectiles y casquillos deben quedar en cero al acabar la pantalla de carga.
4. Confirmar modo inicial 30 FPS; SELECT activa render 60 / lógica 30. En HUD comparar CPU/GPU promedio/máximo y presupuesto; el tiempo no debe quedar fijo en ~16.7 ms solo por VSync.
5. Revisar `sdmc:/nt3ds_log.txt` luego de 5 s: FPS, CPU/GPU, proyectiles y picos con causa.
6. En Palace última subárea, el HUD debe mostrar 394/420 si la interpretación de los cuatro generadores quedó exacta; si muestra otra cifra, guardar log/captura antes de atribuirlo a GML.
7. Comparar memoria libre tras varias vueltas; debe permanecer estable, como en la observación anterior del usuario.

## Puerta del Hito 4B

No se inició implementación de enemigos, daño ni drops. Las pruebas host del 4A todavía no se ejecutaron, así que la etapa de 4B permanece detenida de acuerdo con el requisito de verificar cada fase antes de avanzar.
