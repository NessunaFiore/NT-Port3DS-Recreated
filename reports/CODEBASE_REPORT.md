# Diagnóstico de bases de código NT 3DS

## Estado de las dos bases

- **Beta C++ preservada:** movida íntegra a `legacy/`. Incluye `source/`, `include/`, `build/`, `gfx/`, `romfs_build/`, ejecutables antiguos y README. Es una implementación exploratoria con lógica/render/assets previos; no se considera fuente de paridad ni ejecutable principal.
- **Runtime C99 portable:** `nt-recreated-public/nt3ds/` contiene `nt_entity`, `nt_pool` (pool, ring, spawn queue), RNG, culling y generación determinista de grilla. Su código de gameplay es todavía scaffolding; los valores de área demo están marcados `TODO(source)`.
- **Slice de plataforma actual:** `source/platform/main.c` es el punto de entrada libctru/citro2d. Las carpetas `source/entities`, `source/game`, `source/systems` y `source/world` quedan como destinos de integración C99 y forman parte de la lista de fuentes aunque actualmente estén vacías.

## Reutilizable de la beta

Se puede rescatar selectivamente el conocimiento y los patrones de la beta: reglas de Makefile devkitPro, orden de inicialización libctru/citro2d/citro3d, pipeline tex3ds/RomFS, utilidades de atlas/manifiestos y prototipos de render/controles. Antes de portar cualquier lógica debe contrastarse con el GML; el hito no importa gameplay C++ ni datos no verificados. Los binarios y fuentes siguen en `legacy/` y no se enlazan.

## Makefiles y ejecutables

- **Makefile de raíz:** produce un único `nt3ds_runtime.3dsx` (y ELF/SMDH intermedios). Recorre todos los `.c/.cpp/.s` directos de `source/entities`, `source/game`, `source/platform`, `source/systems`, `source/world` y además `nt-recreated-public/nt3ds/source`. En el hito no hay fuente C++ en esas carpetas. Enlaza libctru, citro2d, citro3d y math; copia atlas `.t3x` a `romfs_build/gfx` para acceso en ejecución. `PYTHON` es configurable para el pipeline `tools/prepare_assets.py`.
- **`nt-recreated-public/nt3ds/Makefile`:** ejecuta únicamente pruebas portables en PC mediante `tools/run_host_tests.sh`; no genera `.3dsx`.
- **Makefile legado:** ya no participa en el build raíz; la beta se guarda como referencia bajo `legacy/`.

## Estructura final propuesta

```text
nt-recreated-public/nt3ds/include + source/   # núcleo C99 portable y tablas/datos
source/entities/ source/game/ source/systems/ source/world/ # módulos C99 compartidos
source/platform/                              # entrada y adaptadores libctru/citro2d/ndsp
nt3ds/tools/                                   # extracción, conversión y pruebas host
legacy/                                        # beta C++ sin enlazar, referencia temporal
```

La capa portable no incluye cabeceras de 3DS. `source/platform/` consume sus APIs y dibuja/lee entrada; los assets convertidos quedan locales e ignorados por Git.
