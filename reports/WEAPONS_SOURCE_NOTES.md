# Hito 3 â€” notas de fuente GML: jugador, armas y proyectiles

Las lÃ­neas citadas son 1-based, del checkout `nt-recreated-public` en la rama `rewrite`. Los valores usados por la slice deben generarse desde estos ficheros; no normalizar ni redondear valores fuente sin dejar constancia.

## Personaje base y selecciÃ³n de starter

- `objects/Player/Create_0.gml:1-18,94-131`: Create inicializa `race = Race.Fish`, `hp/max_hp = 8`, `maxspeed = 4`, `accuracy = 1`, Ã¡ngulo inicial 0, `team_player`, arma inicial temporal `wep_none`; fricciÃ³n inicial 0.45. Llama `scrPlayerAmmoInit()`.
- `scripts/scrPlayerCreate/scrPlayerCreate.gml:5-27,36-46`: crea Player en `(10016,10016)`, aplica race, establece `max_hp=8`, `maxspeed=4`, `accuracy=1` y `hp=max_hp`.
- `scripts/PlayerInstance/PlayerInstance.gml:25-36`: `reset_loadout` asigna `cwep = wep_revolver`, `bwep = wep_none`.
- `scripts/scrRaces/scrRaces.gml:224-246`: `scrRaceGetStarterWeapon(Race.Fish)` devuelve `wep_revolver`. Fish no tiene overrides de hp/speed/accuracy en los casos especiales de `scrPlayerCreate` (lÃ­neas 78-120); quedan los valores comunes.
- PlayerInstance da al arma primaria municiÃ³n `scrAmmoGetPickupAmount(type) * 3` (`scripts/PlayerInstance/PlayerInstance.gml:299-306`); para arma secundaria tambiÃ©n en `:310-315`. `scrAmmoInit.gml:103-128` fija los pickup amounts base Bullets=32/Shells=8 y suma 8/2 por cada Fish activo; topes base Bullets=255/Shells=55 en `:111-116`. Para una sola Fish, pistol start es el valor derivado del pickup amount de Bullets multiplicado por el factor de loadout de GML. El hito 3 lee esos operandos del repo; no codifica una cifra manual.
- En la slice, Y es un **selector de prueba**, no el swap GML: al cambiar arma vacÃ­a simula un arma primaria de loadout y asigna pickup amount Ã— factor de inicio de GML, limitado al capacity GML. Esto permite probar tipos de proyectil; no representa el loadout inicial real Fish salvo Revolver. Se marca como adaptaciÃ³n de test en cobertura.

## Armas incluidas en la slice

La selecciÃ³n acotada es: Revolver (starter explÃ­cito de Fish), Machinegun y Shotgun (las dos armas de fuego bÃ¡sicas con `wep_area=0`; campos fuente en `scripts/scrWeapons/scrWeapons.gml:79-94`). Sirven para probar los dos proyectiles de bala y auto-fire, sin incluir armas de otras Ã¡reas ni sistemas especiales.

La tabla maestra estÃ¡ en `scripts/scrWeapons/scrWeapons.gml`. Sus campos documentados en lÃ­neas 10-24 incluyen nombre, tipo de municiÃ³n, auto-fire, coste, Ã¡rea de drop, sprite, rads, carga (`wep_load`), sonido de swap, melee y aim-assist. Defaults de arrays en lÃ­neas 27-40. Macro IDs en `scripts/macros_general/macros_general.gml:361-365`.

| Arma | ID / tipo / coste / auto / carga / Ã¡rea / sprite | Disparo (scrFire) | DaÃ±o del objeto |
|---|---|---|---|
| Revolver | ID 1; Bullets (1); coste 1; no-auto; carga 6; Ã¡rea -1; `sprRevolver`. `scrWeapons.gml:50-57`, ID `macros_general.gml:361` | `Bullet1`, speed 16, spread 4, `sndPistol`, casquillo Shell: `scripts/scrFire/scrFire.gml:77-86` | Bullet1: damage 3, knockback 7 (`objects/Bullet1/Create_0.gml:1-5`) |
| Machinegun | ID 4; Bullets (1); coste 1; auto; carga 5; Ã¡rea 0; `sprMachinegun`. `scrWeapons.gml:79-86`, ID `macros_general.gml:364` | `Bullet1`, speed 16, spread 6, `sndMachinegun`, casquillo: `scrFire.gml:113-120` | Bullet1: damage 3, knockback 7 (`Bullet1/Create_0.gml:1-5`) |
| Shotgun | ID 5; Shells (2); coste 1; no-auto; carga 17; Ã¡rea 0; `sprShotgun`. `scrWeapons.gml:88-95`, ID `macros_general.gml:365` | 7 `Bullet2`, cada speed aleatoria 12..18, spread 20, `sndShotgun`: `scrFire.gml:122-153` | Bullet2: damage 2, knockback 2, wallbounce inicial 0, bonus true (`objects/Bullet2/Create_0.gml:1-15`) |

La generaciÃ³n de `data/nt_weapon_data.c` registra macro ID, nombres/costes/tipo/auto/carga/Ã¡rea/sprite desde la tabla `scrWeapons`, profile projectile/speed/spread/sound desde `scrFire`, y daÃ±o/knockback desde Create de cada proyectil. Sound IDs se guardan como nombres fuente; reproducciÃ³n no estÃ¡ implementada en la actual capa de audio C99 (`TODO(source/runtime)`), asÃ­ que no se emite sonido.

El nÃºmero `wep_load` es el contador de recarga/cadencia expresado en frames de juego, no una tasa por segundo: `scripts/scrFire/scrFire.gml:4-8` asigna `reload = scr_weapon_get_load(_wep)` y bloquea `can_shoot`; `objects/Player/Step_0.gml:468-523` consume reload y vuelve a habilitar disparo. No convertir a milisegundos sin respetar el `timescale` de GML.

## Disparo, auto-fire y cambio

- `scripts/scrPlayerFiring/scrPlayerFiring.gml:1-49`: valida arma, consulta municiÃ³n/rads; el click no-auto se limita por `reload` y el tipo, avisa si falta municiÃ³n; permite `hold_fire` si `wep_auto[wep]` o Steroids; llama `scrFire` al estar `can_shoot`.
- `scripts/scrFire/scrFire.gml:1-74`: carga (`wep_load`), desactiva `can_shoot`, consulta accuracy/efectos; consume `wep_cost` del tipo de municiÃ³n y rads cuando corresponde. Los `switch` de lÃ­neas 75-... seleccionan sonido, FX, offsets, proyectil, velocidad, spread y `scr_weapon_post`.
- `objects/Player/Step_0.gml:20-34`: cambio por `KeyCont.press_swap` sÃ³lo si `bwep != 0`, ejecuta `scrSwapWeps`, anima y reproduce swap sound. `scripts/scrSwapWeps/scrSwapWeps.gml:1-...` intercambia primary/secondary y estado de reload.
- Para slice de un arma activa, Y cicla explÃ­citamente el pequeÃ±o conjunto permitido; el control es una adaptaciÃ³n de depuraciÃ³n, no se atribuye al mapeo GML de `press_swap`.
- `scripts/scr_projectile_create/scr_projectile_create.gml:1-40`: crea por `scr_damage_create`, asigna speed/direction numÃ©ricos o rango aleatorio y ajusta `image_angle` si el objeto lo pide. `scr_projectile_spread` usa `orandom(angle) * creator.accuracy` (`:42-48`). El RNG/implementaciÃ³n de `orandom` no garantiza semilla bit a bit idÃ©ntica.
- Shell casing: `scripts/scrBulletShotShellFX/scrBulletShotShellFX.gml:1-14` lo crea con direcciÃ³n `gunangle + right * 100 + orandom(25)` y velocidad aleatoria 2..4; `objects/Shell/Create_0.gml:1-4` fija alarma de vida `90 + random(30)` y friction 0.2. La alarma estÃ¡ en `objects/Shell/Alarm_0.gml:1-2`; el contacto con pared se amortigua en `objects/Shell/Collision_Wall.gml:1-5`. Es decoraciÃ³n y se pone en NtRing; el port deriva fricciÃ³n/velocidad/spread/lifetime desde fuente, pero `right` actualmente queda TODO(source) y no desplaza el Ã¡ngulo lateral al reproducir casquillos.

## Movimiento, aiming, paredes y cÃ¡mara

- `objects/Player/Step_0.gml:95-132`: movimiento normal aÃ±ade aceleraciÃ³n `_movspeed=3` en direcciÃ³n de input mientras la rapidez es menor que `_maxspeed`; lÃ­mite base es `maxspeed`. `:332-336` toma `gunangle = KeyCont.dir_fire[index]`; `:415-432` invoca disparo. GML aplica friction como propiedad de instancia, su timing relativo al movimiento viene del runtime; el core reproduce desaceleraciÃ³n escalar por valor fuente, pendiente de traza comparativa.
- `objects/Player/Create_0.gml:10-11,130`: maxspeed 4, accuracy 1, fricciÃ³n 0.45 en Create. Radio de colisiÃ³n conservador se deriva de `objects/Player/Player.yy:56-58` (sprite mask `mskPlayer`) y `sprites/mskPlayer/mskPlayer.yy` bbox/origin; esos son datos de recurso `.yy`, no constantes GML. El C usa caja conservadora de ese mask; no reutiliza `size=5` (que es otra variable GML para knockback, no hitbox).
- `objects/Player/Collision_Wall.gml:1-16,62-76`: recoloca al jugador dentro de suelo (si existen Floors), usa `move_contact_solid` y comprueba ejes por separado; velocidad de eje se divide por 2 y se anula si todavÃ­a choca. El modo roll/Frog entra en rama separada con `move_bounce_solid(true)` (`:78-88`). Slice implementa sÃ³lo el caso normal Fish con la grilla `NT_TILE_WALL`; la mÃ¡scara/sÃ³lido exacto de GameMaker se aproxima por caja de jugador y se identifica como tal.
- Aim-assist, slowmo, ataques especiales, efectos de cÃ¡mara, recoil y screenshake no forman parte de la slice: `objects/Player/Step_0.gml:336-414` y `scripts/scr_screenshake/scr_screenshake.gml:1-...`. Recoil/tiempos varÃ­an segÃºn arma y scripts; no copiar un valor genÃ©rico.

## Eventos GML de las entidades incluidas

| GML | Eventos / lÃ³gica revisada | Equivalencia C99 |
|---|---|---|
| Player | Create `objects/Player/Create_0.gml`; Step `objects/Player/Step_0.gml`; Collision_Wall `objects/Player/Collision_Wall.gml`; Destroy `objects/Player/Destroy_0.gml` | reservar entidad crÃ­tica (`nt_entity`); init stats/weapon/ammo desde tabla; callback Step acelera, apunta, recarga y resuelve colisiÃ³n por tiles; callback Draw dibuja placeholder; callback Destroy no posee heap que liberar. Alarmas player fuera del subset. |
| Bullet1 | Create `objects/Bullet1/Create_0.gml`; Collision_Wall `objects/Bullet1/Collision_Wall.gml`; Collision_hitme `objects/Bullet1/Collision_hitme.gml`; inherited Create `objects/projectile/Create_0.gml` | NtPool crÃ­tico; create proyectil; Step portable integra velocidad; GML Collision_Wall destruye (`Bullet1/Collision_Wall.gml:1-...`); hitme/enemigo excluido. No hay lifetime por edad definido en este objeto; termina por colisiÃ³n/impacto. |
| Bullet2 | Create `objects/Bullet2/Create_0.gml`; Step `objects/Bullet2/Step_0.gml`; Collision_Wall `objects/Bullet2/Collision_Wall.gml`; Other_7 `objects/Bullet2/Other_7.gml`; inherited Create | NtPool crÃ­tico; pared llama `move_bounce_solid(false)`, speed *=0.8, wallbounce se aÃ±ade/cap 16 y decae por 0.95 (`Collision_Wall.gml:1-24`). Step inicia desapariciÃ³n al bajar de speed 6 (`Step_0.gml:6-10`); Other_7 destruye al fin de animaciÃ³n (`Other_7.gml:1-6`). No hay lifetime numÃ©rico fijo; la salida es por animaciÃ³n. Hito 4A sincroniza los 5 frames de `sprBullet2Disappear.yy:56` con la velocidad 0.4 de Step; prueba host no ejecutada. |
| Slash / Shell / Explosion | Slash Create/Collision_Wall (`objects/Slash/Create_0.gml`, `Collision_Wall.gml`); Shell Create (`objects/Shell/Create_0.gml`); Explosion Create/Alarm/Collision (`objects/Explosion/*`) | Slash y explosiones no salen de las tres armas del subset, por eso no entran al slice. Shell decorativo corresponde a NtRing. No se porta Explosion en este hito. Sus cifras no se usan como si fueran datos de armas elegidas. |

La herencia se confirma en `objects/Bullet1/Bullet1.yy:15-20` y `objects/Bullet2/Bullet2.yy:15-21`; `projectile/Create_0.gml:1-8` establece defaults (incluye `damage=3`, creator/team y Ã¡ngulo). No existe `Step_0.gml` en `objects/projectile` ni `objects/damagesource`; Bullet1 no posee timer de edad. `Explosion`, Slash/otros tipos quedan fuera salvo revisiÃ³n informativa; valores no implementados permanecen `TODO(source)`.

## Fuera de este hito

No se portan armas de energÃ­a/explosivos, armas ultra/golden, usos secundarios, habilidades, mutaciones, daÃ±o a enemigos, efectos de pantalla, ni los demÃ¡s personajes. Fish se toma como base porque `Player.Create` lo asigna por defecto y `scrRaceGetStarterWeapon` devuelve Revolver; no implica portar su activa (`Throne Butt`) ni sus mutaciones. No se encontrÃ³ una regla de velocidad global independiente del `timescale`; la slice asume paso de juego 1 por update y debe contrastarse en ejecuciÃ³n.

## Hito 4A: cierre de ciclo y colisiÃ³n fuente

- Bullet1: `objects/Bullet1/Collision_Wall.gml:1-5` detiene lockstep, genera Dust/sonido y llama `instance_destroy()`. No hay evento Outside Room / Other_7 en `objects/Bullet1/Bullet1.yy`; el port no destruye la bala solo por cruzar el borde lÃ³gico del mapa. Su mÃ¡scara procede de `sprites/mskBullet1/mskBullet1.yy:5-8,78-79`: bbox `[0..15]Ã—[5..10]`, origen `(7,8)`, extents izquierda/derecha/arriba/abajo `7/8/3/2`.
- Bullet2: `objects/Bullet2/Step_0.gml:6-10` conmuta a `spr_fade`, pone `image_index=0` e `image_speed=0.4` al caer por debajo de `speed=6`; `objects/Bullet2/Other_7.gml:1-6` destruye al finalizar el sprite/evento de animaciÃ³n. `sprites/sprBullet2Disappear/sprBullet2Disappear.yy:56,66-67` contiene 5 frames y playback speed 1; no existe duraciÃ³n fija adicional. MÃ¡scara `sprites/mskBullet2/mskBullet2.yy:5-8,76-77`: bbox `[0..15]Ã—[4..11]`, origen `(8,8)`, extents `8/7/4/3`.
- `objects/Bullet2/Collision_Wall.gml:1-24` usa `move_bounce_solid(false)`, escala speed por 0.8, actualiza `wallbounce` con tope 16 y decae por 0.95. El C usa extents generadas desde las mÃ¡scaras y consulta exclusivamente celdas `NT_TILE_WALL`, las mismas que se dibujan como pared. Barre el segmento para no atravesar una pared entre ticks.
- `wep_speed` / reload son unidades del frame lÃ³gico fuente, no unidades por segundo: `options/main/options_main.yy:18` configura 30 pasos de juego/s. El port ejecuta 30 desplazamientos fuente por segundo, con render separado a 30/60 Hz. No se afirma mediciÃ³n en consola para Hito 4A.
- La mÃ¡scara Fish no es circular: `sprites/mskPlayer/mskPlayer.yy:5-8,80-81` especifica bbox `[4..11]Ã—[4..13]` y origen `(8,8)`, es decir 8Ã—10 px; los recursos Fish idle/walk son 24Ã—24 y el step del suelo avanza 32 px (`scripts/scrMakeFloor/scrMakeFloor.gml:2-3`). Hito 4A cambia la colisiÃ³n portable a las extents exactas y el test compara la proporciÃ³n mÃ¡scara/celda contra esos valores fuente.

## Hito 4B-2 etapa B â€” tabla de comportamiento GML vs port

| Proyectil | GML | Port actual | Diferencia / estado |
|---|---|---|---|
| Bullet1 (Revolver/Machinegun) | velocidad, daÃ±o y mÃ¡scara salen de `scrFire.gml` y `Bullet1/Create_0.gml`; `Collision_Wall.gml:1-5` destruye al colisionar con Wall. En `Bullet1.yy` no hay evento Other_7 de salida ni alarma de vida. | Se mueve por tick lÃ³gico, barre el segmento contra celdas `NT_TILE_WALL` y se destruye al tocar pared. | Sin expiraciÃ³n al salir del mapa porque el objeto GML no declara Outside Room. El borde del mapa procedural no equivale necesariamente a la frontera de Room; queda como limitaciÃ³n documentada, no se inventa una destrucciÃ³n. |
| Bullet2 (7 perdigones Shotgun) | Create: `objects/Bullet2/Create_0.gml:1-15` fija fricciÃ³n 0.6, wallbounce 0 (salvo mutaciÃ³n Shotgun Shoulders), daÃ±o 2, fade sprite y alarma; Step: `objects/Bullet2/Step_0.gml:1-10` al speed <6 cambia a fade e `image_speed=0.4`; Wall: `objects/Bullet2/Collision_Wall.gml:1-24` llama `move_bounce_solid(false)`, speed Ã—0.8 + wallbounce, mÃ¡ximo 16, wallbounce Ã—0.95; Other_7 `objects/Bullet2/Other_7.gml:1-6` destruye al acabar animaciÃ³n. Disparo: `scripts/scrFire/scrFire.gml:122-153` (7, speed 12..18, spread 20). | Tabla fuente generada, integraciÃ³n por celdas Wall y fade lÃ³gico de 0.4 frames/tick durante 5 frames; atlas contiene `sprBullet2Disappear`. | La detecciÃ³n/ray march y reflexiÃ³n por ejes aproxima `move_bounce_solid(false)`, especialmente en esquinas. El GML no limita la cantidad de rebotes: como wallbounce es 0 sin mutaciÃ³n, los impactos repetidos siguen aplicando 0.8 de speed. El aspecto de â€œrebota por todos ladosâ€ no es una regla extra del original: debe comprobarse si las celdas muro y la geometrÃ­a dibujada coinciden; valores actuales vienen de tablas `.yy` y nivel. |

`Bullet1/Create_0.gml` asigna daÃ±o 3 y knockback 7; Bullet2 asigna daÃ±o 2 y knockback 2 (`objects/Bullet1/Create_0.gml:1-5`, `objects/Bullet2/Create_0.gml:1-15`). Bullet1 no tiene lifetime por edad; Bullet2 termina por evento de fin del sprite, no por un timer fijo. Para ambos, no se encontrÃ³ `Other_7` de salir del mapa; Bullet2 sÃ­ usa Other_7 para el fin de la animaciÃ³n. Estos comportamientos se expresan en ticks del juego configurado a 30 pasos/s (`options/main/options_main.yy:18`).

## Hito 4B-2, etapa B: comportamiento de proyectiles (contraste actualizado)

| Proyectil | GML y reglas observadas | Runtime C99 / diferencia corregida |
|---|---|---|
| `Bullet1` (Revolver/Machinegun) | `objects/Bullet1/Create_0.gml:1-5`: hereda `projectile`, `spr_fade=sprBulletHit`, knockback 7, daÃ±o 3. `scripts/scrFire/scrFire.gml:77-86,113-120` crea con speed 16. `objects/Bullet1/Collision_Wall.gml:1-7` destruye al chocar con Wall. `objects/Bullet1/Other_7.gml:1-3` congela la animaciÃ³n de impacto en frame 1; no es un evento Outside Room. `objects/projectile/Create_0.gml:1-5` no define vida Ãºtil/Outside Room. | Se destruye al impactar pared (mÃ¡scara `mskBullet1`) y conserva la ausencia de destrucciÃ³n automÃ¡tica al salir de lÃ­mites: una sala/mapa de prueba con borde abierto puede dejarlo vivo, como en la fuente. No atribuir una vida Ãºtil temporal. El runtime no reproduce actualmente `sprBulletHit` al chocar; queda TODO para el callback visual de impacto. |
| `Bullet2` (7 perdigones Shotgun) | `objects/Bullet2/Create_0.gml:1-15`: friction 0.6, wallbounce 0 salvo mutaciÃ³n Shotgun Shoulders (excluida), knockback 2, daÃ±o 2, `bonus=true`, `alarm[2]=2`, fade `sprBullet2Disappear`. `scripts/scrFire/scrFire.gml:122-153` crea siete con speed aleatoria 12..18 y spread 20. `objects/Bullet2/Collision_Wall.gml:1-24`: llama `move_bounce_solid(false)`, multiplica speed por 0.8, aÃ±ade wallbounce con cap 16, agenda alarm2 si wallbounce>0, reduce wallbounce por 0.95. `objects/Bullet2/Step_0.gml:1-10`: al speed<6 cambia al sprite de desapariciÃ³n, image_speed 0.4. `objects/Bullet2/Other_7.gml:1-3`: congela el sprite en image_index 1; no destruye. `Alarm_2.gml:1`: limpia `bonus`; la colisiÃ³n HitMe delega a shell-hit. | El rebote es intencional del GML (`move_bounce_solid(false)`), no se debe sustituir por destrucciÃ³n en pared. El runtime ya modela la pÃ©rdida 20% por colisiÃ³n y `wallbounce`, y esta etapa agrega la fricciÃ³n 0.6/tick derivada de Create. El defecto del port era ignorar esa fricciÃ³n y eliminar el proyectil al terminar la animaciÃ³n: ahora se conserva congelado en frame 1 como GML. Se aÃ±adiÃ³ el atlas de desapariciÃ³n y el draw usa su sprite, no un cÃ­rculo. Impacto contra `enemy` todavÃ­a no reproduce `scr_projectile_generic_shell_hit` en todos sus casos: TODO(source/runtime).
| Salida de mapa | No aparece `Other_0`/Outside Room ni `Destroy` por lÃ­mites en `objects/Bullet1`, `objects/Bullet2` o `objects/projectile`; solo hay las colisiones listadas arriba. La lista de eventos de los objetos confirma que `Other_7` es el cierre de animaciÃ³n, no Outside Room. | No destruir por salir de la cuadrÃ­cula sin evidencia GML. El test `test_outside_level_matches_gml_no_outside_event` verifica explÃ­citamente que Bullet1 sigue vivo fuera de un borde abierto; esto es fuente observada, no un bug corregible con una regla inventada. Mapas de juego delimitados por Walls sÃ­ destruyen Bullet1 en colisiÃ³n. |

El antiguo movimiento del port aplicaba el 80% Ãºnicamente en la colisiÃ³n y omitÃ­a friction 0.6 de Bullet2; por eso los perdigones conservaban demasiada velocidad entre impactos y podÃ­an recorrer/rebotar gran parte de la sala. Las colisiones espaciales usan la cuadrÃ­cula `NT_TILE_WALL` del render; no se inventa una salida por vida Ãºtil. Pruebas host para fricciÃ³n, rebote/fade y borde abierto se aÃ±adieron pero no pudieron ejecutarse en este entorno sin compilador host.

## Hito 4B-2, etapa D: HUD de municiÃ³n

`objects/Player/Draw_0.gml` llama al dibujado de armas/reservas (Ã¡rea de armas y municiÃ³n alrededor de lÃ­neas 150-180) y dibuja iconos por tipo en `scripts/scrDrawPlayerHUD/scrDrawPlayerHUD.gml:210-229`; `scrDrawTypeAmmo` selecciona sprite y fondo por tipo en `:304-333`. El fill del icono depende de `ceil((ammo/capacity) * frames)` (`:212-218`) y el fondo distingue arma principal/secundaria (`:215-224`). Capacidades base y nombres salen de `scripts/scrAmmoInit/scrAmmoInit.gml:16-21,111-116`; el generador exporta la tabla completa.

El pipeline agrega iconos y fondos de Balas, Cartuchos, Pernos, Explosivos y EnergÃ­a a cada atlas, conserva frames y registra placeholders si faltan. El HUD inferior muestra los cinco iconos con cantidad actual/mÃ¡xima y resalta el tipo equipado; nombres ES/EN vienen de la tabla de idioma de esta build. El port no tiene arma secundaria ni tipos adicionales de armas, por tanto esos tipos se muestran en cero; solo Revolver/Machinegun/Shotgun consumen reserva actualmente.

Test asociado: el juego ya comprueba gasto de municiÃ³n tras disparar; ampliÃ© la prueba de labels ES/EN en etapa A. La ejecuciÃ³n host sigue no disponible. Build ARM de etapa D pendiente.

## Hito 4B-3 â€” aclaraciones comprobadas en host (Punto de Prueba 1)

### Bullet2 Animation End / desapariciÃ³n

La lectura completa de `objects/Bullet2/Other_7.gml:1-6` da dos ramas: cuando `sprite_index == spr_fade`, llama `instance_destroy()`; de otro modo detiene la animaciÃ³n del sprite normal y fija `image_index = 1`. `objects/Bullet2/Step_0.gml:6-10` cambia a `spr_fade`, reinicia el Ã­ndice y usa `image_speed = 0.4` al bajar de speed 6. El evento heredado `objects/projectile/Destroy_0.gml:1` invoca `scrBulletHitFX(spr_fade)` solo si el sprite que se destruye no era ya `spr_fade`. Por tanto, el perdigÃ³n debe acabar destruido tras el Animation End del fade; la descripciÃ³n anterior de Hito 4B-2 que generalizaba Other_7 como â€œsolo congelaâ€ era incompleta.

`nt_gameplay.c:update_projectiles` aplica la fricciÃ³n Bullet2 por tick, conmuta a fade bajo speed 6 y libera el slot tras el total de frames derivado de `sprites/sprBullet2Disappear/sprBullet2Disappear.yy` y la velocidad de Step. `tests/test_gameplay.c:test_200_shotgun_pellets_drain_pool_in_all_directions` cubre 203 perdigones en direcciones cardinales. El conteo/tiempo host verifica la implementaciÃ³n del port, no su animaciÃ³n fÃ­sica en consola.

### Retroceso y destello

| Arma | llamada GML | recoil leÃ­do por el generador | estado del port |
|---|---|---:|---|
| Revolver | `scripts/scrFire/scrFire.gml:85` | cuarto argumento de `scr_weapon_post` | recoil del arma aplicado al dibujar; decay por tick lÃ³gico es adaptado desde `objects/Player/Draw_0.gml:109-111,138` |
| Machinegun | `scripts/scrFire/scrFire.gml:120` | cuarto argumento | igual; test host de perfil y decay |
| Shotgun normal | `scripts/scrFire/scrFire.gml:147` | cuarto argumento | igual; parser elige la rama normal, no las ramas Double/Sawed-off anteriores en el switch |

`scripts/scr_screenshake/scr_screenshake.gml:13-25` asigna el argumento a `wkick` para Player; `objects/Player/Draw_0.gml:108-111,132-138` desplaza el arma por `-wkick` y aplica `approach(wkick,0,timescale)`. El port adapta la cadencia de ese decay al tick portable de 30 Hz; a 60 Hz el dibujo no reduce el recoil por cada render extra. No se aÃ±adiÃ³ screenshake/camera shift aquÃ­.

No se encontrÃ³ un muzzle flash temporal para estos disparos. El sprite de arma dibuja `trigger_fingers_shine` como Ã­ndice (`Player/Draw_0.gml:103-111,129-135`); se inicializa en cero (`Player/Create_0.gml:81`) y Step lo decrementa (`Player/Step_0.gml:607-612`). No se infiere que sea un flash de disparo.

### Sprites conectados al pipeline

`tools/prepare_area_assets.py` agrega `sprBulletHit`, `sprBulletShell`, `sprHP` y `sprAmmo` a los atlas de Ã¡rea junto con sus orÃ­genes/frames; en esta extracciÃ³n las cuatro fuentes se encontraron. `source/platform/main.c:408-429,431-473` dibuja Bullet1/Bullet2/fade, casquillo y pickups con atlas. Fallbacks geomÃ©tricos son Ãºnicamente la ruta de sprite ausente/no cargado y se registran por el pipeline; la ejecuciÃ³n final reportÃ³ cero fuentes sustituidas.


### Impacto animado BulletHit (Punto de Prueba 1)

Para cerrar el evento de destrucción: `objects/Bullet1/Destroy_0.gml:1` destruye y crea Dust al tocar pared; el padre `objects/projectile/Destroy_0.gml:1` llama `scrBulletHitFX(spr_fade)` si el sprite no es ya el fade. `scripts/scrBulletHitFX/scrBulletHitFX.gml:3-10` crea `BulletHit`, asigna el sprite, copia `image_angle` y solo copia `image_speed` cuando el emisor tenía velocidad distinta de cero. `objects/BulletHit/Create_0.gml:1-2` selecciona `random_angle` y fija `image_speed=0.4`; `objects/BulletHit/Other_7.gml:1` destruye al Animation End. El sprite contiene 4 frames (`sprites/sprBulletHit/sprBulletHit.yy`, campo `length`).

El generador de datos extrae `image_speed` y `length`; el runtime crea el efecto de impacto en el `NtRing` de decoración al destruir el proyectil por pared/impacto, y citro2d selecciona el frame del atlas por edad. Test host `test_bullet_wall_destroy_spawns_animated_hit_fx` pasó en la suite gameplay. La orientación de frame/impacto y el aspecto visual requieren confirmación Old 3DS.

## Hito 4C-D — perfiles adicionales extraídos (implementación inicial, no cierre de fidelidad)

`tools/generate_weapon_data.js` ahora extrae siete perfiles desde macros, `scrWeapons` y `scrFire`; no hay estadísticas duplicadas a mano. Los perfiles adicionales son:

| Arma | Evidencia GML | Datos del tiro GML | Estado del runtime |
|---|---|---|---|
| Crossbow | `scripts/macros_general/macros_general.gml:366`; `scripts/scrWeapons/scrWeapons.gml` (tabla ID 6); `scripts/scrFire/scrFire.gml:157-166` | Bolt velocidad 24; post/reload en 161; `objects/Bolt/Create_0.gml` contiene daño. | Tabla, disparo debug, arma/proyectil en atlas y dibujo añadidos. Variantes dorada/automática fuera. |
| Grenade Launcher | macro línea 367; tabla de armas generada; `scrFire.gml:167-175` | Grenade velocidad 10, spread 3, cadencia/recoil por `scr_weapon_post` línea 170. `Grenade/Create_0.gml:3-12` daño 15, knockback 10, fricción 0.1, alarma 60. `Grenade/Collision_Wall.gml:14-22` rebota y speed *=0.6. | Perfil/dibujo agregados, pero el runtime actual **aún destruye en la primera pared y carece de fuse/explosión GML**: no marcar fiel. TODO para aplicar bounce, fricción, alarma y Explosion (damage 5: `Explosion/Create_0.gml:3-5`). |
| Shovel | macro línea 373; `scrFire.gml:193-205` | tres Slash (`i=-1..1`), speed 3, `damage=16` y desplazamiento angular `i*60`; recoil/post línea 196. | Tabla, disparo triple y sprite de Slash integrados; el alcance/mascara y efecto del script `scr_projectile_long_arms` siguen pendientes. |
| Plasma Gun | macro línea 394; `scrFire.gml:377-386` | PlasmaBall speed `2 + _is_golden`, spread 4; base no dorada = 2. | Tabla, disparo y sprite/placeholder de PlasmaBall integrados; solo variante base, colisiones pendientes de comparación completa. |

`objects/Grenade/Alarm_0.gml:1`, `Destroy_0.gml:8-11`, `Other_7.gml:1-2`, y colisiones con `hitme` también pertenecen al contrato del proyectil; la etapa D permanece abierta hasta portar y probar esos eventos. El test de tabla/disparo comprueba los siete perfiles y valores positivos, no demuestra la fidelidad completa de cada arma.

### Dibujado enemigo y MeleeBandit

Se revisaron `objects/Bandit/Draw_0.gml:4-5`, `Sniper/Draw_0.gml:16-17` y `MeleeBandit/Draw_0.gml:4-5`: sus armas usan escala local con `yscale=right` (MeleeBandit `yscale=wepflip`) y rotación `gunangle`; no corresponde voltear el eje local X según el coseno. Renderer corregido a escala vertical según facing para evitar el arma cabeza abajo. `MeleeBandit/Create_0.gml:18-21` genera gunangle, `wepangle=choose(-140,140)` y wepflip=1; `Alarm_1.gml:4-20` anticipa/embiste, crea HitWarning y rearma; `Alarm_2.gml:1-11` crea EnemySlash, cambia temporalmente wepangle. El generador de enemigos exporta el rango inicial del arma y el runtime ahora voltea el ángulo durante el wind-up y lo restaura al producir el slash. `EnemySlash.yy` usa `sprSlash` (padre Slash); el callback ahora dibuja el sprite del atlas en vez de una línea. Regresión host comprueba rango inicial, flip/restauración y que el ataque produzca entidad hostil; la apariencia/temporización real aún requiere consola.

## Fallos fuente revisados

- GoldScorpion: `objects/GoldScorpion/Destroy_0.gml:6-21` genera cinco AcidStreak y 60 EnemyBullet2 a dirección angular aleatoria, velocidad `3+random(2)`. La ráfaga de 60 tiene test host de pool/servicio y el RNG C se distribuye en ángulos, no reproduce la semilla GM. Los AcidStreak de decoración todavía no están incluidos.
- Barrel: `objects/Barrel/Barrel.yy` parenta `prop`; `Destroy_0.gml:1-8` crea Explosion y cuatro GroundFlame; no es un enemigo móvil. La muerte queda anclada en su posición (test host). Sniper también se ancla para su efecto, `Sniper/Destroy_0.gml:3-11`; no se deben aplicar velocidades del cadáver a estos dos casos.

## Correcciones 4C tras prueba del usuario (10-dic-2026)

- **Player frente a enemigo**: el flip del arma del Player debe conservar la convención anterior del renderer; el signo de `right`/`wepflip` solo se aplica a los sprites de arma enemiga. Bandit dibuja `sprBanditGun` con `yscale=right` y posición `x/y + lengthdir(-wkick, gunangle)` antes/después del body según ángulo (`objects/Bandit/Draw_0.gml:4-5`). MeleeBandit usa `sprPipe` en `(x,y)`, `xscale=1`, `yscale=wepflip`, ángulo `gunangle+wepangle` (`objects/MeleeBandit/Draw_0.gml:4-5`). Port usa origins del `.yy` para los tres sprites; `wkick` queda TODO(source/port), pues no se ha portado el recoil de arma enemigo.
- **Shovel**: `scripts/scrFire/scrFire.gml:194-205` instancia Dust, aplica post-recoil, crea tres Slash a offsets `i*60` para `i=-1..1`, speed3, damage16, sprite `sprHeavySlash`. `objects/Slash/Create_0.gml:1-10` hereda projectile y configura `image_speed=0.4`, `typ=0`, `walled=false`, `friction=0.1`, `damage=12` (luego el disparo Shovel lo sobreescribe a 16). Se corrigió el atlas/avance animado; no se inventó otro barrido de partículas.
- **Grenade**: `objects/Grenade/Create_0.gml:3-11` define `typ=1`, damage15, knockback10, friction0.1, Alarm1=6 y Alarm0=60. `Collision_Wall.gml:14-22` usa `move_bounce_solid(true)` y `speed *= 0.6`; `Alarm_0.gml:1` destruye; `Destroy_0.gml:1-11` crea Explosion en el origen para granada normal; `Explosion/Create_0.gml:3-4` define damage5 y `image_speed=.4`. El port agrega fuse, rebote, y Explosion+AoE aproximado al impactar enemy/fuse. Área/radio/máscara de Explosion todavía TODO(source); sticky/golden variantes no están cubiertas.
- **MeleeBandit**: Alarm_1 programa aviso 10 ticks antes del ataque y cambia `wepangle`; Alarm_2 instancia un EnemySlash, `motion_add(gunangle+random(10)-5,2)`, y revierte `wepangle` (`objects/MeleeBandit/Alarm_1.gml:5-12`, `Alarm_2.gml:1-11`). `EnemySlash/Create_0.gml:1-4` hereda projectile, anima a .4 y hace damage5. Un cuerpo sin `fire` frames debe seguir usando el sprite GML idle/walk; el renderer ya no sustituye por círculo.
- Slash y EnemySlash son entidades móviles del padre `projectile`; el repositorio no define `Other_7` ni una expiración propia para Slash (`objects/Slash/Slash.yy`, `objects/EnemySlash/EnemySlash.yy`). Por ello no se agregó vida útil inventada. La secuencia del sprite avanza con edad a .4/tick y se destruye por colisión según sus eventos.

### Regresión reportada y corrección (10-dic-2026)

El usuario informó que Shovel/Slash parecía un único proyectil recto. La causa era que el port emitía las tres instancias del bucle con el mismo ángulo. GML aplica `scr_projectile_shift(i * 60)` dentro del bucle `i=-1..1` (`scripts/scrFire/scrFire.gml:194-205`): ahora los tres ángulos se separan en -60/0/+60 grados respecto a la puntería, conservando movimiento de `Slash` a velocidad 3, daño 16 y sprites `sprHeavySlash`. Se agregó `test_shovel_slashes_use_source_three_angle_fan`; `make test` pasa. No se añadió una vida útil que no esté en el recurso. La animación/alcance aún requiere revisión visual en consola.

**D sigue adaptado, no fiel completo:** Bolt/crossbow y PlasmaBall tienen estados fuente parciales en runtime (Bolt queda pegado 30 ticks; plasma reduce escala al muro/impacto), Grenade usa explosión radial aproximada; áreas/máscaras de explosión, efectos secundarios completos, munición/variantes y prueba de consola siguen pendientes. No se declara cerrada la etapa D hasta esas comprobaciones.
