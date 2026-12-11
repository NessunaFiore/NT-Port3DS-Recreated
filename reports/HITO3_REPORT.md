# Hito 3 — jugador, subset de armas y proyectiles

## Resultado

- Se documentó la lectura del GML, los valores y las referencias por archivo/línea en [WEAPONS_SOURCE_NOTES.md](./WEAPONS_SOURCE_NOTES.md).
- `tools/generate_weapon_data.js` genera la tabla C de Fish y el subset Revolver, Machinegun y Shotgun desde el GML. La selección está limitada al starter de Fish más dos armas de fuego ordinarias de área 0; no se afirma que sea el loadout ni el inventario total del juego.
- El núcleo C99 integra movimiento y aim del jugador, colisión contra la cuadrícula, cadencia/munición, proyectiles Bullet1/Bullet2 y casquillos decorativos. Usa `NtEntityWorld` para el jugador, `NtPool` para proyectiles críticos y `NtRing` para casquillos. No reserva heap por frame.
- La slice mantiene el visor de nivel y la etiqueta `runtime C99`. B dispara; Y cicla los tres perfiles como control de depuración; Circle Pad/cruceta mueven y el táctil apunta. HUD muestra arma, munición, recarga y ocupación de pools.
- Se corrigió el generador para emitir literales `float` C válidos (p. ej. `16.0f`). También se ajustó el comportamiento de casquillos: el branch Shotgun de `scrFire` no los genera. El ring se dibuja revisando toda su capacidad para manejar wrap-around.

## Qué compila / validación ejecutada

### Prueba host

Comando ejecutado, desde `nt-recreated-public/nt3ds`:

```powershell
& 'C:\devkitPro\msys2\usr\bin\make.exe' test
```

Salida literal:

```text
sh tools/run_host_tests.sh
No host C compiler found (tried gcc, clang, cc).
Install GCC/Clang (e.g. MSYS2: pacman -S mingw-w64-ucrt-x86_64-gcc),
open a shell where it is on PATH, then run: make test
```

Exit code 0 del runner; los tests C **no se ejecutaron**. Por tanto no se afirma que movimiento, colisión, cadencia, rebote, capacidad de pool o determinismo estén probados. `tests/test_gameplay.c` contiene casos para ejecutarlos cuando haya compilador.

### Build Old 3DS

Primero, el build detectó que el generador escribía literales no válidos como `16f`; se corrigió el generador, se regeneró la tabla y se repitió el build. Comando final ejecutado desde la raíz del workspace:

```powershell
$env:PATH='C:\devkitPro\devkitARM\bin;C:\devkitPro\tools\bin;C:\devkitPro\msys2\usr\bin;'+$env:PATH
& 'C:\devkitPro\msys2\usr\bin\make.exe' all PYTHON='C:/Users/doove/AppData/Local/Python/pythoncore-3.14-64/python.exe'
```

Salida final observada:

```text
Generated 3 weapon profiles and Fish base parameters from GML.
main.c
nt_gameplay.c
nt_weapon_data.c
linking nt3ds_runtime.elf
built ... nt3ds_runtime.smdh
built ... nt3ds_runtime.3dsx
```

El proceso de build terminó con exit code 0. Esto confirma compilación/enlace ARM, **no** ejecución funcional en consola ni emulador.

## Qué no se probó / diferencias pendientes

- No se proporcionó el resultado de Azahar: el mensaje conserva literalmente `[PEGA AQUÍ lo que viste...]`. No inferí si arranca o falla, ni tuve capturas para corregir.
- No se ejecutó en Azahar, Citra ni Old 3DS, y no hay mediciones de FPS en hardware.
- No hay compilador C host, por lo que los tests no corrieron.
- No hay paridad bit a bit del RNG/`orandom` de GameMaker. El core usa el RNG portable existente; la misma semilla produce resultados deterministas dentro del core, pero distinta secuencia respecto al runtime GML.
- Bullet2 marca `fading` cuando baja del umbral de velocidad fuente, pero todavía no reproduce el reloj/frame exacto de su animación ni el evento `Other_7` que lo destruye. No se añadió un TTL inventado.
- El movimiento y la colisión Fish son una traducción aproximada del paso normal de `Collision_Wall`, no una comparación de trazas del runtime GML. La máscara del jugador se toma del recurso `mskPlayer` `.yy`; no se confunde la variable `size` con el hitbox.
- Y recorre perfiles con munición de prueba calculada desde operandos del loadout fuente cuando el tipo está vacío. No implementa `scrSwapWeps`; documentado como adaptación, no como comportamiento GML.
- El dibujo del jugador/proyectiles/casquillos usa primitivas de citro2d, no sprites originales. No hay daño a enemigos, sonido, recoil, screenshake ni proyectiles de otras armas.

## Reproducir

Tests en host con GCC/Clang accesible desde `PATH`:

```sh
cd nt-recreated-public/nt3ds
make test
```

Regenerar tablas desde el checkout GML (Node.js) y compilar `.3dsx` con devkitPro/Python configurados, desde la raíz del workspace:

```powershell
& 'C:\Program Files\nodejs\node.exe' nt-recreated-public/nt3ds/tools/generate_weapon_data.js
$env:PATH='C:\devkitPro\devkitARM\bin;C:\devkitPro\tools\bin;C:\devkitPro\msys2\usr\bin;'+$env:PATH
& 'C:\devkitPro\msys2\usr\bin\make.exe' all PYTHON='C:/Users/doove/AppData/Local/Python/pythoncore-3.14-64/python.exe'
```

Para Azahar/Citra: abrir/importar `nt3ds_runtime.3dsx` desde Homebrew Launcher o copiarlo a la SD virtual y seleccionarlo allí. Para Old 3DS: copiar el `.3dsx` a la SD, iniciar Homebrew Launcher y seleccionarlo. Estos pasos no se ejecutaron aquí. Controles esperados de la slice: Circle Pad/cruceta mueve, táctil apunta, B dispara y Y cambia el perfil de prueba.

## Siguientes pasos propuestos

1. Ejecutar `make test` en un host con GCC/Clang y corregir cualquier fallo observado.
2. Obtener el resultado/captura de Azahar y probar el `.3dsx` antes de añadir más gameplay.
3. Comparar trazas de Fish y proyectiles en GML para cerrar timing de aceleración/fricción, reload, colisiones y animación de Bullet2; conservar las referencias fuente.
4. Completar la equivalencia del cambio real de arma y el ciclo de vida visual antes de ampliar el subconjunto.

Assets originales y conversiones siguen excluidos por `.gitignore`; no se añadieron assets al port.
