# Cobertura del port a Old 3DS

Inventario exhaustivo de recursos del checkout GameMaker rewrite. Estado inicial conservador: pendiente significa que no se ha confirmado paridad con el GML. La beta C++ separada no demuestra por sí sola equivalencia. El runtime C99 de infraestructura se registra aparte abajo.

| Tipo | Recurso | Qué hace / revisar | Estado | Motivo / notas |
|---|---|---|---|---|
| Proceso | node-scripts/import-sounds.js | Extrae audio del WAD y actualiza recursos GameMaker. | adaptado | Ahora salta con aviso datos AUDO ausentes/vacíos y conserva el recurso previo. |

| Infraestructura | nt3ds/source/nt_entity.c | Entidades de capacidad fija; dispatch update/draw/destroy. | adaptado | Compilado C99 ARM; el test se incluyó, no se ejecutó sin compilador host. |
| Infraestructura | nt3ds/source/nt_pool.c | Pool de handles, ring de decoración y cola FIFO de spawns/lógico-enemigos. | adaptado | Primitivas genéricas C99; falta integrar límites por categoría y gameplay. |
| Infraestructura | nt3ds/include/nt_rng.h, nt3ds/include/nt_cull.h | RNG reproducible y estados de culling activo/cercano/congelado. | adaptado | Compilados para ARM; falta integración y pruebas ejecutables host. |
| Herramienta | nt3ds/tools/audit_assets.js | Compara referencias `.yy` y assets locales. | adaptado | Reporte detectó 74 frames y 4 archivos de audio ausentes; lista en ASSET_AUDIT.md. |
| Documentación | nt3ds/README.md | Describe la correspondencia arquitectónica de eventos GML a C99. | adaptado | Mapa genérico; equivalencias específicas aún pendientes por recurso. |

## Recursos fuente

## Estado del hito runtime C99

| Tipo | Recurso | Qué hace / revisar | Estado | Motivo / notas |
|---|---|---|---|---|
| Infraestructura | `nt3ds/source/nt_levelgen.c`, `nt_area_params.c`, `tests/test_levelgen.c` | Traducción parcial de expansión por makers, paredes y marcas candidatas; tabla ordinaria generada desde GML. | adaptado | Build ARM compiló/enlazó. Falta ejecutar tests host y demostrar paridad por trazas; populación efectiva de props/cofres/enemigos y sincronía GameMaker quedan pendientes. Parámetros Custom Mode: `TODO(source)`. |
| Infraestructura | `source/platform/main.c` | Slice C99 citro2d: selector área/subárea, semilla, movimiento, cámara y HUD de depuración. | adaptado | Build ARM produjo el `.3dsx`; no se ejecutó en emulador/hardware. No implementa gameplay. |
| Herramienta | `nt3ds/tools/prepare_area_assets.py` | Genera 16 atlas separados de tileset por área y tabla de rutas/frames. | adaptado | `tex3ds` convirtió los 16 atlas; 0 placeholders requeridos. PNG y atlas convertidos están ignorados por Git. |
| Herramienta | `nt3ds/tools/generate_area_data.py` | Extrae IDs, subáreas y generation_goal de macros/scripts GML. | adaptado | Generó 26 filas ordinarias. Custom Mode es dinámico y no está generado. |
| Pruebas | `nt3ds/tests/test_pool.c`, `test_entity.c`, `test_levelgen.c` | Pools, ring, spawn queue, RNG, culling, entidades y nivelgen. | adaptado | `make test` ejecutado, pero el runner reportó que gcc/clang/cc no están instalados; no se ejecutaron tests C host. |
| Build | `nt3ds_runtime.3dsx` | Slice única enlazada con núcleo C99 y capa libctru. | adaptado | La última build ARM devkitPro terminó con exit code 0 (4,067,292 bytes). No se validó runtime en Azahar/Citra ni hardware. |

## Hito 4A: correcciones instrumentadas, aún sin validación de host/console

| Tipo | Recurso | Qué se corrigió | Estado | Evidencia / límite |
|---|---|---|---|---|
| Runtime C99 | `source/platform/main.c`, `nt3ds/source/nt_gameplay.c` | Métrica CPU antes de FrameEnd, métricas GPU citro3d, modos render 30/60 con lógica 30 Hz, sprites Fish idle/walk + armas, escala visual única, máscara rectangular Fish, limpieza de proyectiles/casquillos por cambio/seed, logs y contadores. | adaptado | La build ARM recompiló y enlazó. Sin GCC host ni emulador/consola disponible; métricas, disparo visual y controles nuevos no se han ejecutado. |
| Proyectiles | `nt3ds/source/nt_gameplay.c`, `nt3ds/tools/generate_weapon_data.js` | Colisión sweep de máscara contra tiles muro, Bullet1 termina en pared, Bullet2 decae/rebota y termina tras fade `Other_7`; no se inventa Outside Room. | adaptado | Datos de bbox/fade extraídos de GML y build ARM compilada. Los tests de cardinales, vacío, nivel-reset y fade están escritos pero no ejecutados. |
| Nivel | `nt3ds/source/nt_levelgen.c`, `nt3ds/tests/test_levelgen.c` | Layout final Palace añade footprints de los 4 BigGeneratorInactive; estadísticas se generan para 200 semillas por fila al correr host tests. | adaptado | Derivación fuente: `FloorMaker/Step_0.gml:4-66`, `BigGeneratorInactive.yy` mask/origin y `Floor/Create_0.gml:1-4`. El valor esperado C es 394 vs goal fuente 420; falta ejecutar test y confirmar con consola. `LEVELGEN_STATS.md` no se inventa y aún no existe. |
| Assets | `nt3ds/tools/prepare_area_assets.py` | Atlas por área añade idle/walk Fish y sprites de las armas de prueba. | adaptado | Generador reportó 16 atlas y 0 placeholders para esos assets; productos binarios siguen ignorados. No se verificó el render en pantalla. |
| Hito siguiente | Enemigos, daño, drops | No se inició el Hito 4B. | pendiente | Su puerta explícita requiere completar/ejecutar verificación del Hito 4A; no hay compilador host en PATH y no se pudieron ejecutar pruebas. |

## Hito 3: jugador, subset de armas y proyectiles

| Tipo | Recurso | Qué hace / revisar | Estado | Motivo / notas |
|---|---|---|---|---|
| Datos | `nt3ds/tools/generate_weapon_data.js`, `nt3ds/data/nt_weapon_data.c/.h` | Extrae perfiles Revolver, Machinegun, Shotgun y stats Fish desde GML. | adaptado | Generador ejecutado y compilado ARM. El subset y valores se documentan con referencias GML en `WEAPONS_SOURCE_NOTES.md`; no es una tabla completa de armas. |
| Gameplay | `nt3ds/source/nt_gameplay.c`, `nt3ds/include/nt_gameplay.h` | Movimiento Fish, aim, disparo, munición/cadencia, Bullet1/Bullet2 y casquillos. | adaptado | Build ARM exitoso. No ejecutado en host/emulador. Movimiento/caja de colisión aproxima `Collision_Wall`; Bullet2 fade espera equivalencia de animación (`TODO(source)`); sin daño a entidades, audio ni recoil. |
| Plataforma | `source/platform/main.c` | Inputs, dibujo de nivel/jugador/proyectiles y HUD del selector. | adaptado | Controles B dispara, Y cambia perfil de prueba, Circle Pad/cruceta mueve, táctil apunta. Y es selector debug, no el swap real GML. Render sigue dentro de `C3D_FrameBegin`/`C3D_FrameEnd`. No se ha ejecutado el 3DSX. |
| Pruebas | `nt3ds/tests/test_gameplay.c` | Casos para paredes, munición/cadencia, pool lleno, rebote/contacto y determinismo. | pendiente | Se escribió el test pero no corrió: no hay gcc/clang/cc host disponible. No declarar comportamiento verificado. |
| Fuente | Player, Revolver, Machinegun, Shotgun, Bullet1, Bullet2, Shell | Referencias y equivalencias de eventos GML. | adaptado | Revisión documentada en `WEAPONS_SOURCE_NOTES.md`. No implica paridad completa: quedan timings/animaciones y comportamiento de input por comparar con ejecución fuente. |

## Hito 4: investigación/datos área 1 (runtime de enemigos pendiente)

| Tipo | Recurso | Qué hace / revisar | Estado | Motivo / notas |
|---|---|---|---|---|
| Cierre de slice | `source/platform/main.c`, `nt3ds/tools/prepare_area_assets.py` | Work time avg/max 120 renders, tick lógico 30/s, atlas Fish/Bullet1/Bullet2 y overlay de top de muro. | adaptado | Compiló/enlazó ARM. Hito 3 real user-report confirma la base anterior en Old 3DS; corrección actual aún no se probó en dispositivo. El GML declara `option_game_speed=30` en `options/main/options_main.yy:18`. |
| Fuente | `nt3ds/ENEMIES_SOURCE_NOTES.md` | Investigación GML de población Desert, enemigos, daño, muerte y `scrDrop`. | adaptado | Notas completadas con rutas/líneas y condiciones. Todavía no equivalen a port gameplay; los eventos de perfiles menores deben revisarse antes de implementarlos. |
| Datos | `nt3ds/tools/generate_enemy_data.js`, `nt3ds/data/nt_enemy_data.c/.h` | Generar objetos, alternativas de spawn y llamadas `scrDrop` desde GML. | adaptado | Generador corregido y ejecutado: 10 registros de objetos, 6 llamadas de spawn, 9 registros `scrDrop`; integrado a build con `NODE`. Valores/condiciones son source-derived. Sin host compiler, generator output no tiene test C ejecutado. |
| Plataforma/UI build | `source/platform/language.c/.h`, `nt3ds/tests/test_language.c` | Selector ES/EN y tabla local de textos para HUD inferior. | adaptado | Se compiló/enlazó ARM. Función de la build, no del juego; test de cobertura de claves/ancho escrito, pero no ejecutado por ausencia de compilador host. Falta comprobar visualmente en hardware. |
| Assets enemigo | `nt3ds/tools/prepare_area_assets.py`, `nt3ds/source/nt_area_atlases.c` | Incluir animaciones/proyectiles de área 1 al atlas de Desert. | adaptado | Generador ejecutado: 16 atlas, 0 placeholders; `.3dsx` compilado. No comprobado visualmente. Binarios fuera de Git. |
| Gameplay parcial | `nt3ds/source/nt_gameplay.c`, `nt3ds/include/nt_gameplay.h` | Pool crítico, callbacks C99, enemigos Desert, daño, pared y cadáver animado. | adaptado | Host 10/10 PASS; `.3dsx` compila. Cadáver avanza según `Corpse/Create_0.gml:5` y queda en último frame como `Corpse/Other_7.gml:1-3`; sprite/posición visual del nuevo build aún pendiente de prueba Old 3DS. IA/eventos conservan adaptaciones. Ver `ENEMIES_SOURCE_NOTES.md`. |
| Gameplay parcial | Player Fish, hurt, hp, contacto, invulnerabilidad y reinicio simple | `scr_hit`/`scr_can_hit`, Fish base y estado de animación portable. | adaptado | Host 10/10 PASS; atlas por área incluye `sprMutant1Hurt`, `.3dsx` compila. Fuente `scr_hit.gml:19-27`, `Player/Step_0.gml:191-202`; falta prueba visual del build actual. Restart sigue adaptación single-player; Strong Spirit/Chicken/coop/custom fuera. |
| Gameplay pendiente | Bandit/Scorpion/otros Desert, daño al jugador, drops, cola/culling/stress | Integración real en C99 y slice. | pendiente | Etapas 2-5 sin cerrar; revisar `HITO4B_REPORT.md`. |
| Pruebas | host daño, invulnerabilidad, queue/culling/drop/determinismo | Tests host Hito 4. | pendiente | No hay host C compiler; no se ejecutaron tests nuevos de enemigos. |

## Hito 4C — Etapa E (cofres, mimics, loadout de 2 armas y galería animada, 11-dic-2026)

| Tipo | Recurso | Qué hace / revisar | Estado | Motivo / notas |
|---|---|---|---|---|
| Datos | `nt3ds/tools/generate_chest_data.js`, `nt3ds/data/nt_chest_data.c/.h` | Extrae 10 perfiles de cofres/mimics, frames cerrados/abiertos, `FXChestOpen` e IDs de área desde GML. | adaptado | Probado en PC (10/10 PASS) y compila ARM (exit 0). RadChest/Crown/mutations siguen excluidos por alcance. |
| Gameplay | `WeaponChest`, `BigWeaponChest`, `CursedChest`, `CursedBigChest`, `GiantWeaponChest`, `AmmoChest`, `AmmoChestMystery`, `HealthChest`, `ChestOpen`, `FXChestOpen` | Generación doble por nivel normal (`scrPopChests`), exclusiones por área, progresión `nochest`/`same_weapons_for`, apertura automática, persistencia de cofre abierto y `FXChestOpen`. | adaptado | Probado en PC y compila ARM; pendiente validación visual en Old 3DS. `GiantWeaponChest` suelta 6 armas (adaptado de 10 por `NT_GAME_PICKUP_CAPACITY = 16`); `decide_slice_weapon` elige dentro de la slice de 6 armas dropeables; RNG C no iguala secuencia GML. |
| Gameplay | `Mimic`, `WepMimic`, `SuperMimic` | Disfraz, animación `tell` (`alarm_ticks`), despertar `< 48 px` o por daño, persecución, drops al morir y sprites en los 16 atlas. | adaptado | Probado en PC y compila ARM; pendiente validación visual en Old 3DS. En Mapa Debug se reduce `alarm_ticks` inicial a 15 ticks para mostrar `tell` al medio segundo. |
| Gameplay | `WepPickup` y loadout de 2 armas (`scrSwapWeps`, `Player/Collision_WepPickup`) | Inicio solo con Revolver (120 balas), 2 ranuras (primaria + secundaria), swap con `Y` (o ciclo libre de 7 armas en Debug), bonus 2× ammo una sola vez, brillo de 7 frames y rotación en suelo; drops de arma en `scrDrop`. | adaptado | Probado en PC y compila ARM; pendiente validación visual en Old 3DS. HUD muestra `2nd`/`Arma2` y resalta munición secundaria. |
| Plataforma | `source/platform/main.c` (Sprite Gallery + render cofres/armas/mimics) | Galería animada a 30 Hz desde menú inicial + estado `tell`; render de 8 tipos de cofres cerrados/abiertos, `FXChestOpen`, 7 armas en suelo animadas y Mimics en cualquier área. | adaptado | Compila ARM sin warnings y 0 placeholders en los 16 atlas; pendiente validación visual en Old 3DS. |

## Hito 4C — Etapas F y G (enemigos de todas las zonas, población GML y límites, 11-dic-2026)

| Tipo | Recurso | Qué hace / revisar | Estado | Motivo / notas |
|---|---|---|---|---|
| Datos | `nt3ds/tools/generate_enemy_data.js`, `nt3ds/data/nt_enemy_data.c/.h` | Extrae 57 enemigos no-jefe de todas las zonas (herencia `parentObjectId`), 200 entradas de spawn de las 13 áreas (`scrPopEnemies.gml`) y 59 registros `scrDrop`. | adaptado | Probado en PC (10/10 PASS) y compila ARM (exit 0). Aliases de wrappers (`MeleeFake→MeleeBandit`, `BecomeTurret→Turret`, `IDPDSpawn→Grunt`, `Car/GoldBarrel→Barrel`) documentados como adaptación. |
| Assets | `nt3ds/tools/prepare_area_assets.py`, `nt3ds/source/nt_area_atlases.c` | Empaqueta sprites reales de los enemigos de cada zona en su propio `.t3x` (`nt_world_enemy_sprites[]` + `nt_area_enemy_sprite_find`). | adaptado | 16 atlas generados con 0 placeholders; compila ARM exit 0; pendiente validación visual en Old 3DS. |
| Gameplay (Etapa F) | 57 enemigos no-jefe en 16 familias (`nt_gameplay.c`) | Movimiento, ataques, proyectiles, explosiones al morir, invocaciones (`Ratking`/`RatkingRage`/`Necromancer`), hurt y cadáver hasta último frame; Mimic `max_speed = 2.0` (`Mimic/Other_10.gml:10`). | adaptado | Probado en PC (test de los 57 perfiles PASS) y compila ARM; pendiente validación visual en Old 3DS. Varios proyectiles especiales (rayos láser/relámpago, escudos IDPD, AcidStreak, teleport exacto de Guardian) usan aproximaciones con los proyectiles hostiles portados. |
| Gameplay (Etapa G) | `nt_game_spawn_area_population`, `NtSpawnQueue`, `nt_game_memory_footprint_bytes` | Población por las 13 zonas según `scrPopulate.gml:19,183-199` (`random(10+hard)<hard` + mínimo `3+hard/1.5`), límite activo 64 + cola 512, huella estática `120.42 KiB`. | adaptado | Probado en PC (13 áreas + estrés 256 enemigos PASS) y compila ARM; pendiente medición de FPS/CPU en Old 3DS. RNG C no reproduce la secuencia de GameMaker. |
| Correcciones F–G (11-dic-2026) | `EnemySlash`/`Slash` 8 ticks, 17 proyectiles/escudos reales, `GoldSnowTank`, `SnowBotCar`, `Ratking`/`RatkingRage`, `Inspector`/`EliteInspector`, `Shielder`/`EliteShielder`, `EliteGrunt`, `JungleAssassin`, `InvLaserCrystal`, `InvSpider`, `GoldBarrel`, `RadChest`/`RadMaggotChest`, `area_crib`, galería todas las zonas solo desde menú | Corrección de todos los defectos observados en consola del Punto de Prueba 3. | adaptado | Probado en PC (10/10 PASS) y compila ARM (exit 0, 16 atlas, 0 placeholders); pendiente validación final en Old 3DS antes de Etapa H. |
| Etapa H + Armas enemigas 1:1 (11-dic-2026) | `generate_character_data.js`, `nt_character_data.h/.c`, `nt3ds_characters.t3x`, `nt3ds_charselect.t3x`, selector de 12 personajes con splash + barra inferior + pasiva/activa ilustrativa, 15 armas enemigas reales, `PopoNade`, `Ratking→RatkingRage` | Selector de los 12 mutantes (`scrRaces.gml`) con animaciones completas (`Idle`/`Walk`/`Hurt`/`Dead` + portal), armas de todos los enemigos armados y granada `PopoNade` de `Grunt`. | adaptado | Probado en PC (10/10 PASS, HUD checker 20/20 PASS) y compila ARM (exit 0, 18 atlas, 0 placeholders); habilidades activas/pasivas solo ilustrativas por alcance; pendiente validación en Old 3DS. |

| objeto | AchievementsMenu | Objeto GameMaker; eventos fuente: Create, Draw, Gesture, Step. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | AchievementSplash | Objeto GameMaker; eventos fuente: Alarm, Create, Other, Step. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | AcidStreak | Objeto GameMaker; eventos fuente: Collision_Wall, Create, Other. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | AimAssist | Objeto GameMaker; eventos fuente: Create, Step. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | Ally | Objeto GameMaker; eventos fuente: Alarm, Collision_Ally, Collision_hitme, Collision_InvisiWall, Collision_Wall, Create, Destroy, Draw, Step. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | AllyBullet | Objeto GameMaker; eventos fuente: Collision_hitme, Collision_Wall, Create, Destroy, Other. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | AllyDamage | Objeto GameMaker; eventos fuente: Create, Other. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | AmmoChest | Objeto GameMaker; eventos fuente: Collision_Player, Collision_PortalShock, Create, Destroy. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | AmmoChestMystery | Objeto GameMaker; eventos fuente: Collision_Player, Collision_PortalShock, Destroy. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | AmmoPickup | Objeto GameMaker; eventos fuente: Alarm, Collision_AmmoPickup, Collision_HPPickup, Collision_Player, Collision_Wall, Create, Step. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | Anchor | Objeto GameMaker; eventos fuente: Collision_AmmoChest, Collision_WeaponChest, Create, Destroy. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | BigSkull | Objeto GameMaker; eventos fuente: Collision_AmmoChest, Collision_WeaponChest, Create, Destroy. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | AnimParticle | Objeto GameMaker; eventos fuente: Create, Other, Step. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | BackButton | Objeto GameMaker; eventos fuente: Create, Draw, Other, Step. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | BackCont | Objeto GameMaker; eventos fuente: Alarm, CleanUp, Create, Draw, Step. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | Bandit | Objeto GameMaker; eventos fuente: Alarm, Create, Destroy, Draw, Other. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | BanditBoss | Objeto GameMaker; eventos fuente: Alarm, Collision_Wall, Create, Destroy, Draw, Other. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | Barrel | Objeto GameMaker; eventos fuente: Collision_AmmoChest, Collision_WeaponChest, Create, Destroy. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | becomenemy | Objeto GameMaker; eventos fuente: eventos de objeto por revisar. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | BecomeNothing | Objeto GameMaker; eventos fuente: Alarm, Collision_Player, Collision_projectile, Create, Draw, Step. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | BecomeScrapBoss | Objeto GameMaker; eventos fuente: Collision_Wall, Create, Destroy, Step. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | BECOMETARGET | Objeto GameMaker; eventos fuente: eventos de objeto por revisar. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | BecomeTurret | Objeto GameMaker; eventos fuente: Step. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | BigDogExplo | Objeto GameMaker; eventos fuente: Alarm, Create, Step. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | BigDogMissile | Objeto GameMaker; eventos fuente: Alarm, Collision_enemy, Collision_Wall, Create, Destroy, Draw, Other. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | BigFlower | Objeto GameMaker; eventos fuente: Create. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | Bush | Objeto GameMaker; eventos fuente: Create. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | BigGenerator | Objeto GameMaker; eventos fuente: Collision_Wall, Create, Destroy, Other, Step. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | BigGeneratorInactive | Objeto GameMaker; eventos fuente: Collision_Player, Collision_projectile, Collision_Wall, Create, Destroy, Other, Step. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | BigGuardianBullet | Objeto GameMaker; eventos fuente: Collision_hitme, Collision_Wall, Create, Destroy, Other, Step. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | BigMaggot | Objeto GameMaker; eventos fuente: Alarm, Collision_Barrel, Collision_Wall, Create, Destroy, Draw, Other. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | BigMaggotBurrow | Objeto GameMaker; eventos fuente: Alarm, Other. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | BigPortal | Objeto GameMaker; eventos fuente: Collision_Player, Collision_Wall, Other, Step. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | BigRad | Objeto GameMaker; eventos fuente: Collision_HostileHorror, Collision_ProtoStatue, Collision_Wall. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | BigSkull | Objeto GameMaker; eventos fuente: Collision_chestprop, Create, Destroy. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | BigTV | Objeto GameMaker; eventos fuente: Alarm, Create, Draw, Other, Step. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | BigWeaponChest | Objeto GameMaker; eventos fuente: Collision_Player, Collision_PortalShock, Create, Destroy. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | BloodBall | Objeto GameMaker; eventos fuente: Collision_Wall, Create, Destroy, Draw, Step. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | BloodGrenade | Objeto GameMaker; eventos fuente: Alarm, Collision_Wall, Create, Destroy. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | BloodSlash | Objeto GameMaker; eventos fuente: Collision_hitme, Create, Other. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | BloodStreak | Objeto GameMaker; eventos fuente: Collision_Wall, Create, Other. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | BlueFlame | Objeto GameMaker; eventos fuente: Alarm, Create, Other. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | Bolt | Objeto GameMaker; eventos fuente: Alarm, Collision_hitme, Collision_Wall, Create, Other, Step. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | BoltStick | Objeto GameMaker; eventos fuente: Create, Draw, Step. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | BoltTrail | Objeto GameMaker; eventos fuente: Step. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | BoneFish | Objeto GameMaker; eventos fuente: Alarm, Create, Draw, Other. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | BonePile | Objeto GameMaker; eventos fuente: Collision_AmmoChest, Collision_WeaponChest, Create. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | Cactus | Objeto GameMaker; eventos fuente: Collision_AmmoChest, Collision_WeaponChest, Create. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | Bones | Objeto GameMaker; eventos fuente: Collision_FloorExplo, Create. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | bossenemy | Objeto GameMaker; eventos fuente: Destroy. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | BouncerBullet | Objeto GameMaker; eventos fuente: Collision_hitme, Collision_Wall, Create, Other, Step. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | Breath | Objeto GameMaker; eventos fuente: Create, Other. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | Bubble | Objeto GameMaker; eventos fuente: Create, Other. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | BuffGator | Objeto GameMaker; eventos fuente: Alarm, Create, Destroy, Draw, Other. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | Bullet1 | Objeto GameMaker; eventos fuente: Collision_hitme, Collision_Wall, Create, Other. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | Bullet2 | Objeto GameMaker; eventos fuente: Alarm, Collision_hitme, Collision_Wall, Create, Other, Step. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | BulletHit | Objeto GameMaker; eventos fuente: Create, Other. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | Burst | Objeto GameMaker; eventos fuente: Create, Other. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | Bush | Objeto GameMaker; eventos fuente: Create, Destroy. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | ButtonAchievements | Objeto GameMaker; eventos fuente: Create, Draw, Other, Step. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | ButtonAct | Objeto GameMaker; eventos fuente: Create, Other. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | ButtonActive | Objeto GameMaker; eventos fuente: Create, Gesture, Other. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | ButtonAttack | Objeto GameMaker; eventos fuente: Create, Other. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | ButtonDiscord | Objeto GameMaker; eventos fuente: Create, Draw, Other, Step. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | ButtonSwap | Objeto GameMaker; eventos fuente: Create, Other. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | Cactus | Objeto GameMaker; eventos fuente: Collision_AmmoChest, Collision_WeaponChest, Create. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | CampChar | Objeto GameMaker; eventos fuente: Collision_NightCactus, Collision_Wall, Create, Other, Step. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | Campfire | Objeto GameMaker; eventos fuente: Collision_prop, Create, Destroy. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | CampfireOff | Objeto GameMaker; eventos fuente: eventos de objeto por revisar. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | CanOasis | Objeto GameMaker; eventos fuente: Alarm, Create. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | CanSpawnBoss | Objeto GameMaker; eventos fuente: eventos de objeto por revisar. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | Car | Objeto GameMaker; eventos fuente: Create, Destroy, Step. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | Carpet | Objeto GameMaker; eventos fuente: eventos de objeto por revisar. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | CarThrow | Objeto GameMaker; eventos fuente: Collision_hitme, Collision_Wall, Create, Destroy, Draw, Step. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | CarVenus | Objeto GameMaker; eventos fuente: Collision_Shank, Create, Destroy. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | CarVenusFixed | Objeto GameMaker; eventos fuente: Create, Destroy, Other, Step. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | CaveSparkle | Objeto GameMaker; eventos fuente: Create, Other. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | CharredGround | Objeto GameMaker; eventos fuente: Collision_CharredGround, Collision_Wall. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | CharSelect | Objeto GameMaker; eventos fuente: Create, Draw, Mouse. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | ChestOpen | Objeto GameMaker; eventos fuente: Create, Other. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | chestprop | Objeto GameMaker; eventos fuente: Collision_chestprop, Collision_Wall, Create, Step. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | ChickenHead | Objeto GameMaker; eventos fuente: Create. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | Cinematic | Objeto GameMaker; eventos fuente: Alarm, CleanUp, Create, Step. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | ClusterNade | Objeto GameMaker; eventos fuente: Create, Destroy. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | Cocoon | Objeto GameMaker; eventos fuente: Collision_AmmoChest, Collision_WeaponChest, Create, Destroy. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | Confetti | Objeto GameMaker; eventos fuente: Collision_Wall, Create, Draw, Step. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | ConfettiBall | Objeto GameMaker; eventos fuente: Alarm, Collision_hitme, Collision_Wall, Create, Destroy, Draw, Step. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | Console | Objeto GameMaker; eventos fuente: Alarm, CleanUp, Create, Draw, Other, Step. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | CoopController | Objeto GameMaker; eventos fuente: Alarm, CleanUp, Create, Destroy, Draw, Other, Step. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | CoopMenu | Objeto GameMaker; eventos fuente: CleanUp, Create, Draw, Mouse, Other. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | Corpse | Objeto GameMaker; eventos fuente: Alarm, Collision_hitme, Collision_Wall, Create, Other. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | CorpseActive | Objeto GameMaker; eventos fuente: Collision_hitme, Collision_Wall, Step. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | Crab | Objeto GameMaker; eventos fuente: Alarm, Collision_Wall, Create, Destroy, Draw, Other. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | Credits | Objeto GameMaker; eventos fuente: Create, Draw, Gesture, Other, Step. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | CrownGuardian | Objeto GameMaker; eventos fuente: Alarm, Collision_Player, Collision_Wall, Create, Destroy, Draw, Other, Step. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | CrownIcon | Objeto GameMaker; eventos fuente: Create, Draw, Mouse, Other. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | CrownObject | Objeto GameMaker; eventos fuente: Alarm, Collision_hitme, Collision_Wall, Create, Other, Step. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | CrownPed | Objeto GameMaker; eventos fuente: Collision_Wall, Create, Other, Step. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | CrownPickup | Objeto GameMaker; eventos fuente: Collision_Player, Create, Destroy. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | Crystal | Objeto GameMaker; eventos fuente: Create. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | CrystalShield | Objeto GameMaker; eventos fuente: Collision_hitme, Collision_projectile, Create, Draw, Other, Step. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | crystaltype | Objeto GameMaker; eventos fuente: eventos de objeto por revisar. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | Curse | Objeto GameMaker; eventos fuente: Create, Other. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | CursedBigChest | Objeto GameMaker; eventos fuente: Collision_Player, Collision_PortalShock, Create, Destroy. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | CursedPickup | Objeto GameMaker; eventos fuente: Alarm, Create, Step. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | CustomModeMenu | Objeto GameMaker; eventos fuente: Create, Other. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | CustomModeSkillSelector | Objeto GameMaker; eventos fuente: Create, Draw, Other. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | CustomModeWeaponSelector | Objeto GameMaker; eventos fuente: Create, Other. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | CuzTear | Objeto GameMaker; eventos fuente: Collision_hitme, Collision_projectile, Collision_Wall, Create, Other. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | DailyList | Objeto GameMaker; eventos fuente: Create, Draw. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | damagesource | Objeto GameMaker; eventos fuente: Create. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | Debris | Objeto GameMaker; eventos fuente: Alarm, Collision_Explosion, Collision_hitme, Collision_Wall, Create, Destroy. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | DebugObjectSpawner | Objeto GameMaker; eventos fuente: Create, Destroy, Draw, Step. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | Deflect | Objeto GameMaker; eventos fuente: Create, Other. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | Detail | Objeto GameMaker; eventos fuente: Create. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | Devastator | Objeto GameMaker; eventos fuente: Alarm, Collision_hitme, Collision_Wall, Create, Destroy, Step. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | Disc | Objeto GameMaker; eventos fuente: Alarm, Collision_hitme, Collision_Wall, Create, Step. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | DiscBounce | Objeto GameMaker; eventos fuente: Create, Other. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | DiscDisappear | Objeto GameMaker; eventos fuente: Other. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | DiscTrail | Objeto GameMaker; eventos fuente: Other. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | DogGuardian | Objeto GameMaker; eventos fuente: Alarm, Collision_Wall, Create, Destroy, Draw, Other. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | DogSpinAttack | Objeto GameMaker; eventos fuente: Alarm, Create. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | DragonBurst | Objeto GameMaker; eventos fuente: Create, Other. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | DragonSound | Objeto GameMaker; eventos fuente: Create, Step. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | DrawStats | Objeto GameMaker; eventos fuente: Create, Draw. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | Drip | Objeto GameMaker; eventos fuente: Create, Other. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | Dummy | Objeto GameMaker; eventos fuente: Alarm, Create, Destroy, Draw, Step. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | Dust | Objeto GameMaker; eventos fuente: Create, Step. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | EBulletHit | Objeto GameMaker; eventos fuente: Create, Other. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | EliteGrunt | Objeto GameMaker; eventos fuente: Alarm, Collision_Wall, Create, Destroy, Draw, Step. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | EliteInspector | Objeto GameMaker; eventos fuente: Alarm, Create, Destroy, Draw, Other. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | EliteShield | Objeto GameMaker; eventos fuente: Alarm, Collision_hitme, Collision_projectile, Create, Draw, Other, Step. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | EliteShielder | Objeto GameMaker; eventos fuente: Alarm, Collision_EliteShield, Create, Destroy, Draw, Other. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | enemy | Objeto GameMaker; eventos fuente: Alarm, Collision_chestprop, Collision_enemy, Collision_Player, Collision_prop, Collision_Wall, Create, Destroy, Step. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | EnemyBullet1 | Objeto GameMaker; eventos fuente: Collision_hitme, Collision_Wall, Create, Other. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | EnemyBullet2 | Objeto GameMaker; eventos fuente: Create. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | EnemyBullet3 | Objeto GameMaker; eventos fuente: Collision_Wall, Create, Other, Step. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | EnemyBullet4 | Objeto GameMaker; eventos fuente: Create, Other. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | EnemyFlak | Objeto GameMaker; eventos fuente: Collision_hitme, Collision_Wall, Create, Destroy, Step. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | EnemyLaser | Objeto GameMaker; eventos fuente: Create. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | EnemyLightning | Objeto GameMaker; eventos fuente: Create. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | EnemySlash | Objeto GameMaker; eventos fuente: Collision_projectile, Create. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | EnergyHammerSlash | Objeto GameMaker; eventos fuente: Collision_Wall, Create. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | EnergyShank | Objeto GameMaker; eventos fuente: Create. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | EnergySlash | Objeto GameMaker; eventos fuente: Create. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | EuphoriaEffectDelay | Objeto GameMaker; eventos fuente: Create, Step. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | Exploder | Objeto GameMaker; eventos fuente: Alarm, Collision_hitme, Collision_Player, Collision_ToxicGas, Collision_Wall, Create, Destroy, Draw, Other. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | ExploderExplo | Objeto GameMaker; eventos fuente: Create, Other. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | ExploFreak | Objeto GameMaker; eventos fuente: Alarm, Collision_Player, Collision_Wall, Create, Destroy, Draw, Other. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | ExploGuardian | Objeto GameMaker; eventos fuente: Alarm, Create, Destroy, Draw, Other, Step. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | ExploguardianBullet | Objeto GameMaker; eventos fuente: Create. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | Explosion | Objeto GameMaker; eventos fuente: Alarm, Collision_Explosion, Collision_hitme, Collision_Wall, Create, Other. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | FastRat | Objeto GameMaker; eventos fuente: Alarm, Create, Destroy, Draw, Other. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | Feather | Objeto GameMaker; eventos fuente: Alarm, Collision_Wall, Create, Step. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | EnemyBullet1 | Objeto GameMaker; eventos fuente: Create. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | Fireball | Objeto GameMaker; eventos fuente: Create. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | FireBaller | Objeto GameMaker; eventos fuente: Alarm, Collision_Wall, Create, Destroy, Draw, Other. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | FiredMaggot | Objeto GameMaker; eventos fuente: Collision_enemy, Collision_Player, Collision_prop, Collision_Wall, Create, Other. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | FishBoost | Objeto GameMaker; eventos fuente: Create, Other. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | FlakBullet | Objeto GameMaker; eventos fuente: Alarm, Collision_Explosion, Collision_hitme, Collision_Wall, Create, Destroy, Step. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | Flame | Objeto GameMaker; eventos fuente: Collision_hitme, Collision_Wall, Create, Destroy, Other, Step. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | FlameBall | Objeto GameMaker; eventos fuente: Alarm, Collision_hitme, Collision_Wall, Create, Destroy, Step. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | FlameBurst | Objeto GameMaker; eventos fuente: Create, Other. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | FlameShell | Objeto GameMaker; eventos fuente: Alarm, Collision_hitme, Collision_Wall, Create, Destroy, Other, Step. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | FlameSound | Objeto GameMaker; eventos fuente: Create, Step. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | Flare | Objeto GameMaker; eventos fuente: Alarm, Collision_Wall, Create, Destroy, Draw, Other, Step. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | Floor | Objeto GameMaker; eventos fuente: Create. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | FloorExplo | Objeto GameMaker; eventos fuente: Create. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | FloorMaker | Objeto GameMaker; eventos fuente: Create, Step. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | FloorMiddle | Objeto GameMaker; eventos fuente: eventos de objeto por revisar. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | Freak | Objeto GameMaker; eventos fuente: Alarm, Create, Destroy, Draw, Other. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | FrogEgg | Objeto GameMaker; eventos fuente: Alarm, Create, Destroy. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | FrogQueen | Objeto GameMaker; eventos fuente: Alarm, Collision_ToxicGas, Collision_Wall, Create, Destroy, Draw, Other. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | FrogQueenDeath | Objeto GameMaker; eventos fuente: Create, Other. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | FXChestOpen | Objeto GameMaker; eventos fuente: Create, Other. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | GameCont | Objeto GameMaker; eventos fuente: CleanUp, Create, Draw, Other, Step. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | GameOver | Objeto GameMaker; eventos fuente: Create, Draw. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | GammaGuts | Objeto GameMaker; eventos fuente: Collision_enemy, Create, Draw, Other, Step. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | Gator | Objeto GameMaker; eventos fuente: Alarm, Create, Destroy, Draw, Other. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | GatorSmoke | Objeto GameMaker; eventos fuente: Alarm, Create, Destroy, Draw, Other. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | GenCont | Objeto GameMaker; eventos fuente: Alarm, Create, Destroy, Draw, Step. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | GiantAmmoChest | Objeto GameMaker; eventos fuente: Collision_Player, Collision_PortalShock, Create, Destroy, Step. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | GiantWeaponChest | Objeto GameMaker; eventos fuente: Collision_Player, Collision_PortalShock, Create, Destroy, Step. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | GoButton | Objeto GameMaker; eventos fuente: Alarm, Create, Draw, Mouse, Other. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | GoldBarrel | Objeto GameMaker; eventos fuente: Create. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | GoldChest | Objeto GameMaker; eventos fuente: Collision_Player, Collision_PortalShock, Create, Destroy. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | GoldScorpion | Objeto GameMaker; eventos fuente: Alarm, Collision_Wall, Create, Destroy, Draw, Other. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | GoldSnowTank | Objeto GameMaker; eventos fuente: Alarm, Create, Destroy, Draw, Other. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | GreenExplosion | Objeto GameMaker; eventos fuente: Create. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | GreenFlame | Objeto GameMaker; eventos fuente: Alarm, Create, Other. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | Grenade | Objeto GameMaker; eventos fuente: Alarm, Collision_Explosion, Collision_hitme, Collision_Wall, Create, Destroy, Draw, Other. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | GroundFlame | Objeto GameMaker; eventos fuente: Alarm, Create, Other. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | Grunt | Objeto GameMaker; eventos fuente: Alarm, Collision_Wall, Create, Destroy, Draw, Other. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | Guardian | Objeto GameMaker; eventos fuente: Alarm, Collision_Player, Collision_Wall, Create, Destroy, Draw, Other, Step. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | GuardianBullet | Objeto GameMaker; eventos fuente: Create, Other, Step. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | GuardianDeflect | Objeto GameMaker; eventos fuente: Collision_hitme, Collision_projectile, Collision_Wall, Create, Other. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | GuardianStatue | Objeto GameMaker; eventos fuente: Create, Destroy. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | GunGun | Objeto GameMaker; eventos fuente: Create, Other. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | Hammerhead | Objeto GameMaker; eventos fuente: Create, Other. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | HealFX | Objeto GameMaker; eventos fuente: Create, Other. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | HealthChest | Objeto GameMaker; eventos fuente: Collision_Player, Collision_PortalShock, Create, Destroy. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | HeavyBolt | Objeto GameMaker; eventos fuente: Create, Step. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | HeavyBullet | Objeto GameMaker; eventos fuente: Collision_hitme, Collision_Wall, Create, Other. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | HeavyBurst | Objeto GameMaker; eventos fuente: Other. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | HeavyGrenade | Objeto GameMaker; eventos fuente: Create, Destroy. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | HeavyShell | Objeto GameMaker; eventos fuente: eventos de objeto por revisar. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | HeavySlug | Objeto GameMaker; eventos fuente: Alarm, Collision_hitme, Collision_Wall, Create, Other, Step. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | hitme | Objeto GameMaker; eventos fuente: Create. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | HitWarning | Objeto GameMaker; eventos fuente: Other. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | HorrorBullet | Objeto GameMaker; eventos fuente: Alarm, Collision_hitme, Collision_projectile, Collision_Wall, Create, Destroy, Other. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | HostileHorror | Objeto GameMaker; eventos fuente: Alarm, Create, Destroy, Draw, Other. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | HPPickup | Objeto GameMaker; eventos fuente: Alarm, Collision_AmmoPickup, Collision_HPPickup, Collision_Player, Collision_Wall, Create, Step. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | Hydrant | Objeto GameMaker; eventos fuente: Create. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | HyperBurst | Objeto GameMaker; eventos fuente: Create, Other. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | HyperCrystal | Objeto GameMaker; eventos fuente: Alarm, Collision_enemy, Collision_Wall, Create, Destroy, Draw, Other. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | HyperGrenade | Objeto GameMaker; eventos fuente: Alarm, Collision_hitme, Create, Destroy. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | HyperSlug | Objeto GameMaker; eventos fuente: Alarm, Collision_hitme, Collision_Wall, Create, Other, Step. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | IceFlower | Objeto GameMaker; eventos fuente: Collision_WepPickup, Create, Step. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | IDPDBullet | Objeto GameMaker; eventos fuente: Create. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | IDPDBurst | Objeto GameMaker; eventos fuente: Create, Other. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | IDPDChest | Objeto GameMaker; eventos fuente: Collision_Player, Collision_PortalShock, Create, Destroy. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | IDPDPortalCharge | Objeto GameMaker; eventos fuente: Alarm, Create. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | IDPDRocket | Objeto GameMaker; eventos fuente: Alarm, Collision_Explosion, Collision_hitme, Collision_Wall, Create, Destroy, Step. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | IDPDSpawn | Objeto GameMaker; eventos fuente: Alarm, Create, Other, Step. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | ImpactWrists | Objeto GameMaker; eventos fuente: Create, Other. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | input_controller_object | Objeto GameMaker; eventos fuente: Create, Other, Step. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | Inspector | Objeto GameMaker; eventos fuente: Alarm, Create, Destroy, Draw, Other. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | InvisiWall | Objeto GameMaker; eventos fuente: Collision_Wall. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | InvLaserCrystal | Objeto GameMaker; eventos fuente: Alarm, Collision_Wall, Create, Destroy, Draw, Other. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | InvSpider | Objeto GameMaker; eventos fuente: Alarm, Collision_Wall, Create, Destroy, Draw, Other. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | IonBurst | Objeto GameMaker; eventos fuente: Create, Draw, Other. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | Jock | Objeto GameMaker; eventos fuente: Alarm, Create, Destroy, Draw, Other. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | JockRocket | Objeto GameMaker; eventos fuente: Create, Destroy. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | JoystickAttack | Objeto GameMaker; eventos fuente: Alarm, Create, Other. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | JoystickMove | Objeto GameMaker; eventos fuente: Create, Other. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | JungleAssassin | Objeto GameMaker; eventos fuente: Create, Destroy. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | JungleAssassinHide | Objeto GameMaker; eventos fuente: Create. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | JungleBandit | Objeto GameMaker; eventos fuente: Alarm, Create, Destroy, Draw, Other. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | JungleFly | Objeto GameMaker; eventos fuente: Alarm, Collision_Wall, Create, Destroy, Draw, Other. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | Laser | Objeto GameMaker; eventos fuente: Alarm, Collision_hitme, Create, Draw, Step. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | LaserBrain | Objeto GameMaker; eventos fuente: eventos de objeto por revisar. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | LaserCannon | Objeto GameMaker; eventos fuente: Alarm, Collision_hitme, Create, Step. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | LaserCharge | Objeto GameMaker; eventos fuente: Alarm, Create. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | LaserCrystal | Objeto GameMaker; eventos fuente: Alarm, Collision_Wall, Create, Destroy, Draw, Other. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | Last | Objeto GameMaker; eventos fuente: Alarm, Collision_Wall, Create, Destroy, Draw, Step. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | LastBall | Objeto GameMaker; eventos fuente: Create, Destroy, Other, Step. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | LastChair | Objeto GameMaker; eventos fuente: Alarm. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | LastCutscene | Objeto GameMaker; eventos fuente: Alarm, Create, Destroy, Draw, Step. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | LastDie | Objeto GameMaker; eventos fuente: Alarm, Create, Other. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | LastExecute | Objeto GameMaker; eventos fuente: Alarm, Create, Destroy. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | LastFire | Objeto GameMaker; eventos fuente: Create. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | LastIntro | Objeto GameMaker; eventos fuente: Alarm, Create, Destroy, Draw, Step. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | Leaderboards | Objeto GameMaker; eventos fuente: Alarm, Create, Draw, Gesture, Other, Step. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | LevCont | Objeto GameMaker; eventos fuente: Create, Destroy, Draw, Other, Step. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | LevelUp | Objeto GameMaker; eventos fuente: Alarm, Create, Other, Step. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | LHBouncer | Objeto GameMaker; eventos fuente: Collision_hitme, Collision_Wall, Create, Other, Step. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | LightBeam | Objeto GameMaker; eventos fuente: Create, Draw. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | Lightning | Objeto GameMaker; eventos fuente: Collision_hitme, Create, Draw, Other. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | LightningBall | Objeto GameMaker; eventos fuente: Alarm, Collision_hitme, Collision_Wall, Create, Destroy, Step. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | LightningCrystal | Objeto GameMaker; eventos fuente: Alarm, Collision_Wall, Create, Destroy, Draw, Other. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | LightningHit | Objeto GameMaker; eventos fuente: Create, Other. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | LightningSlash | Objeto GameMaker; eventos fuente: Collision_hitme, Create. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | LightningSpawn | Objeto GameMaker; eventos fuente: Create, Other. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | LilHunter | Objeto GameMaker; eventos fuente: Alarm, Create, Destroy, Draw, Other. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | LilHunterDie | Objeto GameMaker; eventos fuente: Alarm, Collision_Wall, Create, Destroy, Step. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | LilHunterFly | Objeto GameMaker; eventos fuente: Destroy, Draw, Other, Step. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | LogMenu | Objeto GameMaker; eventos fuente: Collision_prop, Create, Destroy. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | Logo | Objeto GameMaker; eventos fuente: Alarm, Create, Destroy, Draw, Mouse. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | Maggot | Objeto GameMaker; eventos fuente: Alarm, Collision_Wall, Create, Draw, Other. | adaptado | Port parcial etapa 1: Create/Step/Alarm/Collision_Wall/Draw/Destroy mapeados en `nt_gameplay.c`; valores y límites documentados en `ENEMIES_SOURCE_NOTES.md`. Compilado ARM, no probado por tests host/hardware; movimiento y frame animation son aproximaciones declaradas. |
| objeto | MaggotExplosion | Objeto GameMaker; eventos fuente: Alarm, Create, Other. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | MaggotSpawn | Objeto GameMaker; Collision_enemy/Create/Destroy/Draw/Other revisados en `ENEMIES_SOURCE_NOTES.md`; máscara por sprite y MaggotExplosion diferida. | adaptado | Extents ahora vienen de `sprMSpawnIdle` cuando `spriteMaskId=null`; burst de 6 hijos tras 2 ticks y sin crédito de baja. Test host PASS y `.3dsx` compila. Ángulo/RNG, desplazamiento solid, FX/animación y hardware siguen pendientes. |
| objeto | MainMenu | Objeto GameMaker; eventos fuente: eventos de objeto por revisar. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | MainMenuButton | Objeto GameMaker; eventos fuente: Create, Draw, Other, Step. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | MakeGame | Objeto GameMaker; eventos fuente: Alarm, Create, Draw, Other. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | MeatExplosion | Objeto GameMaker; eventos fuente: Collision_hitme, Collision_MeatExplosion, Collision_projectile, Create, Other. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | MeleeBandit | Objeto GameMaker; eventos fuente: Alarm, Collision_hitme, Create, Destroy, Draw, Other. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | MeleeFake | Objeto GameMaker; eventos fuente: Create, Destroy, Step. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | MeleeHitWall | Objeto GameMaker; eventos fuente: Create, Other. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | MeltDead | Objeto GameMaker; eventos fuente: Step. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | MeltGhost | Objeto GameMaker; eventos fuente: Alarm, Create, Other. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | MeltSplat | Objeto GameMaker; eventos fuente: Create. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | Menu | Objeto GameMaker; eventos fuente: Alarm, Create, Draw, Other, Step. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | MenuGen | Objeto GameMaker; eventos fuente: Alarm, Create, Step. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | MenuOptions | Objeto GameMaker; eventos fuente: Alarm, CleanUp, Create, Destroy, Draw, KeyPress, Other. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | Messenger | Objeto GameMaker; eventos fuente: Alarm, Create, Other, Step. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | Mimic | Objeto GameMaker; eventos fuente: Alarm, Collision_Wall, Create, Destroy, Draw, Other. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | MobileUI | Objeto GameMaker; eventos fuente: Create, Other, Step. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | Molefish | Objeto GameMaker; eventos fuente: Alarm, Create, Destroy, Draw, Other. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | Molesarge | Objeto GameMaker; eventos fuente: Alarm, Create, Destroy, Draw, Other. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | MomProjectile | Objeto GameMaker; eventos fuente: Collision_hitme, Collision_Wall, Create, Destroy, Step. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | MoneyPile | Objeto GameMaker; eventos fuente: Create, Destroy. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | MusCont | Objeto GameMaker; eventos fuente: Alarm, Create, Other, Step. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | MutantTube | Objeto GameMaker; eventos fuente: Create, Destroy. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | NadeBurst | Objeto GameMaker; eventos fuente: Create, Other. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | Necromancer | Objeto GameMaker; eventos fuente: Alarm, Create, Destroy, Draw, Other. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | NecroReviveArea | Objeto GameMaker; eventos fuente: Alarm, Collision_NecroReviveArea, Create. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | NewCarPlz | Objeto GameMaker; eventos fuente: Alarm, Create. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | NicknameInput | Objeto GameMaker; eventos fuente: Create. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | BonePile | Objeto GameMaker; eventos fuente: Collision_AmmoChest, Collision_WeaponChest, Create. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | Cactus | Objeto GameMaker; eventos fuente: Collision_AmmoChest, Collision_WeaponChest, Create. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | NightBonePile | Objeto GameMaker; eventos fuente: Collision_AmmoChest, Collision_WeaponChest, Create. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | NightCactus | Objeto GameMaker; eventos fuente: Collision_AmmoChest, Collision_CampChar, Collision_WeaponChest, Create. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | Nothing | Objeto GameMaker; eventos fuente: Alarm, Collision_prop, Collision_Wall, Create, Destroy, Draw, Other. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | Nothing2 | Objeto GameMaker; eventos fuente: Alarm, Create, Destroy, Draw, Other. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | Nothing2Appear | Objeto GameMaker; eventos fuente: Create, Other. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | Nothing2Corpse | Objeto GameMaker; eventos fuente: Create. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | Nothing2Death | Objeto GameMaker; eventos fuente: Alarm, Collision_Player, Create, Other, Step. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | NothingBeam | Objeto GameMaker; eventos fuente: Alarm, Collision_hitme, Create, Destroy, Draw, Step. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | NothingBeamChargeParticle | Objeto GameMaker; eventos fuente: Create, Other. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | NothingBeamHit | Objeto GameMaker; eventos fuente: Create, Other. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | NothingBeamParticle | Objeto GameMaker; eventos fuente: Alarm, Collision_Wall, Create, Other. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | NothingDeath | Objeto GameMaker; eventos fuente: Alarm, Create, Other, Step. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | NothingInactive | Objeto GameMaker; eventos fuente: Alarm, Collision_Player, Collision_projectile, Create, Draw, Other, Step. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | NothingPipes | Objeto GameMaker; eventos fuente: eventos de objeto por revisar. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | NothingSpiral | Objeto GameMaker; eventos fuente: Create, Draw, Step. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | NOWALLSHEREPLEASE | Objeto GameMaker; eventos fuente: eventos de objeto por revisar. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | Nuke | Objeto GameMaker; eventos fuente: Alarm, Collision_Explosion, Collision_hitme, Collision_Wall, Create, Destroy, Draw, Step. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | OasisBarrel | Objeto GameMaker; eventos fuente: Collision_AmmoChest, Collision_WeaponChest, Create. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | ParButton | Objeto GameMaker; eventos fuente: eventos de objeto por revisar. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | PauseButton | Objeto GameMaker; eventos fuente: Create, Draw, Other, Step. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | PauseImage | Objeto GameMaker; eventos fuente: Create, Draw. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | Pillar | Objeto GameMaker; eventos fuente: Collision_AmmoChest, Collision_WeaponChest, Create. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | Pipe | Objeto GameMaker; eventos fuente: Collision_AmmoChest, Collision_WeaponChest, Create. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | Pipe | Objeto GameMaker; eventos fuente: Collision_AmmoChest, Collision_WeaponChest, Create. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | PizzaBox | Objeto GameMaker; eventos fuente: Create, Destroy. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | PizzaEntrance | Objeto GameMaker; eventos fuente: Collision_Explosion, Create. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | PlantPot | Objeto GameMaker; eventos fuente: Create. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | PlasmaBall | Objeto GameMaker; eventos fuente: Collision_hitme, Collision_Wall, Create, Destroy, Other, Step. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | PlasmaBig | Objeto GameMaker; eventos fuente: Collision_hitme, Collision_Wall, Create, Destroy, Other, Step. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | PlasmaHuge | Objeto GameMaker; eventos fuente: Collision_hitme, Collision_Wall, Create, Destroy, Other, Step. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | PlasmaImpact | Objeto GameMaker; eventos fuente: Collision_hitme, Create, Other. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | PlasmaTrail | Objeto GameMaker; eventos fuente: Create, Other. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | PlayButton | Objeto GameMaker; eventos fuente: Create, Draw, Other, Step. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | Player | Objeto GameMaker; eventos fuente: Alarm, Collision_CarVenusFixed, Collision_enemy, Collision_IceFlower, Collision_InvisiWall, Collision_Player, Collision_prop, Collision_Van, Collision_Wall, Collision_WepPickup, Create, Destroy, Draw, Gesture, Keyboard, Other, Step. | adaptado | Solo hp Fish, daño por contacto Maggot, invulnerability lock y reinicio simple single-player están parcialmente mapeados; el resto de eventos permanece fuera. Build ARM; sin prueba host/hardware. |
| objeto | PopBurst | Objeto GameMaker; eventos fuente: Create, Other. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | PopoExplosion | Objeto GameMaker; eventos fuente: Collision_Explosion, Collision_projectile, Create. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | PopoFreak | Objeto GameMaker; eventos fuente: Alarm, Create, Destroy, Draw, Other. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | PopoNade | Objeto GameMaker; eventos fuente: Alarm, Create, Destroy, Step. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | PopoPlasma | Objeto GameMaker; eventos fuente: Create, Other, Step. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | PopoShield | Objeto GameMaker; eventos fuente: Alarm, Collision_hitme, Collision_projectile, Create, Draw, Other, Step. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | PopoSlug | Objeto GameMaker; eventos fuente: Collision_hitme, Collision_Wall, Create, Other, Step. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | PopupText | Objeto GameMaker; eventos fuente: Alarm, Collision_PopupText, Create, Draw. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | Portal | Objeto GameMaker; eventos fuente: Alarm, CleanUp, Collision_Player, Collision_Wall, Create, Other, Step. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | PortalClear | Objeto GameMaker; eventos fuente: Alarm, Collision_Wall, Create. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | PortalL | Objeto GameMaker; eventos fuente: Create, Step. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | PortalShock | Objeto GameMaker; eventos fuente: Alarm, Collision_prop, Create, Step. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | PortalStrike | Objeto GameMaker; eventos fuente: Alarm, Create, Draw, Other, Step. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | projectile | Objeto GameMaker; eventos fuente: Create, Destroy. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | projectileburst | Objeto GameMaker; eventos fuente: Alarm, Create, Other. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | prop | Objeto GameMaker; eventos fuente: Collision_Wall, Create, Destroy, Step. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | ProtoChest | Objeto GameMaker; eventos fuente: Collision_CrownPed, Collision_Player, Collision_Wall, Collision_WepPickup, Create, Other. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | ProtoStatue | Objeto GameMaker; eventos fuente: Collision_chestprop, Collision_ProtoStatue, Collision_Wall, Create, Destroy, Draw, Step. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | RabbitPaw | Objeto GameMaker; eventos fuente: Other, Step. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | Rad | Objeto GameMaker; eventos fuente: Alarm, Collision_HostileHorror, Collision_ProtoStatue, Collision_Wall, Create, Step. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | RadChest | Objeto GameMaker; eventos fuente: Collision_chestprop, Collision_Player, Collision_PortalShock, Create, Destroy, Step. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | RadChestBig | Objeto GameMaker; eventos fuente: Create. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | RadEat | Objeto GameMaker; eventos fuente: Other. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | RadMaggot | Objeto GameMaker; eventos fuente: Alarm, Collision_Barrel, Collision_Player, Collision_Wall, Create, Draw, Other. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | RadMaggotChest | Objeto GameMaker; eventos fuente: Create, Destroy. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | RadMaggotExplosion | Objeto GameMaker; eventos fuente: Alarm, Create, Other. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | RainDrop | Objeto GameMaker; eventos fuente: Create, Draw, Step. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | RainSplash | Objeto GameMaker; eventos fuente: Create, Other. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | Rat | Objeto GameMaker; eventos fuente: Alarm, Create, Draw, Other. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | Ratking | Objeto GameMaker; eventos fuente: Alarm, Collision_Wall, Create, Destroy, Draw, Other. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | RatkingRage | Objeto GameMaker; eventos fuente: Alarm, Collision_Wall, Destroy, Draw, Other. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | Raven | Objeto GameMaker; eventos fuente: Alarm, Create, Destroy, Draw, Other. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | RavenFly | Objeto GameMaker; eventos fuente: Alarm, Draw, Other, Step. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | RecycleGland | Objeto GameMaker; eventos fuente: Create, Other. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | ResourcepackManager | Objeto GameMaker; eventos fuente: Alarm, CleanUp, Create, Draw, Gesture, Other, Step. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | ResourcepackRestartMessage | Objeto GameMaker; eventos fuente: Create, Other. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | Revive | Objeto GameMaker; eventos fuente: Alarm, Collision_Player, Collision_Wall, Create, Other, Step. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | ReviveCircle | Objeto GameMaker; eventos fuente: Alarm, Create. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | ReviveFX | Objeto GameMaker; eventos fuente: Create, Other. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | RevivePopoFreak | Objeto GameMaker; eventos fuente: Alarm, Create. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | RhinoFreak | Objeto GameMaker; eventos fuente: Alarm, Create, Destroy, Draw, Other. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | RobotA | Objeto GameMaker; eventos fuente: eventos de objeto por revisar. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | RobotEat | Objeto GameMaker; eventos fuente: Create, Other, Step. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | Rocket | Objeto GameMaker; eventos fuente: Alarm, Collision_Explosion, Collision_hitme, Collision_Wall, Create, Destroy, Draw, Step. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | RogueAmmo | Objeto GameMaker; eventos fuente: Alarm, Collision_Player, Collision_RogueAmmo, Collision_Wall, Create, Step. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | RogueChest | Objeto GameMaker; eventos fuente: Collision_Player, Collision_PortalShock, Create, Destroy, Step. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | Salamander | Objeto GameMaker; eventos fuente: Alarm, Collision_Wall, Create, Destroy, Draw, Other. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | Sapling | Objeto GameMaker; eventos fuente: Alarm, Collision_enemy, Collision_Wall, Create, Destroy, Other, Step. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | SawBurst | Objeto GameMaker; eventos fuente: Create, Other. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | Scorch | Objeto GameMaker; eventos fuente: eventos de objeto por revisar. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | Scorchmark | Objeto GameMaker; eventos fuente: eventos de objeto por revisar. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | Scorpion | Objeto GameMaker; eventos fuente: Alarm, Collision_Wall, Create, Destroy, Draw, Other. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | ScorpionBulletHit | Objeto GameMaker; eventos fuente: Create, Other. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | ScrapBoss | Objeto GameMaker; eventos fuente: Alarm, Collision_Wall, Create, Destroy, Draw, Other. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | ScrapBossCorpse | Objeto GameMaker; eventos fuente: Create, Other. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | ScrapBossMissile | Objeto GameMaker; eventos fuente: Alarm, Collision_Wall, Create, Destroy, Draw, Other. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | Seeker | Objeto GameMaker; eventos fuente: Alarm, Collision_hitme, Collision_Wall, Create, Other, Step. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | SentryGun | Objeto GameMaker; eventos fuente: Alarm, Collision_Wall, Create, Destroy, Draw, Step. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | Server | Objeto GameMaker; eventos fuente: Collision_AmmoChest, Collision_WeaponChest, Create. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | Shank | Objeto GameMaker; eventos fuente: Create. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | SharpTeeth | Objeto GameMaker; eventos fuente: Create, Other, Step. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | Shell | Objeto GameMaker; eventos fuente: Alarm, Collision_Wall, Create. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | Shielder | Objeto GameMaker; eventos fuente: Alarm, Create, Destroy, Draw, Other. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | SitDown | Objeto GameMaker; eventos fuente: Alarm, Collision_Player, Create, Draw, Other, Step. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | SkillIcon | Objeto GameMaker; eventos fuente: Create, Draw, Mouse, Other. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | SkillText | Objeto GameMaker; eventos fuente: Alarm, Create, Step. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | Slash | Objeto GameMaker; eventos fuente: Collision_hitme, Collision_projectile, Collision_Wall, Create, Other. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | Slug | Objeto GameMaker; eventos fuente: Alarm, Collision_hitme, Collision_Wall, Create, Other, Step. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | SlugBurst | Objeto GameMaker; eventos fuente: Create, Other. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | SmallChestFade | Objeto GameMaker; eventos fuente: Create, Other. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | SmallChestPickup | Objeto GameMaker; eventos fuente: Create, Other. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | SmallExplosion | Objeto GameMaker; eventos fuente: Create. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | Pipe | Objeto GameMaker; eventos fuente: Create, Destroy. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | SmallGenerator | Objeto GameMaker; eventos fuente: Create, Destroy. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | SmallGrenade | Objeto GameMaker; eventos fuente: Alarm, Collision_Wall, Create, Destroy, Draw. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | Smoke | Objeto GameMaker; eventos fuente: Collision_TopSmall, Collision_Wall, Create, Step. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | Sniper | Objeto GameMaker; eventos fuente: Alarm, Collision_Wall, Create, Destroy, Draw, Other. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | SnowBot | Objeto GameMaker; eventos fuente: Alarm, Collision_Car, Create, Destroy, Draw, Other. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | SnowBotCar | Objeto GameMaker; eventos fuente: Alarm, Collision_Car, Destroy, Draw, Other. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | SnowFlake | Objeto GameMaker; eventos fuente: Create, Draw, Step. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | SnowFloor | Objeto GameMaker; eventos fuente: eventos de objeto por revisar. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | SnowMan | Objeto GameMaker; eventos fuente: Collision_AmmoChest, Collision_WeaponChest, Create, Destroy. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | SnowTank | Objeto GameMaker; eventos fuente: Alarm, Create, Destroy, Draw, Other. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | SnowTankExplode | Objeto GameMaker; eventos fuente: Alarm, Create. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | SodaCan | Objeto GameMaker; eventos fuente: Alarm, Collision_Wall, Create, Draw, Step. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | SodaMachine | Objeto GameMaker; eventos fuente: Create, Destroy. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | Spider | Objeto GameMaker; eventos fuente: Alarm, Collision_Wall, Create, Destroy, Draw, Other. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | Spiral | Objeto GameMaker; eventos fuente: Create, Step. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | SpiralCont | Objeto GameMaker; eventos fuente: CleanUp, Create, Destroy, Draw, Step. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | SpiralDebris | Objeto GameMaker; eventos fuente: Create, Step. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | SpiralStar | Objeto GameMaker; eventos fuente: Create, Step. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | Splinter | Objeto GameMaker; eventos fuente: Alarm, Collision_hitme, Collision_Wall, Create, Other, Step. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | SplinterBurst | Objeto GameMaker; eventos fuente: Create, Other. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | StatChar | Objeto GameMaker; eventos fuente: Create, Draw, Mouse. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | StreetLight | Objeto GameMaker; eventos fuente: Collision_AmmoChest, Collision_Car, Collision_StreetLight, Collision_WeaponChest, Create. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | StrongSpiritRefill | Objeto GameMaker; eventos fuente: Create, Other, Step. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | SubTopCont | Objeto GameMaker; eventos fuente: Alarm, Create, Draw. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | SuperFireBaller | Objeto GameMaker; eventos fuente: Alarm, Collision_Wall, Create, Destroy, Draw, Other. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | SuperFlakBullet | Objeto GameMaker; eventos fuente: Alarm, Collision_Explosion, Collision_hitme, Collision_Wall, Create, Destroy, Step. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | SuperFrog | Objeto GameMaker; eventos fuente: Alarm, Collision_hitme, Collision_Player, Collision_ToxicGas, Collision_Wall, Create, Destroy, Draw, Other. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | SuperMimic | Objeto GameMaker; eventos fuente: Alarm, Collision_Wall, Create, Destroy, Draw, Other. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | SwipeBombingTutorial | Objeto GameMaker; eventos fuente: Alarm, Create, Draw, Other, Step. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | Tangle | Objeto GameMaker; eventos fuente: Collision_enemy, Create, Destroy, Other. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | TangleSeed | Objeto GameMaker; eventos fuente: Collision_hitme, Collision_Wall, Create, Destroy, Other. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | TechnoMancer | Objeto GameMaker; eventos fuente: Alarm, Collision_BECOMETARGET, Collision_Wall, Create, Destroy, Draw, Other. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | Terminal | Objeto GameMaker; eventos fuente: Collision_AmmoChest, Collision_WeaponChest, Create. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | TestAutoPlayer | Objeto GameMaker; eventos fuente: Alarm, Create, Destroy, Other. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | TestCont | Objeto GameMaker; eventos fuente: Create, Other. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | TestDamageSources | Objeto GameMaker; eventos fuente: Create, Draw. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | TestHitIds | Objeto GameMaker; eventos fuente: Create, Other. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | TestWeapons | Objeto GameMaker; eventos fuente: Create, Other. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | Throne2Ball | Objeto GameMaker; eventos fuente: Create, Destroy, Step. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | ThroneStatue | Objeto GameMaker; eventos fuente: Collision_Nothing_old, Collision_PortalClear, Create, Destroy, Step. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | ThrowHit | Objeto GameMaker; eventos fuente: Create, Other. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | Tires | Objeto GameMaker; eventos fuente: Create. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | Top | Objeto GameMaker; eventos fuente: Create. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | TopCont | Objeto GameMaker; eventos fuente: Alarm, Create, Draw, Other, Step. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | TopDecalCave | Objeto GameMaker; eventos fuente: Create. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | TopDecalDesert | Objeto GameMaker; eventos fuente: Create. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | TopDecalNightDesert | Objeto GameMaker; eventos fuente: Create. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | TopDecalCave | Objeto GameMaker; eventos fuente: Create. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | TopDecalCity | Objeto GameMaker; eventos fuente: Create. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | TopDecalDesert | Objeto GameMaker; eventos fuente: Create. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | TopDecalNightDesert | Objeto GameMaker; eventos fuente: Create. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | TopDecalDesert | Objeto GameMaker; eventos fuente: Create. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | TopDecalCave | Objeto GameMaker; eventos fuente: Create. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | TopDecalCity | Objeto GameMaker; eventos fuente: Create. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | TopDecalDesert | Objeto GameMaker; eventos fuente: Create. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | TopDecalJungle | Objeto GameMaker; eventos fuente: Create. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | TopDecalNightDesert | Objeto GameMaker; eventos fuente: Create. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | TopDecalPalace | Objeto GameMaker; eventos fuente: Create. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | TopDecalDesert | Objeto GameMaker; eventos fuente: Create. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | TopDecalNightDesert | Objeto GameMaker; eventos fuente: Create. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | TopDecalCave | Objeto GameMaker; eventos fuente: Create. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | TopDecalCity | Objeto GameMaker; eventos fuente: Create. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | TopDecalDesert | Objeto GameMaker; eventos fuente: Create. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | TopDecalNightDesert | Objeto GameMaker; eventos fuente: Create. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | TopDecalPalace | Objeto GameMaker; eventos fuente: Create. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | TopDecalDesert | Objeto GameMaker; eventos fuente: Create, Destroy. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | TopDecalScrapyard | Objeto GameMaker; eventos fuente: Create, Destroy. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | TopDecalDesert | Objeto GameMaker; eventos fuente: Create. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | TopDecalSewers | Objeto GameMaker; eventos fuente: Create. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | TopPot | Objeto GameMaker; eventos fuente: Collision_FloorExplo, Collision_TopPot, Create, Destroy. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | TopSmall | Objeto GameMaker; eventos fuente: Collision_Floor, Collision_TopSmall, Create. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | Torch | Objeto GameMaker; eventos fuente: Create. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | ToxicBarrel | Objeto GameMaker; eventos fuente: Create, Destroy. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | ToxicBolt | Objeto GameMaker; eventos fuente: Alarm, Create, Destroy. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | ToxicGas | Objeto GameMaker; eventos fuente: Alarm, Collision_hitme, Collision_Wall, Create, Step. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | ToxicGrenade | Objeto GameMaker; eventos fuente: Create, Destroy. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | Trap | Objeto GameMaker; eventos fuente: Alarm, Create, Step. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | TrapFire | Objeto GameMaker; eventos fuente: Collision_hitme, Collision_Tangle, Collision_Wall, Create, Other. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | TrapScorchMark | Objeto GameMaker; eventos fuente: eventos de objeto por revisar. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | Tube | Objeto GameMaker; eventos fuente: Create. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | Turret | Objeto GameMaker; eventos fuente: Alarm, Collision_FloorExplo, Create, Destroy, Draw, Other. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | Turtle | Objeto GameMaker; eventos fuente: Alarm, Collision_Wall, Create, Destroy, Draw, Other. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | TutCont | Objeto GameMaker; eventos fuente: Alarm, Create, Draw, Other. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | TutorialTarget | Objeto GameMaker; eventos fuente: Alarm, Create, Destroy, Draw, Step. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | TV | Objeto GameMaker; eventos fuente: Alarm, Collision_CampChar, Collision_Campfire, Collision_Debris, Collision_NightCactus, Collision_Wall, Create, Draw. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | UberCont | Objeto GameMaker; eventos fuente: Alarm, CleanUp, Create, Draw, KeyPress, Other, Step. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | UltraBolt | Objeto GameMaker; eventos fuente: Collision_Wall, Create, Other, Step. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | UltraBullet | Objeto GameMaker; eventos fuente: Collision_hitme, Collision_Wall, Create, Other. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | UltraGrenade | Objeto GameMaker; eventos fuente: Alarm, Collision_hitme, Create, Destroy, Draw, Step. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | UltraIcon | Objeto GameMaker; eventos fuente: Create, Draw, Mouse, Other. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | UltraShell | Objeto GameMaker; eventos fuente: Collision_hitme, Create. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | UltraSlash | Objeto GameMaker; eventos fuente: Create. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | UnlockScreen | Objeto GameMaker; eventos fuente: Alarm, Create, Destroy, Mouse, Other, Step. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | Van | Objeto GameMaker; eventos fuente: Alarm, Collision_enemy, Collision_Wall, Create, Destroy, Draw, Other. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | VanSpawn | Objeto GameMaker; eventos fuente: Alarm, Create, Other, Step. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | VaultStatue | Objeto GameMaker; eventos fuente: Create, Destroy. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | VenuzAmmoSpawn | Objeto GameMaker; eventos fuente: Alarm, Create, Step. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | VenuzCarpet | Objeto GameMaker; eventos fuente: eventos de objeto por revisar. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | VenuzCouch | Objeto GameMaker; eventos fuente: Create, Step. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | VenuzTV | Objeto GameMaker; eventos fuente: Create, Destroy. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | VenuzWeaponSpawn | Objeto GameMaker; eventos fuente: Alarm, Create, Step. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | Vlambeer | Objeto GameMaker; eventos fuente: Alarm, Create, Draw. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | Wall | Objeto GameMaker; eventos fuente: Collision_Wall, Create. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | WantBoss | Objeto GameMaker; eventos fuente: Alarm, Create, Step. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | WantLH | Objeto GameMaker; eventos fuente: Alarm, Create. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | WantPopo | Objeto GameMaker; eventos fuente: Create, Step. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | WantRevivePopoFreak | Objeto GameMaker; eventos fuente: Alarm, Create. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | WantVan | Objeto GameMaker; eventos fuente: Create, Step. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | WaterMine | Objeto GameMaker; eventos fuente: Create, Destroy. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | WaterMineExplode | Objeto GameMaker; eventos fuente: Create, Destroy, Other, Step. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | WaterPlant | Objeto GameMaker; eventos fuente: Collision_AmmoChest, Collision_WeaponChest, Create. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | WaveBurst | Objeto GameMaker; eventos fuente: Create, Other. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | WeaponChest | Objeto GameMaker; eventos fuente: Collision_Player, Collision_PortalShock, Create, Destroy. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | WepMimic | Objeto GameMaker; eventos fuente: Alarm, Collision_Wall, Create, Destroy, Draw, Other. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | WepPickup | Objeto GameMaker; eventos fuente: Alarm, Collision_hitme, Collision_Portal, Collision_Wall, Collision_WepPickup, Create, Draw, Other, Step. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | WepstickAttack | Objeto GameMaker; eventos fuente: Create, Other. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | WepSwap | Objeto GameMaker; eventos fuente: Create, Other, Step. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | Wind | Objeto GameMaker; eventos fuente: Create, Other. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | WindNight | Objeto GameMaker; eventos fuente: Create, Other. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | Wolf | Objeto GameMaker; eventos fuente: Alarm, Collision_Wall, Create, Destroy, Draw, Other. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | Yeti | Objeto GameMaker; eventos fuente: Alarm, Create, Other, Step. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | YungCuz | Objeto GameMaker; eventos fuente: Alarm, Create, Other, Step. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | YungVenuzCouch | Objeto GameMaker; eventos fuente: Step. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | YVBoss | Objeto GameMaker; eventos fuente: Alarm, Create, Destroy, Draw, Step. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | YVBullet | Objeto GameMaker; eventos fuente: Collision_hitme, Collision_Wall, Create, Other. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| objeto | YVStatue | Objeto GameMaker; eventos fuente: Create. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | Android | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | angle_lerp | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | array_diff | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | array_random | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | assert | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | background_set_colour | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | base_convert | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | bit_check | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | buffer_peek_u32be | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | CustomMode | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | custom_sound_check | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | DebugStuff | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | directory_destroy_recursive | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | directory_move_files | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | directory_read | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | discard_custom_sounds | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | discard_custom_sprites | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | dll_check | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | draw_circle_part | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | draw_circle_width | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | draw_gamepad_button | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | draw_reset_font | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | draw_stat | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | draw_stat_header | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | draw_stat_sprite | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | draw_text_background | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | draw_text_bigname | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | draw_text_center | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | draw_text_nt | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | Extra_Functions | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | File | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | font_string_check_unsupported_chars | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | font_string_measure | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | get_nearest_touch | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | handle_console_command | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | Http | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | InputHandling | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_accessibility_global_cooldown_get | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_accessibility_global_cooldown_set | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_accessibility_global_toggle_get | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_accessibility_global_toggle_set | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_accessibility_verb_cooldown_get | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_accessibility_verb_cooldown_set | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_accessibility_verb_toggle_get | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_accessibility_verb_toggle_set | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_any_pressed | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_axis_threshold_get | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_axis_threshold_set | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_binding_empty | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_binding_gamepad_axis | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_binding_gamepad_button | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_binding_gamepad_get | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_binding_gamepad_set | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_binding_get | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_binding_get_icon | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_binding_get_name | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_binding_get_source_type | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_binding_get_verbs | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_binding_is_valid | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_binding_key | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_binding_mouse_button | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_binding_mouse_wheel_down | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_binding_mouse_wheel_up | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_binding_remove | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_binding_scan_abort | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_binding_scan_in_progress | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_binding_scan_params_clear | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_binding_scan_params_get | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_binding_scan_params_set | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_binding_scan_start | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_binding_scan_time_remaining | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_binding_set | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_binding_set_safe | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_binding_swap | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_binding_test_collisions | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_binding_threshold_get | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_binding_threshold_set | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_binding_virtual_button | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_check | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_check_double | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_check_double_pressed | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_check_double_released | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_check_long | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_check_long_pressed | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_check_long_released | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_check_opposing | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_check_opposing_pressed | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_check_opposing_repeat | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_check_pressed | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_check_press_last | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_check_press_most_recent | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_check_quick_pressed | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_check_quick_pressed_2d | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_check_released | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_check_repeat | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_chord_create | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_clear_momentary | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_color_get | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_color_reset | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_color_set | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_cursor_coord_space_get | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_cursor_coord_space_set | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_cursor_dx | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_cursor_dy | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_cursor_elastic_get | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_cursor_elastic_remove | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_cursor_elastic_set | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_cursor_gyro_enabled_get | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_cursor_gyro_enabled_set | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_cursor_gyro_params_get | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_cursor_gyro_params_set | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_cursor_inverted_get | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_cursor_inverted_set | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_cursor_limit_aabb | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_cursor_limit_boundary | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_cursor_limit_circle | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_cursor_limit_get | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_cursor_limit_remove | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_cursor_mouse_enabled_get | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_cursor_mouse_enabled_set | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_cursor_set | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_cursor_speed_get | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_cursor_speed_set | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_cursor_translate | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_cursor_x | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_cursor_y | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_debug_all_input | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_debug_player_input | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_direction | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_distance | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_gamepads_get_status | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_gamepad_any_pressed | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_gamepad_check | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_gamepad_check_pressed | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_gamepad_check_released | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_gamepad_constant_get_name | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_gamepad_delta | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_gamepad_get_description | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_gamepad_get_map | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_gamepad_get_type | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_gamepad_is_any_connected | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_gamepad_is_axis | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_gamepad_is_connected | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_gamepad_map_contains | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_gamepad_tester_get | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_gamepad_tester_set | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_gamepad_value | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_game_has_focus | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_held_time | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_held_time_released | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_hotswap_params_get | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_hotswap_params_set | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_icons | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_icons_gamepad | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_icons_keyboard_and_mouse | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_icon_empty | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_icon_not_a_binding | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_icon_touch | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_ignore_key_add | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_ignore_key_remove | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_is_analogue | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_is_virtual | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_join_is_finished | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_join_params_get | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_join_params_set | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_keyboard_check | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_keyboard_check_pressed | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_keyboard_check_released | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_keyboard_virtual_hide | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_keyboard_virtual_show | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_led_pattern_get | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_max_value | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_motion_data_get | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_mouse_capture_get | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_mouse_capture_set | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_mouse_check | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_mouse_check_pressed | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_mouse_check_released | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_mouse_coord_space_get | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_mouse_coord_space_set | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_mouse_dx | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_mouse_dy | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_mouse_in_bounds | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_mouse_moved | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_mouse_wheel_down | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_mouse_wheel_up | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_mouse_x | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_mouse_y | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_players_get_status | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_players_using_source | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_player_active_get | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_player_active_set | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_player_connected | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_player_connected_count | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_player_copy | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_player_disconnect | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_player_export | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_player_gamepad_type_override_get | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_player_gamepad_type_override_set | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_player_get_gamepad | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_player_get_gamepad_type | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_player_get_invalid_gamepad_bindings | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_player_ghost_get | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_player_ghost_set | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_player_import | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_player_reset | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_player_swap | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_player_using_gamepad | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_player_using_keyboard | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_player_using_mouse | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_player_using_touch | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_player_verify | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_profile_auto | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_profile_copy | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_profile_create | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_profile_destroy | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_profile_exists | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_profile_export | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_profile_get | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_profile_get_array | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_profile_import | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_profile_reset_bindings | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_profile_set | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_profile_verify | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_radial_sector | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_source_add | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_source_clear | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_source_detect_input | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_source_detect_new | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_source_get_array | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_source_is_available | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_source_mode_get | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_source_mode_set | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_source_set | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_source_share | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_source_using | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_system_export | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_system_import | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_system_reset | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_system_verify | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_trigger_effect_feedback | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_trigger_effect_get_pause | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_trigger_effect_get_state | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_trigger_effect_get_strength | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_trigger_effect_off | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_trigger_effect_set_pause | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_trigger_effect_set_strength | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_trigger_effect_vibration | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_trigger_effect_weapon | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_value | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_value_is_binding | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_verb_consume | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_verb_get_group | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_verb_get_icon | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_verb_groups_get | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_verb_group_active | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_verb_group_get_verbs | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_verb_group_is_active | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_verb_set | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_vibrate_adsr | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_vibrate_constant | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_vibrate_curve | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_vibrate_get_pause | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_vibrate_get_strength | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_vibrate_pulse | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_vibrate_set_pause | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_vibrate_set_strength | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_vibrate_stop | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_virtual_create | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_virtual_debug_draw | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_virtual_destroy_all | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_window_has_focus | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_x | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_xy | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | input_y | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | install_resourcepack | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | instance_create | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | instance_exists_var | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | instance_is | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | instance_random | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | isset | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | is_directional_ui | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | is_gamepad | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | is_keyboard | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | is_touch | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | Language | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | load_custom_generic_area_colors | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | load_custom_locales | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | load_custom_sounds | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | load_custom_sprites | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | load_resourcepacks | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | load_resourcepacks_from | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | loc | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | loc_fmt | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | loc_group | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | macros_gameplay | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | macros_general | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | motion_add_m | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | native_cursor_extras | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | NetworkUtils | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | object_get_depth | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | pastebin_post | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | PlayerInstance | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | print | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | print_error | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | random_spread | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | RectCompactor | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | Resourcepack | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | resourcepack_priority_sort | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | resourcepack_temp_cleanup | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | rng_choose | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | rng_float | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | rng_next_float | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | rng_next_int | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | rng_orandom | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | rng_range | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | room_set_view | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | save_delete_value | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | save_get_option | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | save_get_value | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | save_set_value | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | scrAchievements | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | scrAchievementUnlock | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | scrAmmoInit | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | scrAmountChangeString | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | scrArea | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | scrAreaGetMapName | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | scrBloodAmmoRefill | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | scrBoltTrail | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | scrBossIntro | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | scrBubblePopFX | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | scrBulletHitFX | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | scrBulletShotShellFX | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | scrCampfireMenuCreate | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | scrCanDrawCursor | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | scrCanInput | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | scrCheckAmmo | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | scrChestOpened | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | scrCleanupAreaInstances | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | scrCleanupSessionInstances | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | scrControlAutoSnare | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | scrCreateMobileControls | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | scrCrownCheck | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | scrCrowns | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | scrDarkness | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | scrDeathCauses | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | scrDecideSkill | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | scrDecideWep | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | scrDecideWepGold | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | scrDisableWallTop | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | scrDrawBloom | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | scrDrawCharStats | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | scrDrawClock | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | scrDrawCredits | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | scrDrawGameModeIndication | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | scrDrawGameOver | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | scrDrawMiscHUD | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | scrDrawMobileControls | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | scrDrawPlayerHUD | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | scrDrawRoadmap | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | scrDrawSidearts | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | scrDrawSpiral | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | scrDrawStats | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | scrDrawTooltip | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | scrDrop | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | scrEmpty | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | scrEnemyApplyCreationEffects | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | scrEraseProgress | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | scrExtraWepsInit | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | scrEyesTelekinesis | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | scrFire | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | scrFirstFrameAnim | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | scrFontAdd | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | scrFootSteps | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | scrFrogGasStat | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | scrFX | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | scrGameFreeze | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | scrGameIsDailyRun | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | scrGameIsGenerationScreen | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | scrGameIsLockState | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | scrGamepadUIControl | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | scrGamePause | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | scrGameRestart | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | scrGameSafemodeValidate | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | scrGenerateUID | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | scrGetPauseImage | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | scrHandleVolumeControl | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | scrInit | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | scrInitMenu | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | scrIniToJSON | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | scrInitStats | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | scrJoyAim | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | scrKeyboardHandleKeyPress | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | scrLetterbox | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | scrLevelUpScreenSubmit | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | scrLightningCreate | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | scrLoadoutMenuInit | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | scrMakeFloor | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | scrMakePauseButtons | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | scrMenuButtonName | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | scrMoveTopPots | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | scrOnBanditKill | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | scrOnBossKill | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | scrOnPopoKill | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | scrOptionsKeymaps | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | scrOptionsMenu | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | scrOptionsUpdate | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | scrPlayerCountBlood | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | scrPlayerCountRace | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | scrPlayerCreate | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | scrPlayerFindLocal | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | scrPlayerFiring | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | scrPlayerGetWeapons | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | scrPlayerGiveAmmo | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | scrPlayerGunReloadFX | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | scrPlayerHeal | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | scrPlayerProcTakeDamage | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | scrPlayerUncurse | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | scrPlayerUpdateBestRunStats | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | scrPlayerUpdateCuzAmmo | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | scrPopChests | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |

## Hito 4C — actualización tras revisión D/E

| Elemento | Estado | Evidencia/alcance |
|---|---|---|
| Crossbow base (tabla y disparo) | adaptado | Datos generados desde macros, scrWeapons y scrFire; básico disponible en la galería de armas. Falta fidelidad de colisiones/impacto y consola. |
| Grenade Launcher base | adaptado | Perfil/dibujo/disparo existen; pared/fuse/explosión no siguen aún todos los eventos Grenade GML. |
| Plasma Gun base | adaptado | Perfil, disparo y frame de atlas. Solo variante base; colisión y visual requieren más revisión. |
| Shovel base | adaptado | Perfil, tiro triple Slash, daño/spread generados y frame sprite; `scr_projectile_long_arms` y totalidad de colisiones pendientes. |
| Sprites base de armas/proyectiles añadidos | adaptado | Pipeline genera atlas y coordenadas; extracción indicó 0 placeholders en esta ejecución. Falta prueba Old 3DS. |
| Corrección orientación sprite arma enemiga | adaptado | Implementa escala por facing siguiendo Draw GML; regresión host + build final pendiente (no probado consola). |
| MeleeBandit weapon offset / warning / EnemySlash | adaptado | Offset inicial de Create extraído, wind-up cambia y restaura; slash usa sprSlash. Falta validación visual Old 3DS. |
| GoldScorpion 60 EnemyBullet2 en muerte | adaptado | `Destroy_0.gml:15-21`; pool estático con cola y test host. Cinco AcidStreak decorativos pendientes. |
| Sniper/Barrel muerte anclada | adaptado | Regression host evita mover corpses desde posición de muerte; no es prueba visual. |
| Selector Sprite Gallery + START vuelve al inicio | adaptado | Opción accesible desde menú previo; START restablece selector, sin cerrar proceso; etiqueta ES/EN. Falta consola. |
| `scrPopChests`, cofres normales/variantes | pendiente | Fuente revisada en `CHESTS_SOURCE_NOTES.md`; sin runtime/pool/atlas/pruebas. |
| Mimic, WepMimic, SuperMimic | pendiente | Fuente parcial revisada; padre/eventos, IA, assets y drops sin portar. |
| script | scrPopEnemies | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | scrPopProps | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | scrPopulate | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | scrPopupCreate | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | scrPowers | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | scrProjectPath | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | scrRaces | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | scrRadDrop | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | scrRavenLift | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | scrReal | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | scrRight | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | scrRngStatesInit | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | scrRngStatesReset | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | scrRunStart | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | scrSave | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | scrSavedataGetUsername | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | scrSavegame | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | scrSendDailyData | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | scrShadows | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | scrShowUnlockPopup | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | scrShowVirtualKeyboard | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | scrSkills | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | scrStickRegions | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | scrStrongSpiritRefill | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | scrSwapWeps | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | scrTarget | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | scrTargetIsVisible | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | scrTime | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | scrTips | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | scrTurnIntoSkeleton | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | scrUltras | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | scrUnlocks | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | scrValidateUsername | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | scrVolume | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | scrWalk | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | scrWallBreakSound | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | scrWallDestroy | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | scrWeaponPickupCreate | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | scrWeapons | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | scrWebhookEmoteIDs | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | scrWeeklyWeaponDecide | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | scrWindowOpenSecondary | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | scrYVCanPopPop | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | scr_can_hit | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | scr_check_enemies | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | scr_check_steamdeck | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | scr_create_debug_overlay_views | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | scr_damage_create | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | scr_debug_overlay_toggle | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | scr_hit | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | scr_is_authority | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | scr_keyboard_check_pressed | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | scr_network_attach_event_data | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | scr_network_handle_event | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | scr_network_instance | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | scr_projectile_create | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | scr_screenshake | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | scr_sound_pack | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | scr_string_sanitize | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | scr_string_try_parse_const | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | scr_test_is_active | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | scr_text | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | scr_weapon_get_type | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | scr_window_set_fullscreen | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | sleep | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | snd_is_playing | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | snd_play | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | snd_play_gun | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | snd_play_gun_big | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | snd_play_gun_small | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | snd_play_hit | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | snd_play_hit_big | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | snd_play_loop | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | snd_play_music | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | snd_play_pitch | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | snd_play_pitchvol | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | snd_stop | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | snd_stop_all | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | snd_track_position | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | sprite_strip_save | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | string_crc32 | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | string_extract | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | string_insert_wordwraps | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | string_is_real | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | string_lower_camel | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | string_pad_start | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | string_split_list | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | string_split_nodel | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | struct_keys | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | tb_api | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | unix_timestamp | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | url_encode | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | __background_get_colour_element | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | __background_set_element | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | __global_object_depths | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | __init_background | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | __init_d3d | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | __init_global | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | __init_view | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | __input_axis_is_directional | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | __input_binding_get_label | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | __input_class_binding | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | __input_class_chord_definition | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | __input_class_chord_state | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | __input_class_cursor | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | __input_class_gamepad | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | __input_class_gamepad_mapping | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | __input_class_gamepad_motion | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | __input_class_icon_category | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | __input_class_player | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | __input_class_source | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | __input_class_trigger_effect_feedback | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | __input_class_trigger_effect_off | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | __input_class_trigger_effect_vibration | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | __input_class_trigger_effect_weapon | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | __input_class_verb_state | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | __input_class_vibration_adsr | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | __input_class_vibration_constant | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | __input_class_vibration_curve | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | __input_class_vibration_pulse | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | __input_class_virtual | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | __input_clear_all | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | __input_config_cursor | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | __input_config_external_data | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | __input_config_gamepads | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | __input_config_general | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | __input_config_hotswap | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | __input_config_icons | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | __input_config_keyboard | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | __input_config_mouse | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | __input_config_multiplayer | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | __input_config_profiles | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | __input_config_touch | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | __input_config_verbs | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | __input_config_verb_behaviour | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | __input_config_verb_groups | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | __input_config_vibration | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | __input_csv_to_array | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | __input_define_gamepad_types | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | __input_ensure_unique_verb_name | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | __input_error | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | __input_exception_handler | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | __input_finalize_default_profiles | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | __input_finalize_verb_groups | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | __input_gamepad_find_in_sdl2_database | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | __input_gamepad_guid_parse | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | __input_gamepad_reset_color | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | __input_gamepad_set_blacklist | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | __input_gamepad_set_description | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | __input_gamepad_set_mapping | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | __input_gamepad_set_type | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | __input_gamepad_set_vid_pid | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | __input_gamepad_stop_trigger_effects | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | __input_gamepad_tester_build_gui | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | __input_gamepad_tester_destroy_gui | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | __input_gamepad_tester_init | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | __input_gamepad_tester_tick | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | __input_gamepad_type_swap_ab | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | __input_gamepad_value_internal | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | __input_get_previous_time | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | __input_get_time | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | __input_global | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | __input_hotswap_tick | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | __input_initialize | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | __input_keyboard_key | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | __input_key_get_char | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | __input_key_get_name | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | __input_key_is_ignored | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | __input_key_name_set | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | __input_load_blacklist_csv | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | __input_load_sdl2_from_file | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | __input_load_sdl2_from_string | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | __input_load_sdl2_from_string_internal | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | __input_load_type_csv | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | __input_macros | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | __input_mouse_button | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | __input_multiplayer_assignment_tick | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | __input_player_apply_trigger_effects | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | __input_player_tick_sources | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | __input_restart | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | __input_restart_get | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | __input_snap_to_json | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | __input_source_relinquish | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | __input_steam_apply_trigger_effect | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | __input_steam_handles_changed | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | __input_steam_type_set | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | __input_string_contains | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | __input_system_tick | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | __input_trace | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | __input_trace_loud | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | __input_transform_coordinate | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | __input_validate_macros | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | __input_virtual_player_set | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | __input_window_changed | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | __input_wrap_underflow | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | __view_get | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | __view_set | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| script | __view_set_internal | Función GML; revisar código, llamadas y equivalencia C/C++. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sala | romGame | Revisar instancias, capas, configuración y ciclo de sala. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sala | romInit | Revisar instancias, capas, configuración y ciclo de sala. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | mskAimAssist | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | mskBandit | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | mskBanditBoss | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | mskBigMaggot | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | mskBigRad | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | mskBolt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | mskBones | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | mskBullet1 | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | mskBullet2 | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | mskButtonAchievements | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | mskButtonAchievementsMax | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | mskCrown | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | mskCrownPed | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | mskDebris | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | mskDogGuardian | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | mskEnemyBullet1 | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | mskExploder | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | mskExploGuardian | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | mskExplosion | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | mskFireBaller | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | mskFlakBullet | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | mskFloor | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | mskFloorExplo | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | mskFloorMiddle | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | mskFreak | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | mskFrogEgg | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | mskFrogQueen | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | mskGammaGuts | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | mskGuardianBullet | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | mskGuardianIdle | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | mskHeavyBolt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | mskHyperCrystal | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | mskIcon | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | mskJock | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | mskLaser | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | mskLaserCrystal | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | mskLast | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | mskLilHunter | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | mskMaggot | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | mskMegaSlash | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | mskNone | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | mskNothing | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | mskNothing2 | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | mskNothingActive | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | mskNothingInactive | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | mskNuke | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | mskOldGuardianDeflect | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | mskPickup | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | mskPlasma | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | mskPlasmaImpact | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | mskPlayer | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | mskPlayerMenu | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | mskPopoExplo | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | mskPopup | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | mskPStat | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | mskRad | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | mskRat | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | mskReviveArea | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | mskScorpion | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | mskScrapBoss | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | mskScrapBossMissile | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | mskSeeker | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | mskShield | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | mskSlash | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | mskSlug | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | mskSmallExplosion | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | mskSnowBot | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | mskSnowTank | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | mskStreetLight | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | mskTechnoMancer | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | mskVan | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | mskVenuzTV | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | mskWall | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | mskWepPickup | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | shd16 | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | shd24 | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | shd32 | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | shd48 | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | shd64 | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | shd64B | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | shd96 | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprAchievementsMenuSeparator | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprAchievementSplash | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprAcidStreak | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprAllyAppear | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprAllyBullet | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprAllyBulletHit | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprAllyCAppear | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprAllyCDead | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprAllyCHurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprAllyCIdle | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprAllyCWalk | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprAllyDamage | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprAllyDead | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprAllyGun | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprAllyGunTB | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprAllyHurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprAllyIdle | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprAllyWalk | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprAmmo | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprAmmoChest | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprAmmoChestMystery | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprAmmoChestMysteryOpen | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprAmmoChestOpen | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprAmmoChestSteroids | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprAmmoChestSteroidsOpen | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprAmmoIcons | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprAmmoIconsWhite | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprAmmoPointer | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprAnchor | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprBigFlowerHurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprBigFlowerIdle | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprAnchorDead | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprAnchorHurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprAnchorIdle | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprBigFlowerHurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprBigFlowerIdle | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprAnchorHurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprAnchorIdle | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprBigFlowerHurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprBigFlowerIdle | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprARifle | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprAssassinNotice | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprAssaultSlugger | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprAttackDanger | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprAutoCrossbow | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprAutoFlameShotgun | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprAutoNadeShotgun | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprAutoShotgun | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprBackButton | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprBackFloor | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprBackFloor2 | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprBackFloorSmall | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprBanditBossDash | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprBanditBossDead | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprBanditBossFire | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprBanditBossGun | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprBanditBossHurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprBanditBossIdle | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprBanditBossStop | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprBanditBossTell | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprBanditBossWalk | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprBanditDead | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprBanditGun | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprBanditHurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprBanditIdle | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprBanditWalk | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprBarrel | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprBarrelDead | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprBarrelHurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprBazooka | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprBigDogExplode | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprBigFishDead | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprBigFishFire | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprBigFishHurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprBigFishIdle | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprBigFishWalk | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprBigFlowerDead | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprBigFlowerHurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprBigFlowerIdle | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprBigFlowerHurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprBigFlowerIdle | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprBigFlowerIdle | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprBigGenerator | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprBigGeneratorActivate | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprBigGeneratorDead | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprBigGeneratorHurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprBigGeneratorInactive | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprBigGuardianBullet | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprBigGuardianBulletSpawn | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprBigMaggotAppear | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprBigMaggotBurrow | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprBigMaggotDead | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprBigMaggotHurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprBigMaggotIdle | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprBigName | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprBigNameCentered | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprBigNameCenteredB | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprBigNameFont | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprBigPortal | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprBigPortalDisappear | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprBigPortalSpawn | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprBigPortrait | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprBigPortraitChickenHeadless | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprBigPortraitRebelBHooded | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprPortaitChickenHeadless | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprBigRad | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprBigSkull | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprBigSkullDead | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprBigSkullHurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprBigSkullOpen | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprBigSkullOpenHurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprBigTVDead | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprBigTVLines | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprBigTVOff | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprBigTVOn | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprBigTVTurnOn | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprBlackSword | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprBleedHUD | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprBloodBall | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprBloodCannon | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprBloodGamble | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprBloodGrenade | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprBloodHammer | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprBloodLust | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprBloodNader | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprBloodSlash | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprBloodStreak | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprBlueFlame | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprBlueFlameBig | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprBlueFlameBigDisappear | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprBlueFlameDisappear | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprBolt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprBoltGold | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprBoltIcon | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprBoltIconBG | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprBoltTrail | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprBone | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprBoneFish1Dead | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprBoneFish1Hurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprBoneFish1Idle | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprBoneFish1Walk | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprBonePileDead | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprBonePileHurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprBonePileIdle | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprBones | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprBossIntro | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprBossIntroBackLayer | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprBossName | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprBossNameSplat | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprBouncerBullet | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprBouncerShell | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprBouncerShotgun | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprBouncerSMG | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprBreath | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprBubble | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprBuffGatorDead | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprBuffGatorFlakCannon | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprBuffGatorHurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprBuffGatorIdle | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprBuffGatorWalk | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprBullet1 | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprBullet2 | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprBullet2Disappear | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprBulletHit | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprBulletIcon | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprBulletIconBG | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprBulletShell | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprBushDead | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprBushHurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprBushIdle | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprButtonAchievements | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprButtonDiscord | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprCactus | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprCactus2 | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprCactus2Dead | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprCactus2Hurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprCactus3 | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprCactus3Dead | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprCactus3Hurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprCactusB | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprCactusB2 | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprCactusB2Dead | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprCactusB2Hurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprCactusB3 | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprCactusB3Dead | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprCactusB3Hurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprCactusBDead | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprCactusBHurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprCactusDead | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprCactusHurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprCampfire | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprCampfireBear | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprCampfireOff | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprCarHurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprCarIdle | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprCarpet | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprCarThrown | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprCaveDecal | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprCaveSparkle | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprCharredGround | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprCharSelect | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprCharSelectLocked | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprCharSplat | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprCheatIndicatorHUD | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprCheeseDrip | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprChickenB | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprChickenFeather | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprChickenMenu | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprChickenMenuDeselect | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprChickenMenuSelect | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprChickenMenuSelected | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprChickenSwordLoadout | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprCigarette | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprClamChest | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprClamChestOpen | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprClockParts | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprClusterNade | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprClusterNader | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprCocoon | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprCocoonDead | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprCocoonHurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprConfetti | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprConfettiBall | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprContinuedRunIcon | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprCoopSkillIcon | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprCoral | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprCornerThing | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprCrabDead | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprCrabFire | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprCrabHurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprCrabIdle | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprCrabWalk | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprCredits | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprCreditsTeam | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprCrossbow | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprCrosshair | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprCrosshairBig | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprCrown10Idle | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprCrown10Walk | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprCrown11Idle | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprCrown11Walk | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprCrown12Idle | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprCrown12Walk | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprCrown13Idle | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprCrown13Walk | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprCrown1Idle | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprCrown1Walk | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprCrown2Idle | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprCrown2Walk | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprCrown3Idle | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprCrown3Walk | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprCrown4Idle | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprCrown4Walk | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprCrown5Idle | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprCrown5Walk | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprCrown6Idle | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprCrown6Walk | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprCrown7Idle | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprCrown7Walk | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprCrown8Idle | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprCrown8Walk | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprCrown9Idle | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprCrown9Walk | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprCrownGuardianAppear | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprCrownGuardianDead | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprCrownGuardianDisappear | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprCrownGuardianFire | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprCrownGuardianHurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprCrownGuardianIdle | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprCrownLight | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprCrownPedClose | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprCrownPedIdle | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprCrownSelect | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprCrystalMenu | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprCrystalMenuDeselect | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprCrystalMenuSelect | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprCrystalMenuSelected | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprCrystalProp | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprCrystalPropDead | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprCrystalPropHurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprCrystalShieldBIdleBack | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprShieldIdleBack | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprShieldIdleFront | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprCrystalShieldBIdleFront | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprShieldIdleFront | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprCrystalShieldBWalkBack | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprShieldIdleBack | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprShieldIdleFront | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprShieldWalkBack | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprCrystalShieldBWalkFront | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprShieldIdleFront | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprShieldWalkFront | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprCrystalShieldCIdleBack | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprCrystalShieldCIdleFront | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprCrystalShieldCWalkBack | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprCrystalShieldCWalkFront | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprCrystalShieldIdleBack | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprShieldIdleFront | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprCrystalShieldIdleFront | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprCrystalShieldWalkBack | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprShieldIdleBack | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprShieldIdleFront | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprCrystalShieldWalkFront | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprShieldIdleFront | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprCrystTrail | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprCrystTrailB | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprCrystTrailC | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprCurse | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprCursedAmmo | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprCursedChest | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprCursedChestBig | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprCursedChestBigOpen | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprCursedChestOpen | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprCursedChestSteroidsUltra | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprCursedChestSteroidsUltraOpen | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprCustomIcon | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprCustomModeWeaponDefault | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprCustomModeWeaponNo | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprCustomModeWeaponSplat | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprCustomModeWeaponYes | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprCuzAmmoHUD | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprCuzAmmoHUDU | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprCuzCry | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprCuzHorn | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprCuzIdle | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprCuzInteract | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprCuzInteractFrom | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprCuzInteractTo | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprCuzMenu | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprCuzMenuDeselect | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprCuzMenuSelect | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprCuzMenuSelected | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprCuzTear | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprCuzTearHit | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprDailyArrow | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprDailyArrowSplat | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprDailyHistorySplat | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprDailyIcon | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprDailyLoad | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprDailySplat | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprDailyText | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprDebris0 | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprDebris1 | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprDebris100 | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprDebris101 | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprDebris102 | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprDebris103 | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprDebris104 | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprDebris105 | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprDebris106 | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprDebris107 | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprDebris2 | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprDebris3 | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprDebris4 | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprDebris5 | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprDebris6 | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprDebris7 | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprDefault | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprDeflect | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprDesertTopDecal | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprDeskDead | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprDeskDebris | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprDeskEmpty | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprDeskIdle | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprDeskIdleTrans | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprDeskIdleTurn | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprDeskIdleWait | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprDetail0 | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprDetail1 | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprDetail101 | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprDetail102 | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprDetail104 | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprDetail2 | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprDetail3 | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprDetail4 | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprDetail5 | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprDetail6 | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprDevastator | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprDisc | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprDiscBounce | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprDiscDisappear | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprDiscGun | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprDiscTrail | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprDogGuardianCharge | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprDogGuardianDead | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprDogGuardianHurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprDogGuardianJumpUp | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprDogGuardianLand | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprDogGuardianWalk | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprDoubleFlameShotgun | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprDoubleMinigun | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprDragon | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprDrip | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprDust | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprDustOLD | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprEatBigRad | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprEatBigRadPlut | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprEatRad | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprEatRadPlut | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprEBullet3 | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprEBullet3Disappear | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprEFlak | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprEFlakHit | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprEggplant | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprEGIconHUD | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprEGSkillIcon | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprElectricGuitar | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprEliteGruntDead | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprEliteGruntFlame | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprEliteGruntFlameStop | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprEliteGruntHurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprEliteGruntIdle | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprEliteGruntWalk | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprEliteInspectorDead | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprEliteInspectorHurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprEliteInspectorIdle | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprEliteInspectorWalk | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprElitePopoGun | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprEliteShielderDead | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprEliteShielderHurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprEliteShielderIdle | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprEliteShielderShieldAppear | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprEliteShielderShieldDisappear | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprEliteShielderWalk | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprEnemyBullet1 | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprEnemyBullet4 | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprEnemyBulletHit | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprEnemyHorrorDead | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprEnemyHorrorHurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprEnemyHorrorIdle | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprEnemyHorrorWalk | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprEnemyLaser | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprEnemyLaserEnd | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprEnemyLaserStart | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprEnemyLightning | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprEnergyBaton | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprEnergyHammer | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprEnergyIcon | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprEnergyIconBG | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprEnergyScrewDriver | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprEnergyShank | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprEnergySlash | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprEnergySword | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprEPickup | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprEraser | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprExpBar | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprExpBarLevel | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprExplain | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprExploderDead | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprExploderExplo | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprExploderHurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprExploderIdle | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprExploderWalk | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprExploFreakDead | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprExploFreakHurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprExploFreakIdle | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprExploFreakWalk | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprExploGuardianCharge | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprExploGuardianChargeHurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprExploGuardianDead | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprExploGuardianFire | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprExploGuardianHurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprExploGuardianIdle | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprExploIcon | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprExploIconBG | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprExplosion | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprExtraFeetDust | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprEyesB | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprEyesMenu | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprEyesMenuDeselect | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprEyesMenuSelect | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprEyesMenuSelected | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprFaintedBar | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprFastRatDead | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprFastRatHurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprFastRatIdle | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprFastRatWalk | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprFireBall | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprFireBallerDead | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprFireBallerFire | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprFireBallerHurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprFireBallerIdle | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprFireBallHit | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprFiredMaggot | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprFireLilHunter | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprFireShell | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprFishBoost | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprFishMenu | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprFishMenuDeselect | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprFishMenuSelect | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprFishMenuSelected | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprFlakBullet | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprFlakCannon | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprFlameBall | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprFlameCannon | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprFlameShotgun | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprFlameThrower | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprFlare | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprFlareGun | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprFloor0 | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprFloor0Explo | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprFloor1 | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprFloor100 | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprFloor100B | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprFloor100Explo | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprFloor100Story1 | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprFloor100Story2 | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprFloor100Story3 | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprFloor100Story4 | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprFloor101 | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprFloor101B | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprFloor101Explo | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprFloor102 | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprFloor102B | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprFloor102BBloom | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprFloor102Explo | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprFloor103 | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprFloor103B | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprFloor103Explo | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprFloor104 | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprFloor104B | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprFloor104Explo | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprFloor105 | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprFloor105B | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprFloor105Explo | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprFloor106 | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprFloor106B | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprFloor106Explo | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprFloor107 | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprFloor107B | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprFloor107Explo | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprFloor1B | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprFloor1Explo | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprFloor2 | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprFloor2B | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprFloor2BBloom | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprFloor2Explo | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprFloor3 | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprFloor3B | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprFloor3Explo | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprFloor4 | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprFloor4B | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprFloor4Explo | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprFloor5 | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprFloor5B | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprFloor5Explo | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprFloor6 | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprFloor6B | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprFloor6Explo | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprFloor7 | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprFloor7B | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprFloor7Explo | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprFloorMiddle | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprFog102 | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprFog2 | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprFreak1Dead | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprFreak1Hurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprFreak1Idle | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprFreak1Walk | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprFrogBlaster | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprFrogEgg | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprFrogEggDead | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprFrogEggHurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprFrogEggSpawn | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprFrogHeal | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprFrogQueenBall | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprFrogQueenDead | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprFrogQueenDying | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprFrogQueenFire | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprFrogQueenHurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprFrogQueenIdle | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprFrogQueenWalk | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprFrozenCar | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprFrozenCarHurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprFrozenCarThrown | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprFXChestOpen | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprGameOverCenterSplat | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprGameOverResult | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprGammaBlast | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprGammaGuts | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprGatlingBazooka | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprGatlingSlugger | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprGatorDead | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprGatorHurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprGatorIdle | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprGatorIdleSmoke | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprGatorSmoke | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprGatorWalk | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprGeneralStats | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprGiantAmmoChest | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprGiantAmmoChestOpen | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprGiantWepChest | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprGiantWepChestOpen | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprGo | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprGoButton | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprGoButtonSymbolic | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprGoldARifle | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprGoldAssaultRifleLoadout | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprGoldBarrel | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprGoldBarrelDead | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprGoldBarrelHurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprGoldBazooka | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprGoldBazookaLoadout | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprGoldChest | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprGoldChestOpen | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprGoldCrossbow | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprGoldCrossbowLoadout | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprGoldDisc | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprGoldDiscgun | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprGoldDiscgunLoadout | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprGoldFrogBlaster | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprGoldGrenade | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprGoldGrenadeLauncherLoadout | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprGoldLaserGun | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprGoldLaserPistolLoadout | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprGoldMachinegun | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprGoldMachinegunLoadout | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprGoldMinigun | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprGoldNader | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprGoldNuke | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprGoldNukeLauncher | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprGoldNukeLauncherLoadout | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprGoldPlasmaGun | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprGoldPlasmaGunLoadout | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprGoldRevolver | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprGoldRevolverLoadout | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprGoldRocket | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprGoldScorpionDead | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprGoldScorpionFire | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprGoldScorpionHurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprGoldScorpionIdle | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprGoldScorpionWalk | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprGoldScrewdriver | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprGoldScrewdriverLoadout | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprGoldShotgun | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprGoldShotgunLoadout | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprGoldSlugger | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprGoldSluggerLoadout | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprGoldSplinterGun | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprGoldSplintergunLoadout | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprGoldTankDead | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprGoldTankExplode | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprGoldTankHurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprGoldTankIdle | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprGoldTankWalk | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprGoldToxicGunLoadout | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprGoldWrench | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprGoldWrenchLoadout | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprGreenExplosion | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprGreenFlame | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprGreenFlameBig | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprGreenFlameBigDisappear | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprGreenFlameDisappear | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprGrenade | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprGroundFlame | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprGroundFlameBig | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprGroundFlameBigDisappear | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprGroundFlameDisappear | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprGruntDead | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprGruntHurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprGruntIdle | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprGruntWalk | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprGuardianAppear | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprGuardianBullet | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprGuardianBulletHit | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprGuardianBulletSpawn | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprGuardianDead | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprGuardianDisappear | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprGuardianFire | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprGuardianHurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprGuardianIdle | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprGuitar | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprGunGun | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprGunGunFire | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprGunWarrant | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprGunWarrantDisappear | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprHammer | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprHammerHead | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprHammerHeadNear | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprHealFX | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprHealthBar | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprHealthChest | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprHealthChestOpen | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprHealthFill | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprHeavyARifle | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprHeavyAutoCrossbow | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprHeavyBolt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprHeavyBullet | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprHeavyBulletHit | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprHeavyCrossbow | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprHeavyEnergySlash | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprHeavyMachinegun | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprHeavyNade | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprHeavyNader | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprHeavyRevolver | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprHeavyShell | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprHeavySlash | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprHeavySlug | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprHeavySlugDisappear | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprHeavySlugger | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprHeavySlugHit | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprHeavySplinterGun | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprHorrorBBullet | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprHorrorBullet | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprHorrorBulletHitC | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprHorrorCBullet | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprHorrorHit | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprHorrorHitB | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprHorrorMenu | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprHorrorMenuDeselect | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprHorrorMenuSelect | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprHorrorMenuSelected | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprHorrorTB | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprHP | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprHydrant | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprHydrantDead | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprHydrantHurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprHyperCrystalDead | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprHyperCrystalHurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprHyperCrystalIdle | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprHyperCrystalShard | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprHyperLauncher | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprHyperRifle | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprHyperSlugDisappear | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprHyperSlugger | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprIceDecal | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprIceFlowerDead | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprIceFlowerHurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprIceFlowerIdle | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprIcicle | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprIcicleDead | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprIcicleHurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprIDPDBullet | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprIDPDBulletHit | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprIDPDChest | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprIDPDChestOpen | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprIDPDPortalCharge | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprIDPDPortalClose | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprIDPDPortalStart | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprImpactWrists | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprIncinerator | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprInspectorControl | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprInspectorDead | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprInspectorHurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprInspectorIdle | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprInspectorWalk | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprInvCaveDecal | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprInvLaserCrystalDead | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprInvLaserCrystalFire | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprInvLaserCrystalHurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprInvLaserCrystalIdle | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprInvSpiderDead | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprInvSpiderHurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprInvSpiderIdle | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprInvSpiderWalk | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprIonCannon | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprJackHammer | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprJockDead | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprJockFire | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprJockHurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprJockIdle | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprJockRocket | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprJockWalk | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprJungleAssassinDead | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprJungleAssassinHide | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprJungleAssassinHurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprJungleAssassinIdle | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprJungleAssassinWalk | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprJungleBanditDead | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprJungleBanditGun | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprJungleBanditHurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprJungleBanditIdle | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprJungleBanditWalk | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprJungleDecal | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprJungleFlyDead | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprJungleFlyHurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprJungleFlyIdle | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprJungleFlyWalk | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprKey | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprKeySmall | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprKilledBySplat | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprKilledByThrone | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprKilledByThrone2 | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprKillsIcon | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprLaser | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprLaserBrain | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprLaserCannon | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprLaserCharge | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprLaserCrystalDead | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprLaserCrystalFire | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprLaserCrystalHurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprLaserCrystalIdle | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprLaserEnd | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprLaserGun | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprLaserMinigun | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprLaserRifle | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprLaserSight | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprLaserSightDark | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprLaserSightPlayer | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprLaserStart | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprLastBall | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprLastCampfire | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprLastChair | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprLastDash | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprLastDashEnd | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprLastDashStart | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprLastDeath | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprLastDeathCollapse | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprLastDeathShot | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprLastDeathWait | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprLastHurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprLastIdle | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprLastSit | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprLastSpin | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprLastWarpIn | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprLastWarpOut | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprLeaf | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprLetterbox | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprLevelUltraText | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprLevelUp | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprLevelUpText | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprLHBouncer | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprLightBeam | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprLightBeamVault | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprLightning | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprLightningBall | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprLightningCannon | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprLightningCrystalDead | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprLightningCrystalFire | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprLightningCrystalHurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprLightningCrystalIdle | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprLightningDeath | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprLightningHammer | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprLightningHit | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprLightningPistol | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprLightningRifle | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprLightningShotgun | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprLightningSlash | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprLightningSMG | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprLightningSpawn | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprLilHunter | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprLilHunterDead | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprLilHunterGun | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprLilHunterHurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprLilHunterLand | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprLilHunterLandEnd | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprLilHunterLift | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprLilHunterLiftStart | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprLilHunterWalk | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprLoadoutArrow | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprLoadoutCrown | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprLoadoutOpen | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprLoadoutSkin | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprLoadoutSkinLocked | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprLoadoutSplat | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprLockedLoadoutCrown | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprLogMenu | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprLogo | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprLogoGlow | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprLuckyShot | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMachinegun | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMaggotDead | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMaggotHurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMaggotIdle | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMainMenuButtons | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMainMenuSplat | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMap | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMapCrown | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMapDot | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMapDotOut | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMapIcon | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMapIconChickenHeadless | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMapIconRebelBHooded | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMeatExplosion | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMegaSlash | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMeleeDead | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMeleeFake | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMeleeHitWall | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMeleeHurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMeleeIdle | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMeleeWalk | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMeltGhost | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMeltingMenu | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMeltingMenuDeselect | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMeltingMenuSelect | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMeltingMenuSelected | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMeltSplat | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMeltSplatBig | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMenuPointer | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMessengerIdle | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMessengerSigh | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMessengerWalk | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMimicDead | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMimicFire | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMimicHurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMimicIdle | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMimicTell | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMindPower | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMindPowerTB | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMinigun | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMininade | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMobileControlAbility | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMobileControlCorners | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMobileControlCornersSmaller | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMobileControlCrosshair | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMobileControlJoystick | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMobilePauseButton | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMobilePickup | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMobileVolumeControl | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMobileVolumeControlRU | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMolefishDead | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMolefishGun | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMolefishHurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMolefishIdle | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMolefishWalk | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMolesargeDead | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMolesargeGun | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMolesargeHurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMolesargeIdle | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMolesargeWalk | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMoney | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMoneyPile | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMoneyPileDead | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMoneyPileHurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMSpawnChrg | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMSpawnDead | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMSpawnHurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMSpawnIdle | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant10BDead | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant10BGoSit | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant10BHurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant10BIdle | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant10BSit | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant10BWalk | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant10CDead | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant10CHurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant10CIdle | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant10CWalk | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant10DDead | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant10Dead | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant10DGoSit | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant10DHurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant10DIdle | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant10DSit | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant10DWalk | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant10GoSit | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant10Hurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant10Idle | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant10Revive | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant10Sit | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant10Walk | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant11BDead | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant11BGoSit | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant11BHurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant11BIdle | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant11BSit | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant11BWalk | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant11CDead | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant11CGoSit | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant11CHurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant11CIdle | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant11CSit | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant11CWalk | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant11Dead | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant11GoSit | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant11Hurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant11Idle | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant11Revive | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant11Sit | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant11Walk | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant12BDead | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant12BGoSit | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant12BHurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant12BIdle | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant12BSit | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant12BWalk | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant12CDead | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant12CGoSit | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant12CHurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant12CIdle | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant12CSit | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant12CWalk | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant12Dead | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant12GoSit | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant12Hurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant12Idle | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant12Revive | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant12Sit | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant12Walk | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant14BDead | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant14BGoSit | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant14BHurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant14BIdle | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant14BSit | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant14BWalk | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant14Dead | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant14GoSit | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant14Hurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant14Idle | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant14Revive | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant14Sit | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant14Walk | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant15Dead | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant15GoSit | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant15Hurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant15Idle | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant15Revive | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant15Sit | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant15Walk | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant16BCry | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant16BDead | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant16BGoSit | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant16BHurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant16BIdle | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant16BSit | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant16BWalk | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant16CCry | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant16CDead | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant16CGoSit | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant16CHurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant16CIdle | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant16Cry | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant16CSit | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant16CWalk | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant16Dead | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant16GoSit | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant16Hurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant16Idle | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant16Revive | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant16Sit | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant16Walk | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant1BDead | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant1BGoSit | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant1BHurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant1BIdle | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant1BSit | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant1BWalk | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant1CDead | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant1CGoSit | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant1CHurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant1CIdle | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant1CSit | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant1CWalk | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant1Dead | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant1GoSit | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant1Hurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant1Idle | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant1Revive | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant1Sit | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant1Walk | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant2BDead | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant2BGoSit | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant2BHurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant2BIdle | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant2BSit | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant2BWalk | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant2CDead | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant2CGoSit | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant2CHurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant2CIdle | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant2CSit | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant2CWalk | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant2Dead | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant2GoSit | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant2Hurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant2Idle | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant2Revive | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant2Sit | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant2Walk | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant3BDead | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant3BGoSit | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant3BHurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant3BIdle | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant3BSit | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant3BWalk | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant3CDead | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant3CGoSit | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant3CHurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant3CIdle | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant3CSit | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant3CWalk | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant3Dead | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant3GoSit | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant3Hurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant3Idle | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant3Revive | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant3Sit | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant3Walk | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant4BDead | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant4BGoSit | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant4BHurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant4BIdle | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant4BSit | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant4BWalk | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant4CDead | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant4CGoSit | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant4CHurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant4CIdle | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant4CSit | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant4CWalk | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant4Dead | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant4GoSit | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant4Hurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant4Idle | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant4Revive | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant4Sit | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant4Walk | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant5BDead | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant5BGoSit | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant5BHurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant5BIdle | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant5BSit | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant5BWalk | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant5CDead | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant5CGoSit | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant5CHurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant5CIdle | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant5CSit | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant5CWalk | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant5Dead | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant5GoSit | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant5Hurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant5Idle | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant5Revive | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant5Sit | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant5Walk | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant6BDead | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant6BGoSit | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant6BHurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant6BIdle | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant6BSit | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant6BWalk | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant6CDead | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant6CGoSit | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant6CHurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant6CIdle | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant6CSit | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant6CWalk | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant6Dead | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant6GoSit | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant6Hurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant6Idle | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant6Revive | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant6Sit | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant6Walk | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant7BDead | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant7BGoSit | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant7BHurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant7BIdle | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant7BSit | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant7BWalk | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant7CDead | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant7CGoSit | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant7CHurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant7CIdle | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant7CSit | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant7CWalk | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant7Dead | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant7GoSit | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant7Hurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant7Idle | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant7Revive | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant7Sit | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant7Walk | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant8BDead | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant8BGoSit | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant8BHurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant8BIdle | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant8BSit | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant8BWalk | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant8CDead | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant8CGoSit | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant8CHurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant8CIdle | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant8CSit | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant8CWalk | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant8DDead | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant8Dead | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant8DGoSit | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant8DHurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant8DIdle | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant8DSit | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant8DWalk | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant8GoSit | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant8Hurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant8Idle | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant8Revive | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant8Sit | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant8Walk | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant9BGoSit | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant9BHeadHurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant9BHeadIdle | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant9BHurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant9BIdle | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant9BSit | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant9BWalk | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant9CDead | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant9CGoSit | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant9CHeadHurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant9CHeadIdle | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant9CHeadlessGoSit | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant9CHeadlessHurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant9CHeadlessIdle | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant9CHeadlessRun | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant9CHeadlessSit | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant9CHeadlessWalk | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant9CHurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant9CIdle | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant9CRun | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant9CSit | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant9CWalk | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant9Dead | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant9GoSit | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant9HeadHurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant9HeadIdle | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant9HeadlessGoSit | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant9HeadlessHurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant9HeadlessIdle | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant9HeadlessRun | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant9HeadlessSit | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant9HeadlessWalk | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant9Hurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant9Idle | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant9Revive | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant9Run | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant9Sit | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutant9Walk | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutantTube | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutantTubeDead | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutantTubeHurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprMutationSplat | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprNader | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprNadeRifle | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprNadeShotgun | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprNecrogun | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprNecromancerDead | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprNecromancerHurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprNecromancerIdle | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprNecromancerWalk | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprNecroRevive | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprNecroReviveArea | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprNew | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprNewsStand | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprNewsStandDead | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprNewsStandHurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprBonePileIdle | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprNightBonePileDead | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprNightBonePileHurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprNightBonePileIdle | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprBonePileIdle | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprNightBonePileHurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprNightBonePileIdle | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprBonePileIdle | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprNightBonePileIdle | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprNightBones | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprNightCactus | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprNightCactus2 | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprNightCactus2Dead | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprNightCactus2Hurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprNightCactus3 | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprNightCactus3Dead | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprNightCactus3Hurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprNightCactusDead | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprNightCactusHurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprNightDesertTopDecal | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprNomutsLevel | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprNothing2Appear | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprNothing2Death | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprNothing2Hurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprNothing2Idle | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprNothing2Part | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprNothingActivate | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprNothingBack | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprNothingBeam | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprNothingBeamHit | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprNothingBeamParticle | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprNothingBeamStop | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprNothingBeamStretch | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprNothingDeath | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprNothingDeathLoop | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprNothingLeft | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprNothingLeg | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprNothingMiddle | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprNothingOff | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprNothingOn | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprNothingPipes | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprNothingRight | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprNothingSwitchOn | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprNOWALLS | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprNuclearPillar | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprNuclearPillarDead | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprNuclearPillarHurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprNuke | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprNukeFlame | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprNukeLauncher | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprOasisBarrel | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprOasisBarrelDead | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprOasisBarrelHurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprOldGuardianDeflect | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprOldGuardianStatue | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprOptions | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprOptionsButtons | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprOptionSlider | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprPalaceTopDecal | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprPartyGun | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprPatienceIconHUD | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprPauseButton | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprPaused | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprPickCrownText | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprPipe | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprPixel | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprPizzaBox | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprPizzaBoxDead | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprPizzaBoxHurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprPizzaChest1 | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprPizzaChest2 | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprPizzaChestOpen | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprPizzaEntrance | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprPizzaSewerDecal | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprPlantMenu | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprPlantMenuDeselect | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprPlantMenuSelect | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprPlantMenuSelected | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprPlantPotDead | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprPlantPotHurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprPlantPotIdle | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprPlasmaBall | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprPlasmaBallBig | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprPlasmaBallHuge | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprPlasmaCannon | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprPlasmaGun | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprPlasmaImpact | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprPlasmaMinigun | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprPlasmaRifle | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprPlasmaTrail | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprPlayButtons | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprPlayerBubble | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprPlayerBubblePop | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprPlayerIndicator | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprPopGun | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprPopoExplo | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprPopoFreakDead | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprPopoFreakGun | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprPopoFreakHurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprPopoFreakIdle | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprPopoFreakWalk | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprPopoGun | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprPopoHeavyGun | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprPopoNade | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprPopoPlasma | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprPopoPlasmaImpact | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprPopoPlasmaMinigun | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprPlasmaTrail | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprPopoPlasmaTrail | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprPopoPortal | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprPopoPortalDisappear | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprPopoRevive | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprPopoReviveArea | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprPopoRocket | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprPopoSlash | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprPopoSlug | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprPopoSlugDisappear | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprPopoSlugger | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprPopRifle | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprPortal | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprPortalClear | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprPortalDisappear | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprPortalindicator | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprPortalL1 | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprPortalL2 | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprPortalL3 | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprPortalL4 | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprPortalL5 | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprPortalLightning | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprPortalSpawn | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprProtoChest | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprProtoChestEmpty | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprProtoChestOpen | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprProtoPortal | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprProtoPortalDisappear | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprProtoStatueCharge | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprProtoStatueDone | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprProtoStatueDoneDie | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprProtoStatueDoneHurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprProtoStatueDoneIdle | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprProtoStatueHurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprProtoStatueIdle | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprPS4Big | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprPS4Small | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprPStat1Hurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprPStat1Idle | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprPStat2Hurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprPStat2Idle | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprPStatDead | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprPStatLights | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprPStatLightsCharged | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprQuadrupleMachinegun | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprQuit | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprRabbitPaw | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprRad | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprRadChest | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprRadChestBig | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprRadChestBigDead | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprRadChestBigHurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprRadChestCorpse | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprRadChestGlow | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprRadChestHurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprRadChestMaggot | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprRadChestMaggotDead | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprRadChestMaggotHurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprRadMaggot | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprRadMaggotDead | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprRadMaggotHurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprRainDrop | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprRainSplash | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprRatDead | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprRatHurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprRatIdle | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprRatkingDead | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprRatkingFire | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprRatkingHurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprRatkingIdle | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprRatkingRageAttack | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprRatkingRageWait | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprRatkingWalk | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprRatWalk | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprRavenDead | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprRavenFeather | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprRavenFly | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprRavenGun | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprRavenHurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprRavenIdle | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprRavenLand | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprRavenLift | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprRavenWalk | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprRebelMenu | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprRebelMenuDeselect | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprRebelMenuSelect | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprRebelMenuSelected | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprRecycleGland | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprResourcepackBrowserActions | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprResourcepackBrowserSort | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprResourcepackDefault | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprResourcepackDownload | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprRevive | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprReviveArea | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprReviveChestOpen | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprRevolver | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprRevolverLoadout | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprRhinoFreakDead | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprRhinoFreakHurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprRhinoFreakIdle | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprRhinoFreakWalk | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprRibbonOpen | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprRMBIcon | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprRobotA | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprRobotEat | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprRobotEatTB | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprRobotMenu | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprRobotMenuDeselect | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprRobotMenuSelect | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprRobotMenuSelected | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprRocket | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprRocketFlame | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprRogueAmmo | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprRogueAmmoChest | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprRogueAmmoChestOpen | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprRogueAmmoHUD | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprRogueAmmoHUDC | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprRogueAmmoHUDCTB | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprRogueAmmoHUDTB | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprRogueBullet | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprRogueExplosion | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprRogueExplosionC | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprRogueExplosionCTB | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprRogueExplosionTB | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprRogueMenu | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprRogueMenuDeselect | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprRogueMenuSelect | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprRogueMenuSelected | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprRogueRifle | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprRogueRifleLoadout | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprRogueStrike | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprRogueStrikeC | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprRogueStrikeCTB | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprRogueStrikeTB | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprRustyRevolver | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprRustyRevolverLoadout | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprSalamanderDead | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprSalamanderFire | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprSalamanderHurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprSalamanderIdle | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprSalamanderWalk | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprSaplingAppear | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprSaplingDead | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprSaplingHurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprSaplingIdle | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprSaving | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprSawnOffShotgun | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprScorch | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprScorchmark | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprScorchTop | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprScoreSplat | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprScorpionBullet | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprScorpionBulletHit | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprScorpionDead | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprScorpionFire | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprScorpionHurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprScorpionIdle | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprScorpionWalk | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprScrapBossCharge | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprScrapBossDead | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprScrapBossFire | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprScrapBossHurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprScrapBossHurtSpin | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprScrapBossIdle | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprScrapBossIntro | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprScrapBossMissileDead | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprScrapBossMissileHurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprScrapBossMissileIdle | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprScrapBossMissileTrail | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprScrapBossSleep | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprScrapBossSleepHurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprScrapBossStop | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprScrapBossWalk | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprScrapDecal | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprScrewDriver | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprSeeker | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprSeekerPistol | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprSeekerShotgun | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprSelected | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprSelectMask | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprSentryGun | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprServer | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprServerDead | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprServerHurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprSewerDecal | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprSewerPipe | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprSewerPipeDead | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprSewerPipeHurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprShank | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprSharpTeeth | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprShield | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprShieldB | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprShieldBDisappear | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprShieldC | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprShieldCDisappear | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprShieldDisappear | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprShielderDead | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprShielderHurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprShielderIdle | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprShielderShieldAppear | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprShielderShieldDisappear | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprShielderWalk | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprShotgun | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprShotIcon | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprShotIconBG | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprShotShell | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprShotShellBig | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprShovel | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprSideArt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprSkillIcon | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprSkillIconHUD | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprSkillSelected | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprSlash | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprSlice | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprSlider | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprSliderEnd | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprSliderEndHorizontal | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprSlugBullet | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprSlugDisappear | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprSlugger | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprSlugHit | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprSmallChestFade | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprSmallChestPickup | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprSmallExplosion | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprSmallGenerator | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprSmallGeneratorDead | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprSmallGeneratorHurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprSmartGun | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprSmg | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprSmoke | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprSmokeOLD | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprSniperDead | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprSniperGun | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprSniperHurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprSniperIdle | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprSniperWalk | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprSnowBanditDead | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprSnowBanditHurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprSnowBanditIdle | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprSnowBanditWalk | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprSnowBotCarHurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprSnowBotCarIdle | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprSnowBotCarLift | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprSnowBotCarThrow | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprSnowBotCarWalk | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprSnowBotDead | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprSnowBotFire | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprSnowBotHurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprSnowBotIdle | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprSnowBotRedCarHurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprSnowBotRedCarIdle | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprSnowBotRedCarLift | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprSnowBotRedCarThrow | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprSnowBotRedCarWalk | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprSnowBotWalk | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprSnowFlake | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprSnowFloor | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprSnowMan | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprSnowManDead | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprSnowManHurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprSnowTankDead | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprSnowTankExplode | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprSnowTankHurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprSnowTankIdle | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprSnowTankWalk | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprSodaCan | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprSodaMachine | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprSodaMachineDead | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprSodaMachineHurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprSpiderDead | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprSpiderHurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprSpiderIdle | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprSpiderWalk | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprSpiral | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprSpiralIDPD | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprSpiralIDPD2 | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprSpiralProto | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprSpiralStar | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprSplinter | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprSplinterGun | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprSplinterPistol | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprSpookyBanditDead | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprSpookyBanditHurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprSpookyBanditIdle | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprSpookyBanditWalk | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprStats | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprSteamDeckBig | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprSteamDeckSmall | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprSteroidsMenu | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprSteroidsMenuDeselect | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprSteroidsMenuSelect | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprSteroidsMenuSelected | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprStickyGrenade | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprStickyNader | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprStreetLight | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprStreetLightDead | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprStreetLightHurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprStrongSpirit | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprStrongSpiritRefill | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprSuperBazooka | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprSuperCrossbow | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprSuperDiscGun | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprSuperFireBallerDead | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprSuperFireBallerFire | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprSuperFireBallerHurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprSuperFireBallerIdle | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprSuperFlakBullet | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprSuperFlakCannon | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprSuperFlakHit | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprSuperFrogDead | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprSuperFrogHurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprSuperFrogIdle | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprSuperFrogWalk | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprSuperMimicDead | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprSuperMimicFire | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprSuperMimicHurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprSuperMimicIdle | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprSuperMimicTell | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprSuperPlasmaCannon | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprSuperShotgun | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprSuperSlugger | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprSweat | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprSwipeTutorHand | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprSwitchBig | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprSwitchSmall | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprSword | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprTangle | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprTangleKill | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprTangleSeed | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprTargetDead | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprTargetHurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprTargetIdle | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprTechnoMancer | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprTechnoMancerActivate | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprTechnoMancerAppear | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprTechnoMancerDead | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprTechnoMancerDisappear | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprTechnoMancerEmpty | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprTechnoMancerFire1 | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprTechnoMancerFire2 | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprTechnoMancerHurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprTechnoMancerInactive | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprTechnoMancerLastDead | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprTerminal | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprTerminalDead | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprTerminalHurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprTextLinkURL | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprTextUnlocked | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprThrone2Bullet | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprThroneCorpseDead | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprThroneFlameBig | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprThroneFlameEnd | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprThroneFlameIdle | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprThroneFlameStart | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprThroneStatue | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprThroneStatueDead | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprThrowHit | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprTires | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprTiresDead | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprTiresHurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprToggle | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprTooltip | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprTop | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprTopDecalCave | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprTopDecalCity | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprTopDecalInvCave | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprTopDecalJungle | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprTopDecalPizzaSewers | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprTopDecalScrapyard | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprTopDecalSewers | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprTopPot | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprTopSmall | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprTorch | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprTorchDead | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprTorchHurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprToxicBarrel | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprToxicBarrelDead | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprToxicBarrelHurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprToxicBolt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprToxicBow | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprToxicGas | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprToxicGrenade | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprToxicNader | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprToxicThrower | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprTrap | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprTrapFire | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprTrapGameover | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprTrapScorchMark | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprTripleMachinegun | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprTube | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprTubeDead | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprTubeHurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprTurretAppear | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprTurretDead | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprTurretFire | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprTurretHurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprTurretIdle | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprTurtleDead | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprTurtleFire | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprTurtleHurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprTurtleIdle | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprTutorialSplinter | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprTV | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprTV1A | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprTV1B | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprTV1C | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprTV2A | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprTV2B | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprTV2C | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprTV3A | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprTV3B | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprTV3C | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprTV4A | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprTV4B | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprTV4C | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprTV5A | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprTVPause | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprUltraBolt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprUltraBoltTrail | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprUltraBullet | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprUltraBulletHit | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprUltraCrossbow | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprUltraGrenade | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprUltraLaserGun | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprUltraLevel | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprUltraNader | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprUltraRevolver | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprUltraShell | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprUltraShellDisappear | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprUltraShotgun | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprUltraShovel | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprUltraSlash | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprUnlockPopupSplat | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprUpDown | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprVanDeactivate | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprVanDeactivated | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprVanDead | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprVanDrive | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprVanHurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprVanPortalClose | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprVanPortalStart | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprVaultStatue | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprVaultStatueDead | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprVaultStatueHurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprVenusCar | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprVenusCarFix | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprVenusCarFixed | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprVenusCarFixedHurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprVenusCarHurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprVenuzCar2 | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprVenuzCar2Hurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprVenuzCarpet | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprVenuzCouch | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprVenuzCouchDead | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprVenuzMenu | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprVenuzMenuDeselect | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprVenuzMenuSelect | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprVenuzMenuSelected | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprVenuzTV | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprVenuzTVDead | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprVenuzTVHurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprVlambeer | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprWall0Bot | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprWall0Explo | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprWall0Out | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprWall0Top | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprWall0Trans | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprWall100Bot | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprWall100Out | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprWall100Top | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprWall100Trans | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprWall101Bot | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprWall101Out | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprWall101Top | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprWall101Trans | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprWall102Bot | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprWall102Out | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprWall102Top | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprWall102Trans | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprWall103Bot | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprWall103Out | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprWall103Out2 | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprWall103Top | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprWall103Trans | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprWall104Bot | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprWall104Out | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprWall104Top | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprWall104Trans | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprWall105Bot | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprWall105Out | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprWall105Top | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprWall105Trans | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprWall106Bot | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprWall106Out | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprWall106Top | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprWall106Trans | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprWall107Bot | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprWall107Out | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprWall107Top | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprWall107Trans | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprWall1Bot | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprWall1Out | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprWall1Top | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprWall1Trans | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprWall2Bot | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprWall2Out | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprWall2Top | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprWall2Trans | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprWall3Bot | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprWall3Out | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprWall3Top | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprWall3Trans | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprWall4Bot | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprWall4Out | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprWall4Top | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprWall4Trans | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprWall5Bot | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprWall5Out | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprWall5Top | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprWall5Trans | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprWall6Bot | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprWall6Out | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprWall6Top | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprWall6Trans | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprWall7Bot | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprWall7Out | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprWall7Top | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprWall7Trans | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprWaterMine | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprWaterMineDead | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprWaterMineHurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprWaterPlant | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprWaterPlant2 | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprWaterPlant2Dead | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprWaterPlant2Hurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprWaterPlantDead | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprWaterPlantHurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprWaveGun | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprWeaponChest | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprWeaponChestBig | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprWeaponChestBigOpen | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprWeaponChestOpen | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprWeaponChestSteroidsUltra | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprWeaponChestSteroidsUltraOpen | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprWeeklyIcon | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprWepMimicDead | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprWepMimicFire | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprWepMimicHurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprWepMimicIdle | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprWepMimicTell | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprWepSwap | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprWind | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprWindNight | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprWolfDead | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprWolfFire | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprWolfHurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprWolfIdle | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprWolfWalk | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprWrench | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprXBONEBig | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprXBONESmall | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprYetiAppear | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprYetiBurrowed | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprYetiDisappear | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprYetiIdle | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprYVBossDead | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprYVBossGamingAirhorn | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprYVBossGamingIdle | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprYVBossHurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprYVBossIdle | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprYVStatue | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprYVStatueDead | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sprites | sprYVStatueHurt | Recurso sprites; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | amb0 | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | amb0b | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | amb0c | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | amb1 | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | amb100 | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | amb101 | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | amb102 | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | amb103 | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | amb104 | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | amb105 | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | amb106 | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | amb2 | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | amb3 | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | amb4 | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | amb5 | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | amb6 | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | amb7 | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | mus1 | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | mus100 | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | mus100b | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | mus101 | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | mus102 | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | mus103 | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | mus104 | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | mus105 | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | mus106 | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | mus106b | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | mus107 | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | mus1b | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | mus2 | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | mus3 | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | mus3b | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | mus4 | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | mus5 | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | mus5b | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | mus6 | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | mus7 | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | mus7b | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | musBoss1 | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | musBoss2 | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | musBoss3 | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | musBoss4A | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | musBoss4B | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | musBoss4BSilence | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | musBoss4Silence | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | musBoss5 | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | musBoss6 | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | musBoss6B | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | musBoss7 | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | musBoss8 | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | musBoss9 | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | musBossDead | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | musCredits | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | musThemeA | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | musThemeB | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | musThemeP | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndAllyDead | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndAllyHurt | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndAllySpawn | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndAmmoChest | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndAmmoPickup | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndAppear | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndAreaLoaded | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndAssassinAttack | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndAssassinDie | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndAssassinGetUp | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndAssassinHit | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndAssassinPretend | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndBallMamaAppear | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndBallMamaDead1 | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndBallMamaDead2 | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndBallMamaFire | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndBallMamaHalfHP | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndBallMamaHurt | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndBallMamaLoop | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndBallMamaLowHP | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndBallMamaTaunt | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndBanditDie | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndBanditHit | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndBasicUltra | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndBecomeNothingHurt | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndBecomeNothingIdle | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndBecomeNothingRumble | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndBecomeNothingStartup | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndBigBallExplo | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndBigBallFire | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndBigBanditDie | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndBigBanditHalfHP | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndBigBanditHit | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndBigBanditIntro | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndBigBanditMelee | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndBigBanditMeleeHit | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndBigBanditMeleeStart | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndBigBanditShootLaugh | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndBigBanditStartShoot | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndBigBanditStopShoot | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndBigBanditTaunt | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndBigCursedChest | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndBigDogDeath | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndBigDogHalfHP | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndBigDogHit | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndBigDogIntro | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndBigDogMissile | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndBigDogSpin | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndBigDogTaunt | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndBigDogWalk | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndBigGeneratorBreak | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndBigGeneratorHurt | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndBigMaggotBite | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndBigMaggotBurrow | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndBigMaggotDie | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndBigMaggotHit | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndBigMaggotUnburrow | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndBigMaggotUnburrowSand | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndBigWeaponChest | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndBlackSword | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndBlackSwordMega | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndBloodCannon | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndBloodCannonEnd | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndBloodCannonLoop | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndBloodGamble | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndBloodHammer | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndBloodHurt | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndBloodLauncher | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndBloodLauncherExplo | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndBloodlustProc | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndBoltHitWall | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndBossIntroIn | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndBossIntroOut | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndBossWin | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndBouncerBounce | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndBouncerShotgun | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndBouncerSmg | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndBuffGatorDie | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndBuffGatorHit | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndBurn | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndCanBounce1 | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndCanBounce2 | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndCarLoop | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndCharUnlock | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndChest | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndChickenHeadlessLoop | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndChickenLoop | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndChickenLoseHead | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndChickenRegenHead | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndChickenReturn | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndChickenStart | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndChickenSword | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndChickenThrow | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndChickenUltraA | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndChickenUltraB | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndClick | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndClickBack | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndClusterLauncher | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndClusterOpen | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndCocoonBreak | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndComputerBreak | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndConfetti1 | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndConfetti2 | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndConfetti3 | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndConfetti4 | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndConfetti5 | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndConfetti6 | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndConfetti7 | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndConfettiGun | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndCoopUltraA | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndCoopUltraB | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndCorpseExplo | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndCorpseExploDead | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndCorpseExploUpg | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndCrossbow | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndCrossReload | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndCrownAppear | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndCrownBlood | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndCrownCurses | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndCrownDeath | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndCrownDestiny | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndCrownGuardianAppear | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndCrownGuardianDead | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndCrownGuardianDisappear | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndCrownGuardianFire | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndCrownGuardianHurt | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndCrownGuns | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndCrownHaste | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndCrownHatred | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndCrownLife | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndCrownLove | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndCrownLuck | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndCrownNo | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndCrownProtection | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndCrownRandom | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndCrownRisk | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndCrystalJuggernaut | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndCrystalPropBreak | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndCrystalRicochet | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndCrystalShield | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndCrystalTB | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndCrystalUltraA | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndCrystalUltraB | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndCursedChest | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndCursedPickup | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndCursedPickupDisappear | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndCursedReminder | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndCuzBye | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndCuzCry | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndCuzCryAttack | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndCuzCryAttackNoAmmo | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndCuzCryAttackUltraB | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndCuzCryBonus1 | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndCuzCryBonus10 | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndCuzCryBonus2 | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndCuzCryBonus3 | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndCuzCryBonus4 | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndCuzCryBonus5 | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndCuzCryBonus6 | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndCuzCryBonus7 | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndCuzCryBonus8 | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndCuzCryBonus9 | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndCuzCryNew | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndCuzGreet | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndCuzGreetOther | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndCuzGreetYV | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndCuzHorn | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndCuzOasisRinger | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndCuzOpen | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndCuzOutaway | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndCuzRinger | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndCuzUltraA | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndCuzUltraB | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndCuzWep | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndDevastator | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndDevastatorExplo | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndDevastatorUpg | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndDiscBounce | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndDiscDie | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndDiscgun | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndDiscHit | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndDogGuardianBounce | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndDogGuardianDead | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndDogGuardianHurt | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndDogGuardianJump | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndDogGuardianLand | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndDogGuardianMelee | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndDoubleFireShotgun | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndDoubleMinigun | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndDoubleShotgun | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndDragonLoop | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndDragonStart | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndDragonStop | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndElectricGuitar | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndElectricGuitarHit1 | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndElectricGuitarHit2 | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndElectricGuitarHit3 | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndElectricGuitarHit4 | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndElectricGuitarHit5 | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndElectricGuitarHit6 | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndEliteGruntDead | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndEliteGruntEnter | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndEliteGruntHurt | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndEliteGruntRocketFire | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndEliteGruntRocketFly | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndEliteGruntRoll | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndEliteIDPDPortalSpawn | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndEliteInspectorAlarmed | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndEliteInspectorDead | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndEliteInspectorEnd | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndEliteInspectorEnter | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndEliteInspectorFire | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndEliteInspectorHurt | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndEliteInspectorStart | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndEliteShielderDead | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndEliteShielderEnter | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndEliteShielderFire | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndEliteShielderHurt | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndEliteShielderShield | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndEliteShielderTeleport | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndEmpty | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndEnemyDie | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndEnemyFire | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndEnemySlash | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndEnergyHammer | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndEnergyHammerUpg | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndEnergyScrewdriver | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndEnergyScrewdriverUpg | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndEnergySword | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndEnergySwordUpg | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndEraser | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndEXPChest | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndExploFreakDead | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndExploFreakHurt | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndExploFreakKillself | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndExploGuardianCharge | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndExploGuardianDead | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndExploGuardianDeadCharge | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndExploGuardianFire | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndExploGuardianHurt | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndExplosion | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndExplosionCar | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndExplosionL | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndExplosionS | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndExplosionXL | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndEyesLoop | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndEyesLoopUpg | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndEyesUltraA | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndEyesUltraB | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndFastRatDie | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndFastRatExpire | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndFastRatHit | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndFastRatMelee | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndFastRatSpawn | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndFireballerDead | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndFireballerFire | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndFireballerHurt | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndFireShotgun | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndFiretrap | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndFishRollUpg | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndFishTB | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndFishUltraA | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndFishUltraB | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndFishWarrantEnd | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndFlakCannon | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndFlakExplode | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndFlameCannon | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndFlameCannonEnd | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndFlameCannonLoop | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndFlamerLoop | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndFlamerStart | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndFlamerStop | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndFlare | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndFlareExplode | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndFlyDead | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndFlyFire | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndFlyHurt | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndFlyMelee | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndFootMetMetal1 | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndFootMetMetal2 | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndFootMetMetal3 | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndFootMetMetal4 | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndFootMetMetal5 | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndFootMetMetal6 | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndFootMetRock1 | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndFootMetRock2 | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndFootMetRock3 | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndFootMetRock4 | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndFootMetRock5 | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndFootMetRock6 | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndFootMetSand1 | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndFootMetSand2 | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndFootMetSand3 | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndFootMetSand4 | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndFootMetSand5 | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndFootMetSand6 | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndFootOrgMetal1 | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndFootOrgMetal2 | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndFootOrgMetal3 | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndFootOrgMetal4 | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndFootOrgMetal5 | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndFootOrgMetal6 | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndFootOrgRock1 | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndFootOrgRock2 | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndFootOrgRock3 | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndFootOrgRock4 | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndFootOrgRock5 | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndFootOrgRock6 | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndFootOrgSand1 | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndFootOrgSand2 | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndFootOrgSand3 | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndFootOrgSand4 | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndFootOrgSand5 | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndFootOrgSand6 | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndFootPlaMetal1 | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndFootPlaMetal2 | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndFootPlaMetal3 | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndFootPlaMetal4 | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndFootPlaMetal5 | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndFootPlaMetal6 | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndFootPlaRock1 | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndFootPlaRock2 | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndFootPlaRock3 | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndFootPlaRock4 | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndFootPlaRock5 | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndFootPlaRock6 | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndFootPlaSand1 | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndFootPlaSand2 | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndFootPlaSand3 | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndFootPlaSand4 | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndFootPlaSand5 | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndFootPlaSand6 | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndFootShoMetal1 | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndFootShoMetal2 | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndFootShoMetal3 | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndFootShoMetal4 | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndFootShoMetal5 | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndFootShoMetal6 | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndFootShoRock1 | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndFootShoRock2 | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndFootShoRock3 | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndFootShoRock4 | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndFootShoRock5 | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndFootShoRock6 | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndFootShoSand1 | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndFootShoSand2 | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndFootShoSand3 | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndFootShoSand4 | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndFootShoSand5 | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndFootShoSand6 | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndFootSlime1 | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndFootSlime2 | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndFootSlime3 | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndFootSlime4 | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndFootSlime5 | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndFootSlime6 | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndFreakDead | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndFreakHurt | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndFreakMelee | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndFreakPopoDead | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndFreakPopoEnter | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndFreakPopoHurt | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndFreakPopoRevive | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndFreakPopoReviveArea | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndFrogB | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndFrogClose | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndFrogEggDead | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndFrogEggHurt | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndFrogEggOpen1 | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndFrogEggOpen2 | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndFrogEggSpawn1 | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndFrogEggSpawn2 | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndFrogEggSpawn3 | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndFrogEnd | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndFrogEndButt | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndFrogExplode | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndFrogGasRelease | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndFrogGasReleaseButt | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndFrogLoop | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndFrogLoopButt | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndFrogPistol | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndFrogStart | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndFrogStartButt | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndFrogUltraA | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndFrogUltraB | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndGambleButt | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndGammaGutsKill | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndGammaGutsProc | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndGatorDie | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndGatorHit | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndGeneratorBreak | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndGoldChest | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndGoldCrossbow | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndGoldDiscgun | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndGoldFrogPistol | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndGoldGrenade | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndGoldLaser | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndGoldLaserUpg | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndGoldMachinegun | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndGoldNukeFire | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndGoldPickup | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndGoldPistol | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndGoldPlasma | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndGoldPlasmaUpg | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndGoldRocket | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndGoldRocketFly | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndGoldScorpionDead | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndGoldScorpionFire | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndGoldScorpionHurt | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndGoldScorpionMelee | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndGoldScrewdriver | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndGoldShotgun | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndGoldSlugger | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndGoldSplinterGun | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndGoldTankAim | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndGoldTankCooldown | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndGoldTankDead | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndGoldTankHurt | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndGoldTankPreShoot | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndGoldTankShoot | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndGoldUnlock | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndGoldWrench | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndGrenade | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndGrenadeHitWall | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndGrenadeRifle | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndGrenadeShotgun | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndGrenadeStickWall | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndGruntDeadF | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndGruntDeadM | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndGruntEnterF | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndGruntEnterM | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndGruntFire | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndGruntHurtF | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndGruntHurtM | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndGruntThrowNadeF | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndGruntThrowNadeM | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndGuardBob | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndGuardianAppear | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndGuardianDead | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndGuardianDisappear | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndGuardianFire | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndGuardianHurt | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndGuardWeave | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndGuitar | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndGuitarHit1 | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndGuitarHit2 | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndGuitarHit3 | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndGuitarHit4 | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndGuitarHit5 | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndGuitarHit6 | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndGuitarHit7 | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndGuitarPickup | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndGunGodCoop | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndGunGodIntro | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndGunGodLowHP | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndGunGodTaunt | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndGunGun | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndHalloweenWolf | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndHammer | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndHammerHeadEnd | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndHammerHeadProc | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndHealthChest | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndHealthChestBig | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndHeavyCrossbow | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndHeavyMachinegun | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndHeavyNader | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndHeavyRevolver | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndHeavySlugger | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndHitFlesh | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndHitMetal | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndHitPlant | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndHitRock | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndHitWall | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndHorrorA | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndHorrorBeam | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndHorrorEmpty | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndHorrorLoop | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndHorrorLoopTB | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndHorrorPortal | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndHorrorUltraA | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndHorrorUltraB | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndHorrorUltraC | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndHover | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndHPMimicTaunt | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndHPPickup | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndHPPickupBig | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndHydrantBreak | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndHyperCrystalAppear | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndHyperCrystalChargeExplo | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndHyperCrystalDead | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndHyperCrystalHalfHP | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndHyperCrystalHurt | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndHyperCrystalLowHP | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndHyperCrystalRelease | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndHyperCrystalSearch | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndHyperCrystalSpawn | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndHyperCrystalTaunt | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndHyperLauncher | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndHyperRifle | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndHyperSlugger | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndIcicleBreak | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndIDPDNadeAlmost | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndIDPDNadeExplo | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndIDPDNadeLoad | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndIDPDPortalSpawn | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndImpWristHit | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndImpWristKill | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndIncinerator | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndInspectorDeadF | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndInspectorDeadM | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndInspectorEndF | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndInspectorEndM | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndInspectorEnterF | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndInspectorEnterM | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndInspectorHurtF | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndInspectorHurtM | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndInspectorStartF | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndInspectorStartM | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndJackHammer | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndJockDead | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndJockFire | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndJockHurt | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndJungleAssassinAttack | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndJungleAssassinDead | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndJungleAssassinHurt | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndJungleAssassinPretend | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndJungleAssassinWake | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndLabsMutantTubeBreak | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndLabsTubeBreak | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndLaser | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndLaserCannon | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndLaserCannonCharge | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndLaserCannonUpg | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndLaserCrystalCharge | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndLaserCrystalDeath | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndLaserCrystalHit | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndLaserUpg | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndLastDeath | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndLastEnemy | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndLastGrowl | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndLastHalfHP | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndLastHurt | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndLastIntro | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndLastLowHP | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndLastMelee | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndLastMeleeCharge | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndLastNotifyDeath | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndLastPattern1 | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndLastPattern2 | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndLastTaunt | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndLastTeleport | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndLastTeleportShoot | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndLevelUltra | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndLevelUp | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndLightningCannon | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndLightningCannonEnd | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndLightningCannonLoop | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndLightningCannonUpg | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndLightningCrystalCharge | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndLightningCrystalDeath | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndLightningCrystalHit | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndLightningHammer | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndLightningHit | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndLightningPistol | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndLightningPistolUpg | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndLightningReload | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndLightningRifle | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndLightningRifleUpg | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndLightningShotgun | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndLightningShotgunUpg | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndLilHunterAppear | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndLilHunterBouncer | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndLilHunterBreak | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndLilHunterDeath | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndLilHunterFly | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndLilHunterHalfHP | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndLilHunterHurt | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndLilHunterLand | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndLilHunterLaunch | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndLilHunterSniper | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndLilHunterSummon | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndLilHunterTaunt | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndLogoLoop | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndLuckyShotProc | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMachinegun | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMaggotBite | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMaggotSpawnDie | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMaggotSpawnIdle | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMeatExplo | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMeleeFlip | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMeleeWall | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMeltingUltraA | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMeltingUltraB | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMenuASkin | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMenuBSkin | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMenuCharSelect | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMenuCredits | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMenuCrown | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMenuCSkin | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMenuGoldwep | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMenuLoadout | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMenuOptions | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMenuRevolver | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMenuScores | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMenuStats | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMenuSword | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMimicDead | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMimicHurt | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMimicMelee | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMimicSlurp | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMinigun | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMolefishDead | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMolefishFire | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMolefishHurt | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMolesargeDead | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMolesargeFire | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMolesargeHurt | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMoneyPileBreak | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMut | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant0Cnfm | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant0Slct | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant10Chst | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant10Cnfm | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant10Cptn | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant10Crwn | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant10Dead | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant10Hurt | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant10IDPD | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant10KillBigBandit | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant10LowA | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant10LowH | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant10Slct | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant10Spch | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant10Thrn | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant10Valt | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant10Wrld | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant11Chst | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant11Cnfm | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant11Cptn | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant11Crwn | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant11Dead | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant11Hurt | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant11IDPD | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant11LowA | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant11LowH | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant11Slct | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant11Spch | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant11Thrn | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant11Valt | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant11Wrld | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant12Chst | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant12Cnfm | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant12Cptn | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant12Crwn | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant12Dead | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant12Hurt | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant12IDPD | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant12IDPDSpch | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant12LowA | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant12LowH | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant12Slct | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant12Spch | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant12Thrn | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant12Valt | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant12Wrld | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant13Chst | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant13Cnfm | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant13Cptn | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant13Crwn | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant13Dead | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant13Hurt | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant13IDPD | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant13LowA | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant13LowH | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant13Slct | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant13Spch | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant13Thrn | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant13Valt | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant13Wrld | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant14Chst | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant14Cptn | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant14Crwn | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant14Dead | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant14Hurt | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant14IDPD | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant14LowA | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant14LowH | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant14Spch | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant14Thrn | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant14Turn | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant14Valt | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant14Wrld | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant15Chst | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant15Cnfm | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant15Cptn | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant15Crwn | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant15Dead | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant15Hurt | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant15IDPD | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant15LowA | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant15LowH | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant15Slct | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant15Spch | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant15Thrn | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant15Valt | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant15Wrld | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant16Chst | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant16Cnfm | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant16Cptn | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant16Crwn | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant16Dead | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant16Hurt | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant16IDPD | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant16LowA | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant16LowH | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant16Slct | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant16Spch | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant16Thrn | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant16Valt | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant16Wrld | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant1Chst | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant1Cnfm | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant1Cptn | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant1Crwn | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant1Dead | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant1Hurt | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant1IDPD | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant1LowA | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant1LowH | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant1Slct | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant1Spch | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant1Thrn | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant1Valt | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant1Wrld | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant2Chst | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant2Cnfm | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant2Cptn | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant2Crwn | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant2Dead | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant2Hurt | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant2IDPD | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant2LowA | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant2LowH | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant2Slct | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant2Spch | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant2Thrn | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant2Valt | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant2Wrld | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant3Chst | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant3Cnfm | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant3Cptn | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant3Crwn | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant3Dead | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant3Hurt | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant3IDPD | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant3LowA | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant3LowH | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant3Slct | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant3Spch | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant3Thrn | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant3Valt | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant3Wrld | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant4Chst | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant4Cnfm | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant4Cptn | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant4Crwn | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant4Dead | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant4Hurt | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant4IDPD | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant4LowA | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant4LowH | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant4Slct | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant4Spch | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant4Thrn | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant4Valt | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant4Wrld | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant5Chst | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant5Cnfm | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant5Cptn | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant5Crwn | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant5Dead | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant5Hurt | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant5IDPD | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant5LowA | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant5LowH | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant5Slct | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant5Spch | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant5Thrn | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant5Valt | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant5Wrld | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant6Chst | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant6Cnfm | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant6Cptn | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant6Crwn | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant6Dead | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant6Hurt | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant6IDPD | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant6LowA | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant6LowH | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant6No | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant6Slct | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant6Spch | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant6Thrn | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant6Valt | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant6Wrld | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant7Chst | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant7Cnfm | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant7Cptn | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant7Crwn | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant7Dead | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant7Hurt | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant7IDPD | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant7LowA | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant7LowH | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant7Slct | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant7Spch | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant7Thrn | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant7Valt | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant7Wrld | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant8Chst | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant8Cnfm | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant8Cptn | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant8Crwn | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant8Dead | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant8Hurt | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant8LowA | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant8LowH | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant8Slct | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant8Spch | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant8Thrn | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant8Valt | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant8Wrld | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant9Chst | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant9Cnfm | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant9Cptn | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant9Crwn | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant9Dead | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant9Hurt | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant9IDPD | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant9LowA | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant9LowH | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant9Slct | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant9Spch | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant9Thrn | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant9Valt | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutant9Wrld | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutAppear | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutBackMuscle | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutBloodLust | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutBoilingVeins | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutBoltMarrow | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutEagleEyes | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutEuphoria | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutExtraFeet | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutGammaGuts | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutHammerhead | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutHeavyHeart | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutHover | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutImpactWrists | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutLaserBrain | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutLastWish | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutLongArms | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutLuckyShot | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutOpenMind | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutPatience | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutPlutoniumHunger | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutRabbitPaw | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutRecycleGland | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutRhinoSkin | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutScarierFace | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutSecondStomach | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutSharpTeeth | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutShotgunFingers | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutStress | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutStrongSpirit | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutThroneButt | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndMutTriggerFingers | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndNadeReload | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndNecromancerDead | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndNecromancerHurt | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndNecromancerRevive | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndNoSelect | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndNothing2Appear | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndNothing2Ball | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndNothing2Beam | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndNothing2Dead | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndNothing2DeadStart | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndNothing2HalfHP | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndNothing2Hurt | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndNothing2Taunt | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndNothingBeamEnd | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndNothingBeamLoop | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndNothingBeamStart | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndNothingBeamWarn | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndNothingDeath1 | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndNothingDeath2 | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndNothingFire | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndNothingFootstep | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndNothingGenerators | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndNothingHurtHigh | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndNothingHurtLow | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndNothingHurtMid | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndNothingLowHP | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndNothingMidHP | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndNothingRise | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndNothingSmallball | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndNothingStart | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndNothingTaunt | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndNukeExplosion | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndNukeFire | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndOasisBossDead | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndOasisBossFire | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndOasisBossHalfHP | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndOasisBossHurt | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndOasisBossIntro | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndOasisBossMelee | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndOasisChest | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndOasisCrabAttack | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndOasisDeath | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndOasisExplosion | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndOasisExplosionSmall | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndOasisHorn | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndOasisHurt | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndOasisMelee | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndOasisPopo | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndOasisPortal | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndOasisShoot | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndPartyHorn | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndPickupDisappear | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndPillarBreak | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndPistol | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndPizzaBoxBreak | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndPlantFire | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndPlantFireTB | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndPlantPotBreak | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndPlantSnare | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndPlantSnareTB | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndPlantSnareTrapper | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndPlantSnareTrapperTB | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndPlantTBKill | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndPlantUltraA | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndPlantUltraB | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndPlasma | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndPlasmaBig | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndPlasmaBigExplode | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndPlasmaBigExplodeUpg | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndPlasmaBigUpg | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndPlasmaHit | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndPlasmaHuge | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndPlasmaHugeUpg | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndPlasmaMinigun | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndPlasmaMinigunUpg | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndPlasmaReload | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndPlasmaReloadUpg | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndPlasmaRifle | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndPlasmaRifleUpg | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndPlasmaUpg | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndPlayerDeath | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndPlayerHit | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndPopgun | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndPopPop | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndPopPopUpg | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndPortalAppear | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndPortalClose | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndPortalFlyby1 | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndPortalFlyby2 | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndPortalFlyby3 | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndPortalFlyby4 | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndPortalLightning1 | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndPortalLightning2 | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndPortalLightning3 | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndPortalLightning4 | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndPortalLightning5 | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndPortalLightning6 | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndPortalLightning7 | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndPortalLightning8 | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndPortalLoop | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndPortalOld | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndPortalOpen | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndPortalStrikeEmpty | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndPortalStrikeFire | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndPortalStrikeFireButt | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndPortalStrikeLoop | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndPutDownPad | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndQuadMachinegun | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndRadMaggotDie | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndRadPickup | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndRatDie | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndRatHit | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndRatkingCharge | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndRatkingChargeEnd | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndRatKingDie | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndRatKingHit | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndRatKingVomit | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndRatMelee | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndRavenDie | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndRavenHit | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndRavenLand | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndRavenLift | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndRavenScreech | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndRebelUltraA | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndRebelUltraB | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndRecGlandProc | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndRegurgitate | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndRestart | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndRhinoFreakDead | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndRhinoFreakHurt | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndRhinoFreakMelee | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndRobotEat | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndRobotEatUpg | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndRobotUltraA | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndRobotUltraB | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndRocket | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndRocketFly | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndRogueAim | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndRogueCanister | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndRogueRifle | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndRogueUltraA | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndRogueUltraB | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndRoll | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndRustyRevolver | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndSalamanderCharge | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndSalamanderDead | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndSalamanderEndFire | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndSalamanderFire | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndSalamanderFireLoop | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndSalamanderHurt | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndSaplingDead | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndSaplingSpawn | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndSawedOffShotgun | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndScorpionDie | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndScorpionFire | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndScorpionFireStart | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndScorpionHit | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndScorpionMelee | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndScrewdriver | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndSeekerPistol | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndSeekerShotgun | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndSelectUp | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndServerBreak | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndSewerDrip | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndSewerPipeBreak | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndSharpTeeth | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndShielderDeadF | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndShielderDeadM | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndShielderDeflect | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndShielderEnterF | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndShielderEnterM | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndShielderHurtF | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndShielderHurtM | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndShielderShieldF | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndShielderShieldM | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndShotgun | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndShotgunHitWall | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndShotReload | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndShovel | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndSkeletonUltraA | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndSkeletonUltraB | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndSkillPick | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndSlider | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndSliderLetGo | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndSlugger | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndSmartgun | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndSniperFire | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndSniperHit | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndSniperTarget | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndSnowBotDead | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndSnowBotHurt | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndSnowBotPickup | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndSnowBotSlideLoop | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndSnowBotSlideStart | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndSnowBotThrow | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndSnowmanBreak | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndSnowTankAim | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndSnowTankCooldown | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndSnowTankDead | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndSnowTankHurt | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndSnowTankPreShoot | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndSnowTankShoot | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndSodaMachineBreak | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndSpawnAlly | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndSpawnSuperAlly | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndSpiderDead | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndSpiderHurt | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndSpiderMelee | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndSplinterGun | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndSplinterPistol | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndStatueCharge | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndStatueDead | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndStatueHurt | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndStatueXP | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndSteroidsUltraA | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndSteroidsUltraB | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndSteroidsUpg | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndStreetLightBreak | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndStrongSpiritGain | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndStrongSpiritLost | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndSuperBazooka | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndSuperCrossbow | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndSuperDiscGun | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndSuperFireballerDead | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndSuperFireballerFire | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndSuperFireballerHurt | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndSuperFlakCannon | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndSuperFlakExplode | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndSuperFrogExplode | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndSuperSlugger | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndSuperSplinterGun | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndSwapBow | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndSwapCursed | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndSwapDragon | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndSwapElectricGuitar | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndSwapEnergy | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndSwapExplosive | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndSwapFlame | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndSwapGold | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndSwapGuitar | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndSwapHammer | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndSwapMachinegun | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndSwapMotorized | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndSwapPistol | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndSwapShotgun | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndSwapSword | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndTechnomancerActivate | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndTechnomancerAppear | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndTechnomancerDead | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndTechnomancerDestroy | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndTechnomancerDisappear | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndTechnomancerHurt | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndTechnomancerRevive | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndTechnomancerSpawnTurret | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndToxicBarrelGas | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndToxicBoltGas | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndToxicLauncher | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndTripleMachinegun | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndTurnChair | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndTurretDead | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndTurretFire | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndTurretHurt | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndTurretSpawn | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndTurtleDead1 | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndTurtleDead2 | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndTurtleDead3 | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndTurtleDead4 | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndTurtleHurt | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndTurtleMelee | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndTVOn | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndUltraCrossbow | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndUltraEmpty | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndUltraGrenade | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndUltraGrenadeSuck | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndUltraLaser | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndUltraLaserUpg | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndUltraPistol | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndUltraShotgun | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndUltraShovel | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndUncurse | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndUseCar | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndUseVan | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndVanHurt | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndVanOpen | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndVanPortal | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndVanWarning | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndVaultBossWin | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndVenuz | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndVlambeer | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndWallBreak | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndWallBreakBrick | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndWallBreakCrystal | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndWallBreakJungle | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndWallBreakLabs | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndWallBreakRock | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndWallBreakScrap | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndWaveGun | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndWeaponChest | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndWeaponPickup | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndWheelPileBreak | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndWolfDead | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndWolfHurt | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndWolfRoll | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndWrench | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndYVCuzCoop1 | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndYVCuzCoop2 | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndYVCuzCoop3 | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndYVUltraA | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| sounds | sndYVUltraB | Recurso sounds; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| fonts | fntBig | Recurso fonts; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| fonts | fntConsole.old | Recurso fonts; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| fonts | fntConsole | Recurso fonts; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| fonts | fontConsole.old | Recurso fonts; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| fonts | fntM1 | Recurso fonts; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| fonts | fntSmall.gms1 | Recurso fonts; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| fonts | fntSmall.old | Recurso fonts; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| fonts | fntSmall | Recurso fonts; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| fonts | fntSmall_.old | Recurso fonts; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| fonts | fntSmaller.gms1 | Recurso fonts; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| fonts | fntSmaller.old | Recurso fonts; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| fonts | fntSmaller | Recurso fonts; revisar metadatos y conversión local. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| datafile | .gitignore | Revisar uso y portabilidad del dato. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| datafile | controllerblacklist.csv | Revisar uso y portabilidad del dato. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| datafile | controllertypes.csv | Revisar uso y portabilidad del dato. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| datafile | input_license.txt | Revisar uso y portabilidad del dato. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| datafile | sdl2.txt | Revisar uso y portabilidad del dato. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| datafile | sdl2license.txt | Revisar uso y portabilidad del dato. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| datafile | lang\.gitkeep | Revisar uso y portabilidad del dato. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| datafile | lang_mobile\Base.ini | Revisar uso y portabilidad del dato. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| datafile | lang_mobile\Brazilian Portuguese.ini | Revisar uso y portabilidad del dato. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| datafile | lang_mobile\Dutch.ini | Revisar uso y portabilidad del dato. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| datafile | lang_mobile\European Spanish.ini | Revisar uso y portabilidad del dato. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| datafile | lang_mobile\French.ini | Revisar uso y portabilidad del dato. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| datafile | lang_mobile\German.ini | Revisar uso y portabilidad del dato. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| datafile | lang_mobile\Italian.ini | Revisar uso y portabilidad del dato. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| datafile | lang_mobile\Japanese.ini | Revisar uso y portabilidad del dato. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| datafile | lang_mobile\Korean.ini | Revisar uso y portabilidad del dato. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| datafile | lang_mobile\Polish.ini | Revisar uso y portabilidad del dato. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| datafile | lang_mobile\Russian.ini | Revisar uso y portabilidad del dato. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| datafile | lang_mobile\Simplified Chinese.ini | Revisar uso y portabilidad del dato. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| datafile | lang_mobile\Traditional Chinese.ini | Revisar uso y portabilidad del dato. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| datafile | lang_mobile\Turkish.ini | Revisar uso y portabilidad del dato. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| datafile | lang_mobile\Ukrainian.ini | Revisar uso y portabilidad del dato. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| datafile | legacy_localizations\default.loc | Revisar uso y portabilidad del dato. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| datafile | legacy_localizations\es.loc | Revisar uso y portabilidad del dato. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| datafile | legacy_localizations\fa.loc | Revisar uso y portabilidad del dato. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| datafile | legacy_localizations\pl.loc | Revisar uso y portabilidad del dato. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| datafile | legacy_localizations\pt.loc | Revisar uso y portabilidad del dato. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| datafile | legacy_localizations\ru.loc | Revisar uso y portabilidad del dato. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |
| datafile | legacy_localizations\ua.loc | Revisar uso y portabilidad del dato. | pendiente | Revisar la fuente GML y validar equivalencia/alternativa antes de cerrar. |

## Incidencias de extracción

- Audio: la auditoría detecta 4 archivos ausentes referidos por metadata: `sndYVUltraB/sndYVUltraB.ogg`, `sndYVUltraA/sndYVUltraA.ogg`, `sndYVCuzCoop3/sndYVCuzCoop3.wav`, `sndYVCuzCoop2/sndYVCuzCoop2.wav`. El WAD legal no está en el checkout; la lista de entradas SOND sin AUDO requiere ejecutar el extractor con ese WAD.
- Sprites: la auditoría del checkout detecta 74 frames sin archivo PNG/QOI/BZ2 local; nombres en `ASSET_AUDIT.md`. Contrastar con el log QOI/BZ2 para distinguir fallos de extracción y frames no incluidos en este checkout.
- No incluir assets originales ni conversiones en commits. Mantener metadatos .yy del proyecto.

## Criterio de cierre

Revisar eventos Create/Step/Draw/Alarm/Collision/Destroy y Room Start/End, llamadas `with`/creación/alarmas/colisiones y datos extraídos. Toda adaptación o descarte requiere motivo.

## Registro Hito 4A.2 — verificación alcanzada

| Componente | Estado comprobado | Evidencia / límite |
|---|---|---|
| `nt_input_resolve` y binding table | Compila para ARM | `make all` terminó con `.3dsx`; tests host añadidos pero no ejecutados por ausencia de gcc/clang/cc. Movimiento/apuntado/controles físicos no probados en hardware en esta sesión. |
| HUD compacto y FPS inicial `--` | Compila para ARM | `C2D_TextGetDimensions` verifica el bloque en ejecución; visualización y encaje real pendientes de Old 3DS. |
| Pool y lógica de pickup interactuable | Compila para ARM | Comparación con `WepPickup` y `mskWepPickup` registrada en `PICKUPS_SOURCE_NOTES.md`; pruebas de radio, swap, reserva y limpieza escritas pero no ejecutadas. |
| Fixtures Revolver/Machinegun/Shotgun | Compila para ARM | Selección determinista de celdas candidatas de props/cofres, no spawn GML. Aparición/visibilidad en dispositivo sin comprobar. |
| Transición por fases y log por fase | Compila para ARM | Código escribe duración y origen/destino en cada fase; formato/latencia en SD y ausencia de frame perdido requieren prueba en consola. |
| Munición/vida como pickups | Pendiente | GML investigado/documentado; no implementado en 4A.2. Requiere hito posterior. |

Informe de esta verificación: `HITO4A2_REPORT.md`. No marcar como probado en consola ningún comportamiento hasta recibir la checklist de hardware.





## Estado al cierre de la etapa 3 del Hito 4B

| Componente | Estado | Evidencia / límite |
|---|---|---|
| Perfiles área 1 (Bandit, Scorpion, JungleFly, MeleeBandit, Sniper, MaggotSpawn, BigMaggot, GoldScorpion) | adaptado | Runtime genérico y atlas; tests host 10/10 PASS y build ARM 0 en esta revisión. IA/proyectiles/eventos aún parciales; hardware no verificado, no marcar portado fiel. |
| Proyectiles enemigos / impacto jugador | adaptado | Allocación desde pool crítico y render por tipo compilan; máscara de impacto aún `TODO(source)` y falta prueba host/dispositivo. |
| Drops | pendiente | Generador de operandos existe, el comportamiento `scrDrop` no se ha conectado al Destroy. |
| Spawns, cola, contador lógico, culling, stress | pendiente | Solo instancia de demostración; `NtSpawnQueue` no integrado. |
| Selector ES/EN en HUD | adaptado | Compila para ARM; función propia de build; visual y host tests sin ejecutar. |

| Hito 4B-2 | Etapa / estado comprobado | Evidencia y limite |
|---|---|---|
| A | adaptado (compilacion ARM) | Tabla ES/EN y selector separado; tests host escritos, no ejecutados (sin compilador host); ancho fisico no comprobado. |
| B | adaptado (compilacion ARM) | Atlas fade Bullet2 y render por frame; collision bounce sigue aproximada; pruebas host no ejecutadas. |
| C | adaptado (compilacion ARM) | Sprites de estados y animacion por tick generados desde GML; jugador muerto no ejecuta su animacion en el flujo de reinicio. |
| D | pendiente | Iconos de municion por tipo no conectados al HUD. |
| E | pendiente | NtSpawnQueue, poblacion/capacidad logica, culling, grid y stress no integrados en slice. |
| F | adaptado/incompleto | IA previa existe, pero no validada fielmente ni con host tests; drops sin ejecucion al morir. |
| G | pendiente | Pantalla y estadisticas de muerte no implementadas. |
| H | pendiente | Portal y transicion no implementados. |

## Hito 4B-2 — cierre de avance de A-E (no final)

| Etapa | Estado | Evidencia y límite |
|---|---|---|
| A | compilada ARM | Tabla ES/EN y selector separados; tests host no ejecutados. |
| B | compilada ARM, fidelidad parcial | Reglas Bullet1/Bullet2 anotadas; rebote `move_bounce_solid(false)` aproximado. |
| C | compilada ARM, visual no comprobado | Animación por ticks y muerte de Fish integradas; no dispositivo. |
| D | compilada ARM | Iconos/reservas conectados; no validación visual ni host. |
| E | compilada ARM, adaptada | Población cap normal, cola, total lógico, culling, grid y stress integrados; RNG no es GameMaker, ramas styleb/loops/crown/TutCont y CPU breakdown aún pendientes. |
| F | pendiente | Drops al morir no conectados; IA aún parcial. |
| G | pendiente | Sin pantalla/estadísticas de muerte. |
| H | pendiente | Sin portal/transición al siguiente mundo. |

El runner `make test` retorna 0 al advertir que no encontró compilador host, pero NO compiló ni ejecutó pruebas. En esta actualización, solo el archivo `tests/test_gameplay.c` pasó comprobación sintáctica con `arm-none-eabi-gcc`; no equivale a ejecutar la suite.
| F | adaptado, parcial | Roll de HP/ammo conecta registros generados y usa NtPool; solamente subset Fish, sin ejecutar host ni dispositivo; tipos ammo no portados y drops aún no tienen cola si se llena el pool. |
| G | adaptado (compilación ARM) | Animación de muerte y pantalla simple ES/EN con área/subárea/kills y reinicio por A; no reproduce roadmap/causa/persistencia original; no se ejecutaron host tests ni dispositivo. |
| H | pendiente | Portal y transición no implementados. |

## Estado consolidado Hito 4B-2 (compilación únicamente)

| Etapa | Estado | Alcance realmente verificado |
|---|---|---|
| A | adaptado, compila ARM | Selector/HUD ES-EN; ancho visual/host sin verificar. |
| B | adaptado, compila ARM | Bullet1/2 con tabla fuente; colisión/bounce no validada en host/dispositivo. |
| C | adaptado, compila ARM | Frames y animación; otros enemigos/IA y visual pendientes. |
| D | adaptado, compila ARM | Iconos y capacidades conectados; no prueba visual/host. |
| E | adaptado, compila ARM | Población normal Desert, cola, lógico, grid, culling, stress; RNG source y branches loops/styleb/crown/TutCont incompletos. |
| F | adaptado parcial, compila ARM | HP/ammo básico para perfiles con scrDrop; no AmmoDecideType completo, sin drops pendientes de cola (el pool-full se encola), coronas/mutaciones/otros tipos incompletos. |
| G | adaptado parcial, compila ARM | Animación Fish y resumen simple; no roadmap, causa, save/desbloqueos ni menú original. |
| H | adaptado parcial, compila ARM | Portal lógico y transición normal; no sprites/audio/FX, rutas secretas/HQ/Oasis ni animación fiel. |

Pruebas de host: no ejecutadas (runner sin gcc/clang/cc). `test_gameplay.c` pasó análisis sintáctico por compilador ARM, y builds ARM terminaron 0. No se ejecutó el `.3dsx` en Azahar/Citra ni Old 3DS. Este estado no es “Hito 4B-2 cerrado”.

> **Estado vigente:** consulta la tabla consolidada al final de este archivo; los estados anteriores son snapshots históricos y pueden estar superados. Solo “compila ARM” está validado para las etapas listadas; host tests y hardware no se ejecutaron.

## Hito 4B-3 — Punto de Prueba 1 (host y build verificados, consola pendiente)

| Parte | Estado | Evidencia / límite |
|---|---|---|
| HUD portable, FPS inicial y formatos | adaptado | 9/9 suites host pasan; checker valida 10 printf. La pantalla 320px aún requiere verificación física. FPS inicial usa `--`. |
| Bullet2 vida/fade y pool de proyectiles | adaptado | Tests host cubren 203 perdigones y vida derivada del fade. Fricción y destrucción siguen semánticamente traducidas a ticks; movimiento de `move_bounce_solid` no es exacto bit a bit. |
| Sprites de arma, balas, fade, casing y pickups | adaptado | Pipeline generó 16 atlas con cero sustituciones de sprites fuente; `.t3x` compiló. Sin revisión visual de esta build. |
| Retroceso de Revolver/Machinegun/Shotgun | adaptado | Valores leídos automáticamente de las ramas GML citadas en `WEAPONS_SOURCE_NOTES.md`; test host verifica valores y decay en tick lógico (no frame de Draw). |
| Orden de dibujo de wall tops / colisión de máscaras | adaptado | Orden cotejado contra Draw GML; host test 200 semillas/60 ticks. Profundidad y píxeles en Old 3DS no verificados. |
| Punto de Prueba 2 (población/animaciones/GameOver) | adaptado parcial | Regresión MaggotSpawn + burst diferido; 10/10 host PASS y `.3dsx` compila. El inventario de todo el mundo contiene 69 objetos descendientes de enemy no jefe; roster generado desde `scrPopEnemies`. No todos los perfiles, animaciones ni GameOver se implementan aquí; consola pendiente. |
| Enemigos no-jefe de otras zonas (alcance nuevo del usuario) | pendiente | Inventario de 69 perfiles y spawn candidates de 13 áreas generado en `WORLD_ENEMY_INVENTORY.md`; no se implementó su IA/población global. Evitar simulación genérica no cotejada con los eventos GML. |
| Punto de Prueba 3 (portal fiel/IA cotejada) | pendiente | No iniciado. |

Validación real: GCC ejecutó las 9 suites en PASS, Node checker pasó, smoke test pasó y `make all` ARM terminó con código 0 y sin warnings nuevos. No hay verificación Azahar/Citra/Old 3DS para esta actualización; por eso ninguno de los aspectos visuales se etiqueta `portado (fiel)`.

## Estado vigente — 4B, correcciones + porción de G/H (2026-12-10)

| Componente | Estado | Evidencia / adaptación pendiente |
|---|---|---|
| Filtro Circle Pad sin drift | adaptado | Deadzone hardware 0.12 no proviene del juego; input host probado, consola de este build pendiente. |
| Drops Ammo/HP automáticos | adaptado | Radio 32 y paso 6 provienen de `AmmoPickup/HPPickup Step_0.gml`; contacto de máscara 8 px/grid wall son aproximaciones; host probado. B queda solo para armas. |
| Desaparición de pickups | adaptado | `sprSmallChestFade` y speed 0.4 fuente integrados al atlas/NtRing; host prueba que se programa; consola pendiente. |
| GameOver (G) | adaptado | Animación Fish existente, HUD ES/EN resume área/subárea, bajas/muertes, A reinicia. Roadmap, deathcause, persistencia/desbloqueos y botones GML no portados. |
| Aparición/posición del portal (H) | adaptado | Solo desde cadáver cuyo Animation End detecta contador lógico cero; espera 30 ticks; usa ubicación móvil del cadáver. No aparece sin cadáver elegible. Colisión cadáver-wall aproximada. |
| Sprite/animación/entrada portal | adaptado | Spawn/idle/disappear desde atlas; atracción y temporizadores source conectados. Sin audio, FX/luz, blockers completos ni rutas secretas/HQ/Oasis. |
| Suite host/checker/smoke | adaptado | 10/10 suites PASS; MinGW sin sanitizers; HUD checker PASS. |
| `.3dsx` ARM | adaptado | `make all` exit 0. No es prueba de ejecución real. |
| Verificación física build actual | pendiente | A-C compila y pasa host; la prueba de consola de A-C queda pendiente antes de D. |

## Hito 4C — alcance autorizado (estado inicial)

| Grupo | Estado | Motivo |
|---|---|---|
| Mapa debug por celdas con dummy invulnerable | pendiente | Etapa A aún no implementada. GML tiene `TutorialTarget` y `Dummy`, pero ambos heredan `enemy` y son destruibles; la invulnerabilidad del dummy de debug será adaptación documentada. |
| Cuatro armas adicionales | adaptado | Base de Crossbow, Grenade Launcher, Plasma Gun y Shovel existe. Shovel fan corregido según `scripts/scrFire/scrFire.gml:194-205` y con regresión host. D no es fiel/completa: quedan diferencias de Bolt, Grenade, Plasma, máscaras/áreas, efectos y variantes; la nueva build no tuvo validación de consola. |
| Cofres y mimics | pendiente | Auditoría parcial en `CHESTS_SOURCE_NOTES.md`; entidades, generación de cofre, contenido generado desde GML e IA de mimics aún no implementados. |
| Enemigos no-jefe globales/loops y población | pendiente | Etapas F-G no iniciadas; `WORLD_ENEMY_INVENTORY.md` es inventario, no evidencia de port. |
| Selector de personajes sin habilidades | pendiente | Etapa H no iniciada; cada sprite/absorción debe cotejarse con GML. |

| Etapa A del Hito 4C | Estado | Evidencia/límite |
|---|---|---|
| Selector de inicio + galería debug de enemigos ya perfilados | adaptado | Host tests 10/10, HUD checker 14 formatos, smoke y build ARM exit 0. Una celda activa por perfil; solo roster de área 1 ya en `nt_area1_enemy_data`, no inventario completo. Daño/ammo/drops/portal deshabilitados en modo debug; tiros del jugador atraviesan muro. Dummy geométrico placeholder por integrar `sprTargetIdle`. Old 3DS pendiente. |

## Hito 4C A-C: cierre técnico

| Área | Estado | Evidencia / límite |
|---|---|---|
| Mapa debug por celdas + dummy invulnerable | adaptado | Una celda por perfil actualmente disponible del área 1; R/L cambia, X reinicia y B vuelve. El dummy/contención son propios de la build. Host 10/10 y ARM compila; consola pendiente. |
| Errores Sniper/MeleeBandit/JungleFly/BigMaggot | adaptado | Regresiones host de explosión, melee, movimiento/ammo y selección styleb. Lógica completa aún no equivale al GML; ver ENEMIES_SOURCE_NOTES. |
| Portal y absorción | adaptado | Tests verifican 31+25 ticks (endgame 30 decrementado hasta <0), orden de estados/dibujo y tile Wall→Floor con colisión sintética. Sin validación consola; faltan FX GML. |
| Cuatro armas, cofres/mimics, enemigos globales, selector de personajes | pendiente | Etapas D-H no iniciadas; checkpoint consola A-C antes de continuar. |



## Hito 4C — defectos A-C reportados y corrección local

| Componente | Estado | Evidencia / límite |
|---|---|---|
| JungleFly proyectil FiredMaggot | adaptado | Gating de distancia >96 tomado de `JungleFly/Alarm_1.gml:5-14`; geometría debug corregida y test host de disparo. Consola pendiente. |
| BigMaggot al morir | adaptado | `BigMaggot/Destroy_0.gml:1-4`; prueba host asegura seis hijos diferidos. RNG de direcciones sigue propio. |
| Barrel área 1 | adaptado | Destructible tipo prop; fuente `Barrel/Create_0.gml:1-11`, Destroy `:1-8`, spawn `scrPopEnemies.gml:30-35`. Pool crítico comparte storage de enemigos; no altera contador lógico. Falta revisar visualmente en consola. |
| Armas de Bandit/Sniper/MeleeBandit, aviso, Explosion | adaptado | Sprites de GML añadidos al atlas Desert, test suite y build ARM; console check pendiente. |
| Vida de drops Ammo/HP | adaptado | Base loops=0 traduce `Create_0.gml:4`, blink `Alarm_0.gml:1-10`, expiración y fade testeados. Crown/loop/custom-mode multiplicadores no portados. |
| Absorción Fish en Portal | adaptado | Ángulo de apuntado desacoplado y center pivot en citro2d; build ARM compila; solo Old 3DS puede confirmar el defecto visual. |
| host/checker/smoke/ARM | adaptado | 10/10 suites PASS, HUD checker 14 calls PASS, smoke dentro del runner; ARM build exit 0. Sin prueba emulador/consola. |
| Etapa D | pendiente | No iniciada; esperar revisión de consola A-C antes de proseguir. |

## Revisión de correcciones (10-dic-2026; no equivale a certificación completa)
| Componente | Estado | Diferencia / evidencia |
|---|---|---|
| Player weapon flip | adaptado | Convención anterior restaurada; cambio necesita validación visual Old 3DS. |
| Sprites/armas de Bandit, Sniper, MeleeBandit | adaptado | Orígenes extraídos y eje source-facing separados; kick/`wkick` exacto pendiente. |
| Animación de cuerpo en estado FIRE | adaptado | Si el atlas no trae fire frames, el renderer conserva walk/idle; corresponde a objetos cuyo Draw no cambia el sprite corporal, pero requiere consola. |
| Shovel HeavySlash | adaptado | Frames reales de `sprHeavySlash`, 3 slashes y animación; tiros/colisión aún no son paridad total. |
| JungleFly burst | adaptado | Seis tiros según Alarm_1/Alarm_2; prueba host incorporada, visual hardware pendiente. |
| Grenade Launcher fuse/bounce/explosion | adaptado | Fuse y coeficientes extraídos; radio/máscara/efectos secundarios son aproximados/TODO(source). |
| Corpse MaggotSpawn | adaptado | Movimiento base y rebote wall; bonificación mutación no implementada. |
| Sprite Gallery accesible en cualquier área | adaptado | Atlas del área 1 se carga temporalmente y se restaura el área previa; build feature, no mecánica original. |


### Estado posterior a feedback sobre Slash/portal (10-dic-2026)

| Componente | Estado | Evidencia/límite |
|---|---|---|
| Abanico Shovel Slash | adaptado | Corrige tres tiros alineados a -60/0/+60 grados, según scripts/scrFire/scrFire.gml:194-205; suite host 10/10. Revisión visual Old 3DS pendiente. |
| Draw del jugador delante del portal | adaptado | objects/Portal/Collision_Player.gml pone depth del Player delante; test verifica orden en draw callback. Build ARM compila; revisión visual Old 3DS pendiente. |
| Etapa D (armas añadidas) | adaptado | Perfiles básicos/disparo disponibles; Bolt/Plasma/Grenade y efectos/mascaras no tienen paridad completa. |
| Etapa E (cofres/mimics) | pendiente | Sin implementación runtime; no marcar como realizado. |

