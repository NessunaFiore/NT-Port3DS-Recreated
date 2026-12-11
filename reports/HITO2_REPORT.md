# Hito 2 — generación de niveles y slice visual

## Resultado

- El Makefile raíz integra `nt_levelgen.c`, las tablas generadas desde GML, los 16 atlas de área y `source/platform/main.c`; el enlace ARM produjo `nt3ds_runtime.3dsx` (4,001,160 bytes en esta compilación). La slice ofrece L/R área, arriba/abajo subárea, X semilla, movimiento, cámara, HUD de memoria/FPS/tiempo y etiqueta `runtime C99`. El área muestra suelo, paredes, marcador de salida y candidatos; no incorpora gameplay real.
- La conversión de assets ejecutada informó: `Generated 16 area atlases; 0 source sprites replaced by placeholders.` No faltan tilesets requeridos por la slice.
- La tabla de 26 pares área/subárea ordinarios se genera con `tools/generate_area_data.py`; las fuentes y referencias están en [LEVELGEN_SOURCE_NOTES.md](./LEVELGEN_SOURCE_NOTES.md).
- El generador C implementa los patrones de área, ramificación/terminación probabilística, paredes candidatas y disposición fija de arenas descritos allí. Es una traducción aproximada del orden de pasos de GameMaker, no una verificación de paridad: el loop de frames/instancias, RNG nativo visual y populación real de props/cofres/enemigos aún no están reproducidos. `goal` es el umbral fuente, no un rango máximo de suelo garantizado. El selector usa 0 loops y semilla de prueba; daily/weekly/custom no se cargan.
- Se corrigió el include `limits.h` encontrado durante la compilación. Todos los `C2D_TargetClear`, `C2D_SceneBegin` y dibujos permanecen entre `C3D_FrameBegin`/`C3D_FrameEnd`.

## Validación ejecutada

Compilación ARM ejecutada desde la raíz del port:

```powershell
$env:PATH='C:\devkitPro\devkitARM\bin;C:\devkitPro\tools\bin;C:\devkitPro\msys2\usr\bin;'+$env:PATH
& 'C:\devkitPro\msys2\usr\bin\make.exe' all PYTHON='C:/Users/doove/AppData/Local/Python/pythoncore-3.14-64/python.exe'
```

Salida de compilación observada: `linking nt3ds_runtime.elf`, `built ... nt3ds_runtime.smdh`, `built ... nt3ds_runtime.3dsx`; exit code 0. `tex3ds` convirtió los 16 atlas. Se volvió a ejecutar `make all` tras ajustar las dependencias del sello; esa última ejecución terminó con exit code 0 y produjo `.smdh` y `.3dsx`.

Pruebas host solicitadas (salida literal):

```text
sh tools/run_host_tests.sh
No host C compiler found (tried gcc, clang, cc).
Install GCC/Clang (e.g. MSYS2: pacman -S mingw-w64-ucrt-x86_64-gcc),
open a shell where it is on PATH, then run: make test
```

El comando ejecutado fue `make test` dentro de `nt-recreated-public/nt3ds`; exit code 0, pero **no ejecutó las pruebas C**. Por tanto conectividad, determinismo, bordes, capacidades y conteos no se han probado en host. Tampoco se ejecutó el `.3dsx` en Azahar/Citra ni en una consola. No se detectó ejecutable Azahar/Citra en PATH.

## Pruebas reproducibles

Con MSYS2/MinGW instalado para host:

```sh
cd nt-recreated-public/nt3ds
make test
make test-sanitize
```

Con devkitPro y Python configurados, desde la raíz del workspace:

```sh
make clean
make all PYTHON="C:/Users/doove/AppData/Local/Python/pythoncore-3.14-64/python.exe"
```

Azahar/Citra: abrir/importar `nt3ds_runtime.3dsx` desde el launcher homebrew del emulador (o copiarlo a la SD virtual y lanzarlo desde Homebrew Launcher). Consola Old 3DS: copiar `nt3ds_runtime.3dsx` a la SD, iniciar Homebrew Launcher con un entorno compatible y seleccionar el `.3dsx`. No se verificó ninguno de estos procedimientos en ejecución. Controles: L/R área; arriba/abajo subárea; X cambia la semilla de prueba; Circle Pad/cruceta mueve; A sale.

## Faltantes y activos

`ASSET_AUDIT.md` clasifica los 74 frames no extraídos y 4 audios; ninguno bloquea la slice. Los 16 atlas convertidos y los PNG fuente permanecen en rutas ignoradas, fuera de Git. Los datos proceduralmente derivados no contienen valores inferidos; reglas no estáticas siguen marcadas como no implementadas/TODO(source).

## Cobertura honesta

El alcance portado es **parcial/adaptado**, no paridad GML: se visualiza un nivel de prueba generado y existen candidatos por celda, no la colocación efectiva de la población del juego. La cobertura de juego restante continúa `pendiente` en `PORT_COVERAGE.md`. No se implementaron armas, enemigos reales, mutaciones, jefes ni menús.

## Siguiente hito propuesto

1. Instalar/usar compilador host y ejecutar/fijar todos los tests; guardar la salida real.
2. Comparar trazas GML y C (por frame: maker, posición, giro, RNG, número de Floor) con fixtures de semillas para cerrar paridad del algoritmo.
3. Traducir de forma fuente-dirigida `scrPopProps`, `scrPopChests`, `scrPopEnemies` y el armado de Portal, sin anticipar gameplay de armas/enemigos.
4. Ejecutar la slice en emulador y Old 3DS, medir frame-time y memoria al recorrer áreas.

## Propuesta de estructura Git (no aplicada)

Mantener el port como repositorio principal: `source/`, `nt3ds/`, `gfx/` (sólo archivos de configuración versionables), informes y herramientas. Añadir `nt-recreated-public` como submódulo de lectura para conservar atribución/licencia y fuentes consultables; alternativamente ignorar esa carpeta y documentar su URL/commit de origen. No versionar `sprites/`, `sounds/`, `gfx/nt3ds_area_sprites/`, atlas `.t3s` generados, `romfs_build/`, `build/`, ELF/3DSX/SMDH ni ROMs. Las reglas `.gitignore` existentes cubren los directorios de assets y outputs locales.
