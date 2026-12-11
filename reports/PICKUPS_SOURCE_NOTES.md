# Pickups — fuente GML para Hito 4A.2

Checkout revisado: `nt-recreated-public`, rama `rewrite`. Referencias con líneas 1-based.

## Armas en el suelo

- `objects/WepPickup/Create_0.gml:1-20`: el objeto guarda `wep`, tipo de munición, `ammo=false`, curse/team/creator y `autopick=false`; inicializa rotación y física de caída. `objects/WepPickup/WepPickup.yy:41-43` asigna la máscara `mskWepPickup`; no declara una distancia de interacción separada.
- `sprites/mskWepPickup/mskWepPickup.yy:4-8,19,80-81`: bbox inclusivo 0..27 por ambos ejes, sprite/máscara de 28×28 y origen (14,14). La comprobación de proximidad del port se traduce a solapamiento de máscara contra `mskPlayer` (`sprites/mskPlayer/mskPlayer.yy:5-8,19,80-81,91`); no se inventó un radio GML.
- `objects/Player/Collision_WepPickup.gml:1-9`: si no está lockstep, requiere `can_pick` y que el arma sea visible; acepta `autopick` ya detenido/retornado o `KeyCont.press_pick[index]`; solo actúa sobre el `WepPickup` más cercano.
- `objects/Player/Collision_WepPickup.gml:10-52`: con arma maldita y sin espacio de arma extra puede rechazar la recogida; si el jugador ya tiene arma secundaria, guarda la actual en extra-weapons cuando cabe o crea un `WepPickup` con la arma actual en la posición de la recogida. Si no tiene secundaria, pasa actual/curse a `bwep/bcurse`. Después asigna `wep=other.wep`.
- `objects/Player/Collision_WepPickup.gml:54-78`: asigna arma y curse, permite disparar, pone `reload=0`, aplica sonido/aviso/desbloqueo, ajusta el ángulo melee, y destruye la entidad recogida. La recogida ordinaria no transfiere munición ni cambia reservas; el arma queda con munición de su tipo existente en el jugador.
- `objects/Player/Collision_WepPickup.gml:88-102`: rama separada cuando el objeto tiene `ammo=true`: entrega munición del tipo del arma, o vida bajo la corona indicada; luego desactiva esa carga. El port hito 4A.2 instancia únicamente armas de prueba sin carga `ammo`.
- `objects/WepPickup/Step_0.gml:1-27`: anima/rota el pickup, modula movimiento/colisión y puede crear efectos para el modo `cuz_fun`; `Alarm_1.gml` aplica su temporización. No son necesarios para el pickup inmóvil de depuración; esa simplificación queda adaptada.

## Munición y salud

- `objects/AmmoPickup/Collision_Player.gml:1-28`: la colisión con Player calcula tipo/cantidad (con reglas de coop/cursed/crown), entrega munición, crea efecto/sonido y destruye el pickup. No consulta `KeyCont.press_pick`: el contacto de máscara es automático.
- `objects/AmmoPickup/Step_0.gml:39-58`: atrae el pickup cuando está a menos de `32 + 64 * mut_plutonium_hunger`, o si hay Portal; movimiento por ejes con paso 6 y colisión libre; entrar al Portal llama la colisión con Player. En un área sin portal, la recogida se completa al colisionar físicamente con Player.
- `objects/HPPickup/Collision_Player.gml:1-22`: contacto automático con Player ejecuta `scrPlayerHeal` con la cantidad almacenada, crea HealFX, sonido y destruye el pickup.
- `objects/HPPickup/Create_0.gml:8-10`: la carga base del objeto es 2; con `mut_second_stomach` pasa a 4 (corona haste puede incrementarla en la colisión, `Collision_Player.gml:16-18`). No hay una tecla de recogida.
- `objects/HPPickup/Step_0.gml:14-38`: elige jugador herido (en coop) y lo atrae usando el mismo umbral dependiente de mutación, paso 6 y Portal; no usa botón de recogida.

## Mapeo implementado / límites

- Intención abstracta: teclas y movimiento se convierten por `nt_input_resolve` (puro C99). La tabla de bindings de plataforma está en `source/platform/input_controls.h`.
- Equivalente de interacción de arma: `NtGamePickup` en pool crítico; `nt_game_pickup_nearest` exige solapamiento de máscara derivado de los metadatos anteriores, escoge el objeto solapado más cercano y cambia el arma, depositando la anterior en el mismo pickup; mantiene munición por tipo y reinicia recarga. Sin lógica de maldición/slots extra porque esos sistemas no están en alcance.
- `NT_DEBUG_PICKUPS_WITH_B=1` conserva B como recogida de depuración. No extiende la interacción al ammo/HP en este hito; sus reglas GML automáticas quedan documentadas para el hito correspondiente.
- Las tres entidades Revolver/Machinegun/Shotgun son exclusivamente fixtures de prueba, seleccionadas de celdas candidatas de prop/cofre más cercanas al inicio. No se presenta su aparición como spawn original del juego.

## Actualización: drops automáticos (Hito 4B G/H)

Esta sección supersede la afirmación anterior de que B recoge también Ammo/HP. B conserva la interacción de armas del suelo; `NT_DEBUG_PICKUPS_WITH_B=1` es solo compatibilidad temporal para armas de prueba.

- `objects/AmmoPickup/Step_0.gml:39-58`: sin mutaciones el umbral source es 32 px; si existe Portal atrae desde cualquier distancia; movimiento 6 px/tick por ejes solo donde `place_free`.
- `objects/HPPickup/Step_0.gml:24-38`: el mismo umbral y velocidad; el objetivo en coop es el jugador más herido. `:37-38` llama la colisión de Player al tocar Portal.
- `objects/AmmoPickup/Collision_Player.gml:8-28`: selecciona tipo/cantidad con `scrAmmoDecideType`, entrega y crea SmallChestPickup/sonido antes de destruir. Ammo no usa botón.
- `objects/HPPickup/Collision_Player.gml:4-20`: cura usando `num`, crea HealFX y SmallChestPickup/sonido y destruye. Health no usa botón.
- `objects/AmmoPickup/Create_0.gml:1-19` y `HPPickup/Create_0.gml:1-17`: fricción 0.2 y caducidad/alarm/blink; HPPickup cantidad base 2. Caducidad por loop/crown/custom mode no está portada (TODO(source), no afecta recogida en esta slice).
- Implementación: `update_drop_pickups` en `nt_gameplay.c` activa atracción al umbral source 32, usa el paso source 6, recoge automáticamente al llegar a contacto y aplica reservas/vida en el núcleo. La máscara exacta de HPPickup/AmmoPickup aún no se genera, así que el test de contacto de 8 px y la colisión contra paredes basada en grid son adaptación, no equivalencia exacta. La animación de `image_speed=0.4` se dibuja desde frames del atlas.
- Al recoger se encola en `NtRing` una secuencia de `sprSmallChestFade` (5 frames según `sprites/sprSmallChestFade/sprSmallChestFade.yy:13-18`, `image_speed=0.4` en `objects/SmallChestPickup/Create_0.gml:1`); la interacción B no elimina instantáneamente Ammo/HP. Sonido y HealFX quedan sin audio/FX completo.
- Regresión host: Ammo/Health no se recogen con B; ambos se mueven y se recogen por proximidad; los drops distantes permanecen; se programa su animación fade. No validado en Old 3DS para esta build.
