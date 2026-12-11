# Cofres y mimics — fuente GML y estado del port (Hito 4C-E)

Este documento separa fuente verificada de las adaptaciones actuales. La tabla C se genera con `node nt3ds/tools/generate_chest_data.js`; parámetros de armas/munición y perfiles de enemigos usan sus generadores propios. No se copian a mano valores GML al código.

## Población de cofres

- `scripts/scrPopChests/scrPopChests.gml:3-7`: comienza con `_tot_chests = 1`; los contadores de Weapon/Ammo/Rad empiezan en cero. El área/subárea máxima viene de `GameCont.maxsubarea`.
- `scripts/scrPopChests/scrPopChests.gml:9-23`: Vault suprime cofres normales; Campfire y Crib también; HQ suprime en su última subárea. La ruta Crown→ProtoChest de Vault queda fuera por coronas.
- `scripts/scrPopChests/scrPopChests.gml:24-31`: Open Mind agrega dos cofres por nivel de mutación, con categoría elegida por `choose(1,2,3)`; mutaciones no están en el alcance vigente.
- `scripts/scrPopChests/scrPopChests.gml:33-69`: poda instancias excedentes y sustituye props si falta una categoría; si el total es cero destruye cofres normales.
- `scripts/scrPopChests/scrPopChests.gml:192-222`: `scrReplacePropWithChest` excluye props únicos, requiere distancia mayor que 160 y sustituye el prop más lejano. El generador de nivel actual solo produce flags PROP/CHEST, no la identidad de cada prop; selección de candidato es adaptación.
- `scripts/scrPopChests/scrPopChests.gml:147-177`: conversiones a Mimic/WepMimic/SuperMimic dependen de área, loops y globales dinámicos. El RNG C es determinista pero no reproduce el estado/secuencia de GameMaker.

## Cofres normales y equivalencia

Los objetos WeaponChest, AmmoChest y HealthChest tienen `Collision_Player`, por lo que abrir es automático por colisión, sin botón B. Referencias: `objects/WeaponChest/Collision_Player.gml:1-36`, `objects/AmmoChest/Collision_Player.gml:1-25`, `objects/HealthChest/Collision_Player.gml:1-24`.

- WeaponChest: llama `scrDecideWep(1 + curse*2, curse)`, produce WepPickup y destruye el cofre. La selección completa depende de desbloqueos, tier, arma secundaria, hardmode, curse y armas fuera de esta slice (`scripts/scrDecideWep/scrDecideWep.gml:4-59`). El port limita el contenido a las siete armas portadas, elección desde `nt_slice_weapons`; es una adaptación explícita.
- AmmoChest: `scrAmmoDecideType(player, true)` y entrega `2 * scrAmmoGetPickupAmount(tipo)` (`objects/AmmoChest/Collision_Player.gml:12-20`). El generador lee `typ_ammo` y bono Fish de `scripts/scrAmmoInit/scrAmmoInit.gml:105-128`; capacidades en `:112-116`. El port usa el tipo del arma actual porque no hay estado completo de arma secundaria/extra_weps; adaptación.
- HealthChest: `num = 4` en `objects/HealthChest/Create_0.gml:4`; Second Stomach lo cambia a 8 en `:6-8` (mutación excluida). `Collision_Player.gml` llama `scrPlayerHeal` en `:7-19`. El port usa los 4 puntos generados desde esa fuente.
- `scrChestOpened` puede impedir apertura por GenCont/crown; la coordinación global de apertura no está portada. `objects/WeaponChest/Destroy_0.gml:1-5` y equivalentes Ammo/Health crean ChestOpen y FXChestOpen. Se portan sprites/fotogramas de apertura de ChestOpen como efecto de NtRing; audio, FX secundarios, curse, variantes Steroids, underwater, mystery/IDPD, Rogue/Rad y chest global quedan excluidos o pendientes según corona/mutación/estado no disponible.

El padre `chestprop` define `friction = 0.4`, `image_speed=0`, `spr_dead=-1` en `objects/chestprop/Create_0.gml:1-12`; animación de cierre en `objects/chestprop/Step_0.gml:1-10`; rebote con Wall en `objects/chestprop/Collision_Wall.gml:1-4`; empuje entre props en `objects/chestprop/Collision_chestprop.gml`. No se modela aún la física/rebote de los cofres: se mantienen colocados como entidad estática de pool, adaptación.

## Mimics

Los tres heredan `enemy`, que hereda `hitme`; por lo tanto comparten eventos de daño, colisión con jugador/pared, hurt, cadáver y destrucción heredada. La equivalencia base está en `ENEMIES_SOURCE_NOTES.md`, `objects/enemy/` y `objects/hitme/`.

- Mimic: `objects/Mimic/Create_0.gml:1-22` HP 4, contacto 3, sprites idle/fire/hurt/dead, alarma inicial `90 + random(150)` y HitId. `Alarm_1.gml:1-14` rearma la alarma, cambia a sprMimicTell y fija Alarm 2 a `image_number/image_speed`; `Alarm_2.gml:1-2` restaura idle. `Other_10.gml:1-10` target y speed cap 2. `Collision_Wall.gml:1-4` rebota; Draw `:1-8`; Destroy `:1-7` ejecuta scrDrop dos veces y heredado.
- WepMimic: perfil 15 HP/4 contacto, sprites propios y alarma inicial del Create (`objects/WepMimic/Create_0.gml:1-22`); sus alarmas Tell/Idle son `Alarm_1.gml` y `Alarm_2.gml`; `Other_10.gml`, `Collision_Wall.gml`, `Draw_0.gml` equivalen al patrón anterior. Destroy ejecuta scrDrop dos veces y `scrWeaponPickupCreate(x,y,scrDecideWep(1),true)` (`objects/WepMimic/Destroy_0.gml:1-10`).
- SuperMimic: perfil 15 HP/4 contacto (`objects/SuperMimic/Create_0.gml:1-22`); Alarm_1 rearma `150 + random(180)` y la tell dura según sprite; Alarm_2 restaura idle; Destroy hace dos scrDrop y crea HPPickup con offset `random(4)-2` (`objects/SuperMimic/Destroy_0.gml:1-4`).
- La conversión WeaponChest→WepMimic está condicionada por `random(100) < GameCont.same_weapons_for - 4` y excepción Crib (`scrPopChests.gml:157-164`). `same_weapons_for` comienza en 0 (`objects/GameCont/Create_0.gml:70`) y cambia por un evento global. El port no sintetiza ese global: WepMimic tiene datos, sprites, perfil/IA genérica y Destroy, pero no lo genera automáticamente aún.
- `objects/Mimic/Alarm_1.gml:7-12`, WepMimic/SuperMimic equivalentes, usan cantidad de frames real y velocidad heredada. `generate_chest_data.js` extrae el sprite tell y deriva tell_ticks del `.yy` y `objects/enemy/Create_0.gml:3`.
- `Mimic` aparece desde AmmoChest si `random(11)<1` y área >= Sewers o loops>0 (`scrPopChests.gml:147-152`). `SuperMimic` desde HealthChest usa `random(51)<1` y área >= Sewers o loops>=1 (`:166-171`). `WepMimic` permanece sujeto al estado global indicado.

## Port actual de la etapa E

`nt_game_spawn_level_chests` consume una sola celda candidata por nivel y suprime las áreas/subáreas especificadas usando IDs generados de `macros_general.gml`. El nivelgen no identifica el tipo fuente del prop/caja: escoge entre Weapon/Ammo/Health por semilla, una adaptación visible en `CHESTS_GENERATED_NOTES.md`. El contacto automático está implementado como radio geométrico de 16 world px, no máscara GML; arma/Munición/Salud crean el contenido y ChestOpen se anima en NtRing. Cofres y recompensas se almacenan en el pool crítico de pickups; si está lleno, la cola estática de pickups los conserva.

Mimic/SuperMimic se generan desde conversión con guardas y denominadores extraídos; hit/knockback/contacto/muerte usan entidad enemy y pool. Tell/Idle temporal, drops dobles, WepMimic weapon extra y SuperMimic HPPickup existen. La animación Tell usa sprites fuente en el atlas de Desert; en otras áreas el render tiene fallback al sprite base del mimic. La IA de mimics usa el camino genérico de `update_other_enemy`, no reproduce todas las rutinas `scrTarget` ni física de `move_bounce_solid`: estado **adaptado**, no fiel.

## Datos y pruebas requeridas

- `nt3ds/tools/generate_chest_data.js` genera `nt3ds/data/nt_chest_data.c/.h` con HP, contacto, alarmas inicial/recurrente, tell ticks, salud por chest, open sprite/frames y áreas especiales leídos del GML.
- `nt3ds/tools/generate_enemy_data.js` añade los tres Mimics a la tabla de perfiles sin agregarlos como alternativas a scrPopEnemies.
- `nt3ds/tools/prepare_area_assets.py` agrega sprites normales/abiertos de cofres y sprites idle mimics a cada atlas; añade animaciones fuente Mimic de área 1, incluyendo tell. El último run informó cero sprites reemplazados por placeholder.
- Host regression `test_source_derived_chest_spawn_open_and_mimic_profiles`: semilla determinista/una ubicación, supresión Campfire/HQ final, HealthChest automático sin B, ciclos Tell→Idle y drops garantizados Wep/Super adicionales.
- Diferencia conocida: selección de tipo de cofre por semilla y armamento disponible no existe así en el GML; es adaptación forzada por el nivelgen/tablas parciales. WepMimic automático, contadores `same_weapons_for`, GameCont chest lockstep, physics prop, chips FX y las variantes condicionadas por Crown/mutaciones quedan pendientes; no afirmar paridad completa.
