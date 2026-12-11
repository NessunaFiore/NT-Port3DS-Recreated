# Portal y transición: contraste con GML

Fuente revisada: `nt-recreated-public` (`rewrite`). Líneas 1-based.

## Aparición y posición

- `objects/enemy/Destroy_0.gml:9-27` crea `CorpseActive` en `x,y`, le asigna sprite muerto y movimiento heredado; `objects/CorpseActive/Step_0.gml:4-14` lo convierte a `Corpse` cuando la velocidad llega a cero.
- `objects/Corpse/Create_0.gml:1-6` inicializa `forceportal=false`, fricción `0.4`, `image_speed=0.4` y `depth=1`.
- `objects/Corpse/Other_7.gml:1-17` congela el sprite en `image_number-1`, pone `image_speed=0`; si no hay enemigos, cancela alarmas de los otros cadáveres y programa `alarm[0]=30` en este cadáver. Si no está sobre `Floor`, lo mueve al centro del Floor más cercano y sincroniza `xprevious/yprevious`.
- `objects/Corpse/Alarm_0.gml:1-29` no crea portal si ya existe uno, hay `GenCont`, siguen enemigos (salvo `forceportal`), la sala es crib, existen blockers (RadMaggotChest/CrownGuardian/VaultStatue/CrownPickup/TutCont/BecomeScrapBoss/SitDown), no hay Player, o es el último subárea de Palace/HQ. En campfire crea Nothing2Appear bajo condiciones adicionales (`:10-14`); en otras áreas corrige el cadáver al Floor cercano (`:16-21`) y crea Portal en la posición actual de ese cadáver (`:23-29`).
- Consecuencia: no es un portal en la salida procedural ni en una posición fija. El ancla es el cadáver que terminó animación después de vaciarse la población y cuyo `alarm[0]` vence 30 ticks después. Si no hay ese cadáver o un blocker permanece, el portal no aparece.

## Animación, atracción y entrada

- `objects/Portal/Create_0.gml:1-24`: `type=1`, `image_speed=0.4`, `endgame=100`; reproduce sonido, limpia proyectiles hostiles, crea PortalClear/PortalShock y cuatro FX PortalL. En HQ el caller puede cambiar el tipo a 2 (`Corpse/Alarm_0.gml:23-28`).
- `objects/Portal/Create_0.gml:26-56`: función de atracción, distancia límite 96, comprueba línea sin Wall; usa velocidad 2 fuera de la mitad del rango y 5 dentro, con movimiento por ejes libre de colisión. Para Player en la mitad interior rota/activa hurt; WepPickup usa `mp_potential_step_object`.
- `objects/Portal/Step_0.gml:9-20`: atrae Player y WepPickup cuando la animación está en idle. `:23-48`: al consumirse el contador cambia al sprite de desaparición y oculta Player; si Player ya no existe fuerza esa ruta.
- `objects/Portal/Collision_Player.gml:1-34`: respeta `lockstep_stop` y `close`, pone al Player detrás, `mask_index=mskNone`, `nexthurt=current_frame+30`; cierra el portal, pone `alarm[1]=90`, reproduce cierre y `endgame=30`.
- `objects/Portal/Other_7.gml:1-33`: Animation End de spawn crea shock/reproduce loop y cambia a idle; Animation End de desaparición restaura recarga/disparo, ejecuta Alarm 1 salvo que el nivel haya acabado y destruye Portal.
- `objects/Portal/Alarm_1.gml:1-20`: con tutorial reinicia el juego; de otro modo detiene loop, marca nivel terminado, activa instancias y hace `room_restart()`.
- Limpieza/colisión adicional: `objects/Portal/Collision_Wall.gml:1-4` llama `scrWallDestroy`; `Other_5.gml:1` y `CleanUp_0.gml:1` detienen el loop de audio.

## Avance de mundo

- `objects/GameCont/Other_5.gml:90-141`: si termina subárea avanza a la siguiente área; después de Palace incrementa loops y vuelve a Campfire; registra área/subárea/loops en waypoints. La lógica completa también contempla rutas secretas y condiciones previas (`:54-88`).
- Build actual: `source/platform/main.c` implementa la ruta normal por los IDs de área visibles, subáreas, pantalla de carga y vuelta Palace→Campfire. Rutas secretas, tutorial, HQ y condiciones de blockers se dejan explícitamente `TODO(source)`/fuera del alcance vigente.

## Equivalencia en C99 y límites

- El núcleo crea la candidatura de portal únicamente cuando termina la animación del último cadáver con contador lógico de enemigos en cero; lleva una espera de 30 ticks y actualiza la posición candidata mientras el cadáver rueda. No usa `NtLevel.exit_x/y` como ubicación del portal. Si no existe cadáver candidato, no hay portal.
- Cadáveres usan `NtRing`; animación y fricción se actualizan en ticks lógicos. Colisión de cadáver contra el tile grid usa una aproximación (la máscara GML concreta y `move_bounce_solid(false)` no están implementadas exactamente): **adaptado**.
- El ancla del portal, espera de 30, spawn animation, atracción 96/2/5, ocultación de Player al tick 30 y transición a 90 ticks están representados. RNG de GM, sonidos, FX/luz/oscuridad, clases de portal alternas, blockers y `room_restart` real quedan fuera/adaptados.
- El selector de idioma UI y el resumen de muerte son interfaz propia del port, no texto traducido del juego.

## Hito 4C: revisión del portal para checkpoint A-C

- `sprPortalSpawn.yy`: bbox 0..31, 32×32, origin 4 (center), 3 frames; `sprPortal.yy` 5 frames; `sprPortalDisappear.yy` 10 frames. `Portal/Create_0.gml:2` image_speed=.4, por ello spawn=8 ticks, idle en loop, desaparición=25 ticks.
- No hay sprite especial de absorción: `Portal/Create_0.gml:39-45` atrae, gira el Player 30°/Step en la mitad interior y selecciona `spr_hurt`, frame 1. Portado con Hurt Fish y rotación.
- `Portal/Collision_Wall.gml:4` llama `scrWallDestroy`; `scripts/scrWallDestroy/scrWallDestroy.gml:3-13` destruye Wall y crea FloorExplo repetidamente. Sprite portal es 32x32. `Corpse/Alarm_0.gml:16-21` corrige portal sobre Floor, así que lo normal no destruye pared. El port prueba aparte un solapamiento sintético.
- Corregido el orden que daba el usuario: Fish termina absorción/ocultación, portal anima desaparición, luego empieza transición. Portal se dibuja al final de las entidades.

### Corrección temporal Hito 4C

`Portal/Collision_Player.gml:33` fija `endgame=30`, pero `Portal/Step_0.gml:23-26` resta timescale y oculta al Player solo si `endgame < 0`; con tick entero 1, la condición se cumple al paso 31. Además, Step sigue llamando atracción cuando el portal sigue idle hasta ocultar Player. La slice ahora mantiene acercamiento a 5 px/tick y giro durante esos 31 pasos, oculta al jugador al llegar a <0 y ejecuta después 25 pasos de `sprPortalDisappear` (10 frames a velocidad .4). Test host y ARM build se volvieron a ejecutar tras esta corrección.
