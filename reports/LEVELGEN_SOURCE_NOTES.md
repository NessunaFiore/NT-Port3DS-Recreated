# Investigación de generación de niveles en GML

Revisión de fuentes de `nt-recreated-public` para Hito 2. Las líneas citadas son 1-based. No se han inferido cifras ausentes; los valores de campaña que se consumen por código se extraen mediante `tools/generate_area_data.py`.

## Flujo principal

1. `objects/GameCont/Create_0.gml:77` inicializa RNG si no es una continuación. La inicialización vive en `scripts/scrRngStatesInit/scrRngStatesInit.gml:1-60`.
2. Al crear el controlador de nivel, `objects/GenCont/Create_0.gml:1-18` fija el PRNG GML a `global.rng_state[RNGStates.Generation]`, coloca al jugador en `(10016,10016)`, define color de fondo y obtiene `goal = scrAreaGetGenerationGoal()`.
3. `objects/GenCont/Create_0.gml:32-45` configura safespawn/tutorial y crea `FloorMaker` en `(10000,10000)`, copiándole `goal`. En campfire coloca primero un rectángulo de suelo con `xx=-2..2`, `yy=-1..1` y crea siete makers (líneas 20-29).
4. `objects/FloorMaker/Create_0.gml:1-24,98` inicializa dirección (`rng_choose(0,0,90,180,270)`), `styleb`, goal y suelo inicial. Hay rutas especiales de HQ último subárea y tutorial/menu; no son la generación normal.
5. En cada Step, `objects/FloorMaker/Step_0.gml:69-87`: si `instance_number(Floor) > goal`, el maker puede añadir suelo final (si está a más de 48 px del origen), RadChest cuando no es MenuGen, y se destruye; si no, llama `scrMakeFloor()` y programa alarmas de GenCont.
6. `scripts/scrMakeFloor/scrMakeFloor.gml:1-459` mueve primero el maker 32 px en su dirección, aplica un patrón por área, escoge giro ponderado por área, añade patrones laterales/cofres en condiciones específicas y puede crear/destruir makers. Las instancias de Floor se crean sin deduplicación en esta función; `objects/Floor/Create_0.gml:1-4` destruye su propia instancia cuando ya hay Floor en la misma posición.
7. Al finalizar generación, `objects/GenCont/Alarm_0.gml:1-56` genera paredes para cada Floor usando `mcr_floor_make_walls`, ejecuta `scrPopulate()` salvo arenas finales de Palace/HQ, y crea las capas Top. La macro de paredes está definida en `scripts/macros_general/macros_general.gml:49-62`; crea Wall en offsets que no contienen Floor.
8. `scripts/scrPopulate/scrPopulate.gml:1-35` asigna área a cada Floor y elige celdas elegibles para spawns: distancia mayor a 120 px del spawn, sin `prop`/`chestprop`, y condición `random(10 + difficulty) < difficulty`. También puede añadir Detail con `random(6)<1`. El mismo script invoca población de props y cofres en las líneas posteriores.
9. Props y cofres: `scripts/scrPopProps/scrPopProps.gml:1-...` evalúa Floors y el área para colocar objetos de decoración/celdas de muro; `scripts/scrPopChests/scrPopChests.gml:1-...` selecciona cofres por área, subárea, estado de loop y otras reglas. Los cofres también se originan directamente en `scrMakeFloor` (líneas 304-307, 311-458).
10. Enemigos: `scripts/scrPopEnemies/scrPopEnemies.gml:1-...` usa `RNGStates.Enemies`, loops, subárea y boss/final para elegir el tipo y la celda; la selección inicial de Floor es `scrPopulate.gml:16-24`.
11. La macro `mcr_floor_create_tops` (`scripts/macros_general/macros_general.gml:64-73`) añade ocho Top vecinos por Floor. `objects/Wall/Create_0.gml:1-34` elige sprites Wall por área y ajusta variación visual; `objects/Floor/Create_0.gml:22-43` elige el sprite `sprFloor<area>` o variante B.
12. Al terminar nivel, `objects/GenCont/Destroy_0.gml:16-17,67-69` restablece aleatoriedad visual y crea `PortalClear` sobre el jugador en el origen. Las salidas transicionales y objetos Portal también dependen de colisiones/eventos de jugador; este marcador no equivale a toda la lógica de cambio de área.

Las salas bajo `rooms/` no son la fuente de la huella procedural de Floors: el flujo común nace en `GenCont`/`FloorMaker`; la selección/entrada de salas coordina el estado de run pero no aporta otra matriz procedural al algoritmo descrito. No se encontró una tabla de límites min/max de suelo; `generation_goal` es el umbral del Step (`count(Floor) > goal`), con overshoot dependiente de patrones/makers. Por eso cualquier test sólo puede cotejar el umbral y las excepciones de layouts fijos, no afirmar un rango cerrado que el código fuente no define.

## Pseudocódigo fiel al orden observable

```text
GenCont.Create:
  random_set_seed(generation_rng_state)
  player := (10016,10016)
  goal := scrAreaGetGenerationGoal(area, subarea)
  si campfire: colocar Floors en xx=-2..2, yy=-1..1; crear siete FloorMaker
  si tutorial: goal := 5
  crear FloorMaker en (10000,10000), copiar goal

FloorMaker.Create:
  direction := rng_choose(0,0,90,180,270)
  styleb := !rng_float(6 - (area == 104 * 4))
  si área 100: styleb := 0
  si arena final Palace/HQ u otras condiciones especiales: ejecutar layout especial
  crear Floor inicial en posición del maker

FloorMaker.Step (cada maker, cada frame):
  si lockstep_stop: salir
  si arena final Palace: crear layout fijo especial, terminar maker
  si count(Floor) > goal:
    si distance(maker, (10016,10016)) > 48: crear Floor; si no MenuGen crear RadChest
    destruir maker
  si no:
    scrMakeFloor()
    reprogramar GenCont alarms 0 y 2

scrMakeFloor:
  (x,y) += lengthdir(32,direction)
  switch(area): crear exactamente el patrón de Floors descrito por la rama GML;
      las ramas incluyen áreas 1,3,5,7,100,103,107,106,101,104,105 y default.
  switch(area): escoger trn con la lista ponderada literal de rng_choose del GML
  direction := (direction + trn) % 360
  si giro/área cumple condiciones: ampliar patrón de Floors y posibles cofres
  switch(area): probabilísticamente destruir maker, colocar AmmoChest/Floor,
      y/o crear otro FloorMaker; en 106 hay también regla de ratio Floor/Maker.
  si area en {101,105}: ejecutar regla adicional de destrucción/ramificación

GenCont.Alarm[0]:
  por cada Floor ejecutar macro mcr_floor_make_walls
  si no arena final Palace/HQ: scrPopulate()
  por cada Floor ejecutar mcr_floor_create_tops
```

Las ramas de patrón y pesos de giro no se han reducido a una tabla textual duplicada: su fuente normativa y líneas son `scripts/scrMakeFloor/scrMakeFloor.gml:12-240` (huellas de suelo), `243-307` (giros, expansiones y WeaponChest) y `309-458` (finalización/ramificación). Algunas ramas usan `instance_number(Floor)` o `instance_number(FloorMaker)`, por lo que el resultado no se expresa mediante un simple “goal exacto”.

## Valores copiados y generación de tabla

- Identificadores de áreas: `scripts/macros_general/macros_general.gml:538-553` (`campfire=0` hasta `crib=107`).
- Máximo de subáreas normal: `scripts/scrArea/scrArea.gml:36-55`; Desert, Scrapyards, City, Palace y HQ tienen 3; el resto 1. En Custom Mode es dinámico (`scrCustomParam`) y queda fuera de esta tabla estática; requiere resolver configuración personalizada.
- Objetivo de suelo: `scripts/scrArea/scrArea.gml:125-137`. Condiciones explícitas: Vault 40, Campfire 60, Crib 20, Pizza Sewers 70, Palace 130 salvo última subárea 420, Mansion/Oasis 130, HQ última subárea 48; fallback 110.
- `nt3ds/tools/generate_area_data.py` lee esos macros/funciones y emite `nt3ds/source/nt_area_params.c` y `nt3ds/include/nt_area_params.h`; no mantiene una segunda copia manual. Las 26 filas resultan de 16 áreas y subáreas normales declaradas por GML.
- Objetivos no son cotas exactas del suelo final: `FloorMaker.Step_0.gml:69` usa `>` (no `>=`), hay múltiples makers por frame, patrones que insertan varios Floors, duplicate Floor que se elimina en el Create de Floor y layouts especiales. Para una prueba de rango, `goal` es el umbral fuente y el límite superior de overshoot debe derivarse del paso/orden de makers; no hay un rango cerrado explícito en GML.

## RNG y semillas

- RNG enum y parámetros: `scripts/scrRngStatesInit/scrRngStatesInit.gml:1-15` (`m=2147483647`, `a=1103515245`, `c=12345`, Generation=0), `rng_next_int.gml:3-6` y `rng_next_float.gml:3-4`.
- Derivación por nivel: `scripts/scrRngStatesReset/scrRngStatesReset.gml:1-18`: `(global.seed + area*80687 + subarea*56041 + loops*90023) % 0x7fffffff`, excepto Vault usa `global.seed`; estados siguientes usan `+79379*i`; HQ Generation usa `subarea+24`.
- Reproducir el estado personalizado de generación es viable con aritmética de 64 bits (el producto máximo de dos valores bajo `m` cabe en signed 64-bit). Reproducir bit a bit toda la secuencia del GameMaker requiere igualar orden síncrono de Create/Step y streams nativos de `random()/choose()` usados por `Floor.Create`, además de ramas especiales. No se afirma identidad hasta ejecutar una comparación contra el runtime original.
- Seed de run/custom/daily/weekly: `scripts/scrRngStatesInit/scrRngStatesInit.gml:17-57`; daily usa `UberCont.daily_seed`, weekly obtiene `weekly_data["seed"]`, custom/file/consola siguen rutas distintas. El hito no implementa lectura de esos servicios/archivos: selector de semilla será una semilla de prueba de la slice.

## Lo que el repositorio no define como constante simple

- El límite final exacto de tiles depende del número y orden de `FloorMaker`, de instancias duplicadas que se destruyen al ejecutar `Floor.Create`, y del paso de frames; `goal` no es el recuento final (`FloorMaker/Step_0.gml:69-87`, `Floor/Create_0.gml:1-4`).
- La colocación de props/cofres/enemigos depende de varias funciones, RNG states y contadores, no de una tabla única de coordenadas. El mapa C expone candidatos por tile y conserva únicamente colocaciones explícitas de FloorMaker; no sintetiza el sistema completo de población.
- El “portal de salida” es una secuencia de Portal/PortalClear/cinemática y destrucción/alarms; en esta etapa se visualiza el marcador creado al acabar generación. No se implementa el cambio de rooms.
- No se halló una función que dé un rectángulo de mapa o tamaño fijo: GML expande desde coordenadas alrededor de `(10000,10000)` hasta que los makers superan su goal.

## Palace última subárea: 420 no es una meta de terminación

`scripts/scrArea/scrArea.gml:131` devuelve 420 para Palace última subárea, pero el branch especial de `objects/FloorMaker/Step_0.gml:4-66` no consulta `goal`: crea 48 filas × 8 columnas y omite 8 celdas de borde, para 376 posiciones del rectángulo. Después crea cuatro `BigGeneratorInactive` (`:33-47`) y el loop `:51-60` intenta 6 Floors por generador usando `bbox_top`, `x div 32` y la máscara/origen de `sprites/sprBigGeneratorInactive/sprBigGeneratorInactive.yy`. `objects/Floor/Create_0.gml:1-4` destruye duplicados. La traducción C añade esas huellas; la expectativa de 394 únicos se obtiene del rectángulo más generadores menos las seis superposiciones de la columna `x=-4`. Este conteo se deriva estáticamente de GML y metadata; está pendiente de test host y comparación con la captura Old 3DS, no es un resultado de ejecución del GML.
