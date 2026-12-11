# Hito: runtime C99 y slice de depuración

## Resultado

Se sustituyó el target raíz por `nt3ds_runtime.3dsx`; la beta anterior se conservó en `legacy/`. El runtime enlaza el núcleo C99 portable y el entrypoint `source/platform/main.c`. La slice dibuja mapa generado, jugador, enemigos genéricos limitados por pool, decoración reciclable y cola diferida; permite moverse con circle pad/cruceta, regenerar con X y retirar un enemigo de prueba con A. Incluye HUD inferior y etiqueta `runtime C99`. Los enemigos y parámetros de mapa son demostrativos, no datos del juego (`TODO(source)`).

El pipeline produce atlas `nt3ds_vertical.t3x` y header de coordenadas, y usa placeholders/silencio para entradas ausentes. Los assets y conversiones locales no deben entrar en Git.

## Validación real en esta máquina

- `python -m py_compile tools/prepare_assets.py`: **correcto** con `C:\Users\doove\AppData\Local\Python\pythoncore-3.14-64\python.exe`.
- `make -C nt-recreated-public/nt3ds test`: comando **ejecutado**, runner detectó que no hay `gcc`, `clang` ni `cc`, imprimió instrucciones y terminó sin error. **No se ejecutó ningún test C en host.**
- Build raíz de devkitPro con `make PYTHON=...`: **terminó con código 0**; `nt3ds_runtime.3dsx`, ELF y SMDH fueron generados. Incluyó `main.c`, `nt_entity.c`, `nt_levelgen.c` y `nt_pool.c` y el atlas vertical `.t3x` en RomFS.
- `source/platform/main.c` también compiló como objeto ARM con `-Wall -Wextra -Werror`.
- El atlas vertical se generó con sus coordenadas para 4 sprites.
- No se ejecutó ningún test C en host y no se probó el `.3dsx` en Azahar/Citra ni en hardware.
- El inventario previo de assets locales informa 74 frames de sprite y 4 archivos de sonido ausentes; los nombres están en `ASSET_AUDIT.md` (sonidos: `sndYVUltraB`, `sndYVUltraA`, `sndYVCuzCoop3`, `sndYVCuzCoop2`). La conversión del hito sólo requiere sprites usados en la slice.

## Comandos reproducibles

Pruebas host desde MSYS2:

```sh
cd /c/Users/doove/OneDrive/Documentos/NT_3DS/nt-recreated-public/nt3ds
make test
```

Instalar GCC en MSYS2 UCRT si no está disponible: `pacman -S mingw-w64-ucrt-x86_64-gcc`, abrir el shell UCRT64 y volver a ejecutar `make test`.

Build 3DS desde PowerShell (PATH ya incluye las herramientas devkitPro):

```powershell
$env:PATH = 'C:\devkitPro\devkitARM\bin;C:\devkitPro\tools\bin;C:\devkitPro\msys2\usr\bin;' + $env:PATH
& 'C:\devkitPro\msys2\usr\bin\make.exe' PYTHON='C:/Users/doove/AppData/Local/Python/pythoncore-3.14-64/python.exe'
```

En Azahar/Citra: abrir `nt3ds_runtime.3dsx` con la opción de cargar homebrew `.3dsx`. En hardware, copiar el `.3dsx` a la SD y abrirlo desde el Homebrew Launcher. Controles: circle pad/cruceta mover, X regenerar, A retirar enemigo demo, START salir.

## No probado / siguiente

- Falta ejecutar host tests con compilador y probar la app en emulador o Old 3DS.
- Verificar/corregir los cuatro faltantes de sonido del informe de assets y completar conversión de formatos en el pipeline.
- Mantener generador con `TODO(source)` hasta contrastar FloorMaker y configuración real del GML; después extender slice solo con valores observados del repo.
- Añadir tests host aislados adicionales de culling/RNG/ring/cola si no quedan cubiertos por `test_pool.c` y validar todos bajo ASan/UBSan.
- No se implementó gameplay en este hito.
