# Continuación vigente — corregir y validar 4B G/H antes de 4C

El usuario confirmó que el checklist del build previo estaba completo en Old 3DS. Luego reportó deriva del jugador sin input, Ammo/HP que no deben requerir B (deben auto-atraerse/recogerse) y portal que debe aparecer donde queda el último cadáver que dispara su evento de fin de animación. También recordó que faltaban etapas G y H. El build actual es nuevo; esa validación previa no lo cubre.

## Cambios y pruebas actuales

- Deadzone de Circle Pad 0.12 (adaptación de hardware, no valor de gameplay), con test host.
- Ammo/HP automáticos: atracción GML de 32 px a 6 px/tick (sin mutaciones; si existe Portal atrae a cualquier distancia), render de sprite y `sprSmallChestFade`; B sigue para armas únicamente. El contacto de máscara de pickup todavía es aproximado.
- Portal candidato solo tras fin de animación de cadáver con enemigos lógicos en cero; espera GML 30 ticks y fija ubicación del cadáver al vencer el timer. Sin cadáver elegible no hay portal. Sprites de portal spawn/idle/disappear añadidos al atlas. Transición normal sigue en 90 ticks y se oculta Player al cabo de 30.
- GameOver parcial: resume área/subárea/kills/deaths en ES/EN y reinicia con A. Roadmap, deathcause, save, desbloqueos y opciones originales no portados.
- Salidas reales: `make test` 10/10 suites PASS; GCC UCRT64 sin sanitizers. HUD checker: 12 formatos PASS. Build devkitARM: exit 0, `.3dsx` generado. Ninguna prueba del build nuevo en emulador/consola.

## Checklist Old 3DS requerido

1. Sin tocar Circle Pad y sin proximidad a portal: Fish no debe desplazarse. Al acercarse a portal puede atraerlo (eso sí es comportamiento original).
2. Dejar Ammo/Health en el suelo y acercarse: deben moverse hacia Fish, recogerse automáticamente y mostrar fade; B no debe ser necesario. B aún recoge armas de prueba.
3. Matar al último enemigo: portal aparece en la posición final del cadáver tras la demora de 30 ticks, no en la salida procedural. Sin cadáver/enemigo de prueba, portal no aparece.
4. Entrar al portal: spawn/idle/disappear se ve, atrae jugador, oculta jugador y cambia de área tras la espera; comprobar HUD death summary ES/EN y reinicio A.
5. Revisar FPS, layout inferior, estabilidad/memoria y `sdmc:/nt3ds_log.txt`.

No empezar 4C ni hacer más cambios visuales/entrada/memoria hasta recibir este resultado. Reportar idioma, área/subárea, semilla, qué check falla y log SD. Fuentes detalladas: `PICKUPS_SOURCE_NOTES.md`, `PORTAL_SOURCE_NOTES.md`, `GAMEOVER_SOURCE_NOTES.md`, `HITO4B2_REPORT.md`.

## Hito 4C — Etapa A por iniciar

El usuario autorizó una ampliación a 4C: mapa debug, 4 armas adicionales, cofres/mimics, enemigos no-jefe de todas las zonas y loops, población/spawns y selector de personajes sin habilidades. Se actualizó `AGENTS.md`; jefes, habilidades, mutaciones, XP y audio permanecen fuera.

La respuesta inicial de 4C solo ejecutó pruebas base: `make test` 10/10 PASS en GCC (sin sanitizers). No hizo checker, smoke separado ni build ARM después de cambios porque aún no hay cambios de gameplay; tampoco hay prueba de consola. `HITO4C_REPORT.md` registra el texto de salida.

Antes de codificar el mapa debug, recordar: GML sí tiene `TutorialTarget` (Create HP 2, máscara mskBandit, heredado de enemy) pero muere; `Dummy` tiene HP 1000 y sprite `sprTargetIdle`, repone HP/posición en Step, pero hereda de enemy y tampoco es literalmente inmortal. Usar uno con protección del modo debug sería adaptación, no fidelidad estricta. IA del core actual persigue al jugador y los tiros hostiles dañan al jugador, por lo que la galería requiere un objetivo dummy dedicado y aislamiento real de proyectiles/explosiones/hijos, no solo celdas dibujadas.

Estado Git observado: commit `3a9005de resourcepack loader fixes:` y >1000 cambios/untracked preexistentes. No revertir ni comitear la masa de cambios. En esta respuesta solo se modificaron AGENTS.md, HITO4C_REPORT.md y este archivo; continúe trabajando por archivos acotados y registre cualquier límite.

Siguiente: cerrar etapa A con menú de modo, layout de celdas/páginas por zona para los enemigos realmente portados, dummy inmortal solo en debug, activación/culling por visibilidad, reset de celda, ataques hostiles contenidos, tiros del jugador que atraviesen paredes debug y sin daño/consumo; añadir suite host. Ejecutar el flujo completo AGENTS antes de pasar B.

## Hito 4C — Etapa A cerrada técnicamente; prueba consola pendiente

Mapa debug incorporado al selector inicial posterior al idioma. Un enemigo de los perfiles disponibles área 1 por página/celda sellada; R/L cambia, X reinicia, B vuelve. Core testea celda/límites, no-daño/ammo, pared atravesada por tiro del jugador y cambio de perfil. Dummy es target fijo visible con placeholder; las IA portadas de Maggot/perfiles generales apuntan a su posición. No hay daño del jugador, consumo de ammo, drops ni portal en debug. Host 10/10, checker 14, smoke integrado, ARM build código 0 sin warnings final. No consola todavía. Ver `HITO4C_REPORT.md`.

El paso siguiente autorizado es investigar y corregir Etapa B (Sniper, MeleeBandit, JungleFly, BigMaggot) con sus eventos GML antes de codificar. No etiquetar la implementación de esos perfiles como fiel por el mero hecho de aparecer en la galería.

## Hito 4C — checkpoint de prueba 1 (A-C)

### Solicitud del usuario

Amplió el port para incluir mapa debug, corregir Sniper/MeleeBandit/JungleFly/BigMaggot y portal/absorción. Pidió cerrar primero A-C y parar con checklist de consola antes de las etapas D-E. Las observaciones heredadas Ammo/HP automáticos y GameOver/reinicio también deben volver a probarse en consola. Siguen excluidos jefes, habilidades, mutaciones, XP y audio.

### Trabajo realizado en esta respuesta

- **Etapa A**: modo Enemy Debug Map desde selector inicial; una celda por perfil área 1, dummy fijo invulnerable, control de página y reinicio, aislamiento de daño/ammo. `nt_game_debug_cell_start` construye cell walls/floor. Es adaptación (placeholder target, roster limitado, IA sigue aproximada).
- **Etapa B**: JungleFly ahora acelera cada Step (GML `objects/JungleFly/Other_10.gml:3-9`) y empieza ammo 3 (`Create_0.gml:22`). MeleeBandit dispara EnemySlash después de su aviso y representa `sprPipe` con líneas. Sniper crea efecto al morir, hace daño 5/knockback 6 dentro de máscara source. BigMaggot styleb corregido según `FloorMaker/Create_0.gml`, `rng_float`, `rng_next_float`, `rng_m` y tabla de `scrPopEnemies`; RNG no es secuencia GameMaker y FloorMaker ownership no se guarda. Identificado que impostor muerto es `MeleeFake` (distinto de MeleeBandit), no se fusionaron.
- **Etapa C**: Fish atraído, rota y usa hurt mientras está dentro del portal, luego se oculta; Portal desaparece después y es lo último dibujado antes de carga. Counts de fuente: spawn 3 frames, idle 5, disappear 10 a .4 speed. Se copian tiles a buffer mutable; test artificial de Portal/Wall pasa tile Wall→Floor y crea placeholder FloorExplo. En flujo normal el portal aparece en Floor y no destruye pared.
- Actualizados `AGENTS.md` raíz y `nt-recreated-public/AGENTS.md`, `HITO4C_REPORT.md`, `PORT_COVERAGE.md`, `PORT_NEXT_STEPS.md`, `ASSET_AUDIT.md`, `ENEMIES_SOURCE_NOTES.md`, `PORTAL_SOURCE_NOTES.md`.

### Verificación real

Desde `nt-recreated-public/nt3ds`, comando `make test`:

```text
sh tools/run_host_tests.sh
Host compiler: gcc
Sanitizers unavailable; running tests without sanitizers.
[test] test_pool ... PASS
[test] test_input ... PASS
[test] test_language ... PASS
[test] test_hud ... PASS
[test] test_entity ... PASS
[test] test_levelgen ... PASS
[test] test_gameplay ... PASS
[test] smoke_test ... PASS
Headless smoke passed: init, level, 30 ticks, ES/EN HUD states, enemy death, next level, player death/restart.
[test] test_world_collision ... PASS
[test] test_population ... PASS
10 de 10 suites PASS; 0 FAIL.
```

`node nt-recreated-public/nt3ds/tools/check_hud_formats.js`: `printf format check passed: 14 calls; literal formats and argument counts match.` ARM `make all` desde la raíz terminó código 0; compiló main.c + nt_gameplay.c, enlazó ELF y produjo `nt3ds_runtime.3dsx`, sin warnings en salida final. No ejecutado en Old 3DS/Azahar/Citra.

### Hallazgos/limitaciones para otro modelo

- `MeleeFake` es objeto independiente con padre `prop`; su despertar y spawn no significan que MeleeBandit se haga el muerto.
- La línea del Sniper, arma MeleeBandit, hit warning, Explosion, GroundFlame, FloorExplo y dummy usan placeholders geométricos; están listados en `nt3ds/ASSET_AUDIT.md`.
- Efectos de portal PortalShock/PortalClear, iluminación, audio, blockers completos y variaciones quedan sin portar.
- No iniciar Etapa D hasta que el usuario confirme checklist visual en consola (requisito AGENTS para cambios de inicio/HUD/render/gameplay; además checkpoint declarado por el usuario).

### Próximo paso

Usuario debe instalar el `.3dsx` y verificar lista de consola en `nt-recreated-public/nt3ds/HITO4C_REPORT.md`. Especialmente selector/celdas debug, cuatro defectos enemy, orden portal Fish→portal→carga, más pickup Ammo/HP automático y pantalla de muerte/reinicio. Al recibir resultado, corregir antes de D.

Corrección posterior a la primera redacción: al comprobar `Portal/Step_0.gml:23-26` se confirmó que `endgame=30` se decrementa y el Player se oculta al ser **menor que cero**, no al ser cero. El conteo discreto es 31 ticks. La atracción del Player sigue durante ese tiempo, y el fade de portal ocurre después durante 25 ticks (10 frames × .4). La implementación y test se actualizaron; build/host final PASS.

## Hito 4C A-C — revisión posterior a prueba de consola (2026-12-10)

Corregí las observaciones sobre JungleFly (galería lo colocaba dentro del umbral que impide disparar), BigMaggot (faltaba burst de hijos en Destroy), Barrel (prop no modelado/branch de spawn truncada), sprites de arma/aviso/explosión, expiración Ammo/HP y pivot/ángulo del Fish al portal. Los cambios están detallados con referencias GML en `nt3ds/HITO4C_REPORT.md` y `nt3ds/ENEMIES_SOURCE_NOTES.md`.

Tests host completos: 10/10 PASS con GCC, sin sanitizers; HUD checker 14 llamadas PASS; build ARM final exit 0 y `.3dsx` generado. No hay resultado de esta build en consola/emulador. Etapa D queda bloqueada por checkpoint práctico: el usuario debe revisar los seis puntos listados en HITO4C_REPORT antes de iniciar D. Barrel se adapta como prop en pool crítico y no cuenta en el contador lógico de enemigos. Pendientes visuales conocidos: `sprLaserSight` todavía es línea, GroundFlame/efectos secundarios y target de debug.

## Hito 4C — D/E en progreso, no comenzar F

Última solicitud: corregir orientación de armas enemigas, ataque MeleeBandit (arma/aviso/slash), ráfaga GoldScorpion, posición de muerte de Barrel/Sniper; hacer Sprite Gallery opción del menú inicial y START retornar al selector; avanzar 4C D-E.

Cambios recientes: generator de siete perfiles (Crossbow, Grenade Launcher, Plasma Gun, Shovel desde GML); render por sprites atlas y pickups debug de las siete armas; orientación por escala local de GML; MeleeBandit `wepangle`/flip extraídos por generator; Golden Scorpion 60 EnemyBullet2 diferidos; corpses Barrel/Sniper parados; gallery localizada por tabla ES/EN y START retorna a pre-game. `CHESTS_SOURCE_NOTES.md` contiene investigación, pero no hay implementación E.

Última suite host: `make test` 10/10 PASS, GCC, sin sanitizer; smoke incluido. HUD checker 15 llamadas PASS. Build ARM forzado final terminó con código 0 y enlazó `.3dsx`; no warnings visibles. No probado en consola/emulador.

Pendiente de fidelidad: Grenade Launcher aún no rebota ni ejecuta alarma 60/explosión según `Grenade/Collision_Wall.gml:14-22`, `Alarm_0.gml:1`, `Destroy_0.gml:8-11`. GoldScorpion aún no crea 5 AcidStreak, solo la ráfaga de 60 EnemyBullet2. D no se cierra. E pendiente de código: terminar revisión de padres `chestprop/enemy/hitme`, scripts de contenido, spawn/pool de cofres, assets, reglas por área/loop, tres Mimics y pruebas. No avanzar a F.

Al retomar: releer `AGENTS.md`, `HITO4C_REPORT.md`, este archivo y `CHESTS_SOURCE_NOTES.md`; repetir host + HUD checker + smoke (incluido en host) + ARM; completar fidelidad de proyectiles o dejar como pendiente; luego implementar E antes de pedir validación visual 4C D-E.

Actualización final de verificación posterior a Slash animado: `make test` 10/10 PASS; HUD checker 15 calls PASS; `make -B all PYTHON='C:/Users/doove/OneDrive/Documentos/NT_3DS/.venv/Scripts/python.exe' NODE=node` exit 0 con 16 atlas y `.3dsx`. El usuario debe revisar en consola antes de continuar por los cambios de selector y render. Luego completar D (Grenade rebote/fuse/Explosion y 5 AcidStreak GoldScorpion, o documentar sus adaptaciones) y solo después E; F no iniciado.

## Estado al 2026-12-10 — correcciones solicitadas en 4C
- PLAYER: restaurado el comportamiento de espejo que ya funcionaba; no aplicar flip enemigo al player.
- ENEMIGOS: base draw conserva idle/walk al atacar si el recurso no tiene frames FIRE; escala de arma ahora usa origen real y eje GML.
- SHOVEL: atlas incluye sprHeavySlash; genera los tres proyectiles/ángulos según GML y anima a .4/tick.
- JungleFly: fire_ticks ya no colapsa el burst a un tiro; regresión valida seis FiredMaggot.
- Grenade Launcher: rebote/factor 0.6, fricción 0.1, fuse 60 y creación de Explosion implementados como traducción parcial; radio exacto/máscara y comportamiento console todavía pendientes.
- MaggotSpawn corpse: GML sí da impulso y rebota contra Wall; Impact Wrists (+8 speed) es la única bonificación de mutación hallada. Sin mutaciones, conservar impulso. Test host cubre.
- Gallery: opción carga atlas área1 de forma temporal sin requerir área actual=Desert, y restaura atlas al salir.
- Final PC: make test 10/10 PASS sin sanitizers; HUD checker 15 PASS; ARM build compiló en build forzado y recompilación incremental sale 0/up-to-date. No probado en 3DS/emulador.
- Siguiente paso antes de nueva etapa: usuario confirma los ocho chequeos visuales en HITO4C_REPORT.md. D/E parciales, cofres/mimics pendientes, F no iniciado.
Git base: `nt-recreated-public` HEAD `3a9005de`; el checkout ya está ampliamente sucio (más de mil entradas) y `nt3ds/` es no rastreado. No se hizo reset/clean/commit; preservar todo.

# Continuación Hito 4C tras feedback Slash/portal (10-dic-2026)

- Usuario confirmó funcionalidad general y reportó que melee Slash parece un proyectil recto; también pidió que Fish se vea por encima del portal al entrar.
- Slash de Shovel fue ajustado a tres ángulos -60/0/+60 según `scripts/scrFire/scrFire.gml:194-205`. Draw callback coloca Fish después del portal conforme al depth de `objects/Portal/Collision_Player.gml`.
- `make test`: 10/10 PASS con GCC, sin sanitizers; HUD checker 15 llamadas PASS; build devkitARM exit 0 con `.3dsx` enlazado. La revisión de esta versión en Old 3DS está pendiente.
- D: perfiles básicos de las cuatro armas añadidas están presentes, pero Crossbow/Plasma/Grenade aún no son fieles a todos los eventos de projectile; ver `WEAPONS_SOURCE_NOTES.md`.
- E: cofres/mimics siguen pendientes. Se amplió `CHESTS_SOURCE_NOTES.md`: falta tabla de recompensas/types generada desde GML, lógica `scrDecideWep`, scripts de ammo (resolver rutas), eventos completos heredados de `chestprop`, `enemy`, `hitme`, generación y variantes por área/subárea/loop. No pasar a F ni marcar E como portado.

## Hito 4C — Etapa E corregida y cerrada técnicamente (11-dic-2026) — Punto de Prueba 2 pendiente de consola

- **Cambios cerrados en PC y ARM**:
  - Galería de sprites animada a 30 Hz cuando se entra desde el menú inicial (+ estado `tell` como 6.º estado).
  - Generación de cofres fiel al flujo `scrPopChests`: siempre genera cofre de armas + cofre de munición en niveles normales (excluyendo `campfire`, `vault`, `hq` final), más `BigWeaponChest` (progresión `nochest` vía `nt_game_on_level_advance`), `CursedBigChest` (`cursed_caves`), `GiantWeaponChest` (`crib`, 6 armas adaptado), `AmmoChestMystery` y `HealthChest` condicional (`hp < max_hp/2`).
  - Sprites reales de todos los cofres (cerrados 7 frames con wrap, `FXChestOpen` 8 frames, `ChestOpen` persistente en `opened_chests[]`).
  - Eliminadas las armas de prueba del spawn normal; loadout real de 2 ranuras (inicio solo con Revolver + 120 balas, `Y` alterna primaria ↔ secundaria en juego normal y cicla las 7 en Mapa Debug, `B` recoge/intercambia con bonus 2× ammo una sola vez); drops de enemigos incluyen `weapon_chance` y los 5 tipos de ammo; armas en el suelo animan brillo de 7 frames y rotación con sprite real de las 7 armas.
  - Mimics (`Mimic`, `WepMimic`, `SuperMimic`) empaquetados en los 16 atlas (`mimic_sprites[3]`), y en Mapa Debug colocados a 32 px del dummy (`< 48 px`) con `alarm_ticks = 15` para mostrar `tell` antes de despertar y perseguir.
- **Verificación real**: `make test` 10/10 PASS (GCC UCRT64, sin sanitizers, smoke incluido), `check_hud_formats.js` 15 llamadas PASS, `make -B all` devkitARM exit 0 con 16 atlas (0 placeholders) y `nt3ds_runtime.3dsx` enlazado. No ejecutado en Old 3DS ni emulador.
- **Siguiente paso obligatorio**: el usuario debe probar el nuevo `nt3ds_runtime.3dsx` en Old 3DS siguiendo el **Checklist Punto de Prueba 2 (D-E)** en `nt-recreated-public/nt3ds/HITO4C_REPORT.md`. **No iniciar Etapa F** hasta recibir el resultado de consola.

## Hito 4C — Etapas F y G cerradas técnicamente (11-dic-2026) — Punto de Prueba 3 pendiente de consola

- **Punto de Prueba 2 (D–E)**: confirmado completo en Old 3DS por el usuario.
- **Etapa F y G cerradas en PC y ARM**:
  - 57 enemigos no-jefe de las 13 áreas generados desde GML (`generate_enemy_data.js`), con sprites reales empaquetados por zona en los 16 atlas (`prepare_area_assets.py`, 0 placeholders) y accesibles en Mapa Debug (carga automática del atlas de su zona).
  - 16 familias de IA en `nt_gameplay.c` (incluyendo explosiones de `Exploder`/`ExploFreak`/`ExploGuardian`/`SnowTank`/`GoldSnowTank`, invocaciones de `Ratking`/`RatkingRage`/`Necromancer`, y ajuste `Mimic` `max_speed = 2.0f`).
  - Tabla de 200 spawns de las 13 áreas (`nt_world_spawn_choices[]`) + `nt_game_spawn_area_population` con densidad `scrPopulate.gml:19,183-199` (`random(10+hard)<hard` + mínimo `3+hard/1.5`).
  - Presupuesto de memoria estática medido: `sizeof(NtGame) = 123,312 B (120.42 KiB)` con límite propuesto de **64 enemigos activos + 512 en `NtSpawnQueue`** (0 descartes).
- **Verificación real**: `make test` 10/10 PASS (GCC UCRT64, sin sanitizers, smoke incluido), `check_hud_formats.js` 15 llamadas PASS, `make -B all` devkitARM exit 0 con 16 atlas (0 placeholders) y `nt3ds_runtime.3dsx` enlazado. No ejecutado en Old 3DS ni emulador.
- **Siguiente paso obligatorio**: el usuario debe probar el nuevo `nt3ds_runtime.3dsx` en Old 3DS siguiendo el **Checklist Punto de Prueba 3 (F–G)** en `nt-recreated-public/nt3ds/HITO4C_REPORT.md`. **No iniciar Etapa H (selector de personajes)** hasta recibir el resultado de consola.

## Hito 4C — Correcciones de revisión Punto de Prueba 3 (11-dic-2026)
- Corregidos todos los puntos reportados en consola: vida de `EnemySlash`/`PopoSlash`/`Slash` (8 ticks), 17 sprites reales de proyectiles/escudos en los 16 atlas, habilidades fieles de `GoldSnowTank`, `SnowBotCar`, `Ratking`/`RatkingRage`, `Inspector`/`EliteInspector`, `Shielder`/`EliteShielder`, `EliteGrunt`, `JungleAssassin`, `InvLaserCrystal`, `InvSpider`, `SELECT+Y` con enemigo nativo por área, `area_crib` según `GenCont/Alarm_2.gml:28-105`, `RadChest`/`RadMaggotChest`, `GoldBarrel`, y Galería de sprites de todas las zonas accesible solo desde el menú inicial (sin `SELECT+X`).
- Verificación real: `make test` 10/10 PASS, `check_hud_formats.js` 15 llamadas PASS, `make -B all` devkitARM exit 0 (16 atlas, 0 placeholders, `nt3ds_runtime.3dsx`). No probado en consola todavía.
- **Segunda pasada 1:1 GML (11-dic-2026)**: regla 1:1 añadida a `AGENTS.md`; `RadChest`/`RadMaggotChest` cambiados a `ExploderExplo` visual sin daño; `Slash`/`EnemySlash` con `friction=0.1`, `lifetime=8`, cleave multi-enemigo, sin muerte en pared y desvío de balas; `SnowBotCar` transforma `enemy->source` a `SnowBot` al lanzar coche (`instance_change`); Palace 7-3 genera las 4 alcobas de generadores conectadas (`400` celdas, sin recorte en 64×64); semilla aleatoria al iniciar y al morir; separación mínima `14 px` en spawn; eliminado punto amarillo de salida. `make test` 10/10 PASS, HUD checker 15 PASS, `make all` ARM exit 0 (`nt3ds_runtime.3dsx`). No probado en consola todavía.
- Siguiente paso: validación del usuario en Old 3DS; al confirmar, iniciar **Etapa H (selector de personajes)**.


## Hito 4C — Etapa H completada técnicamente (pendiente prueba en Old 3DS) (11-dic-2026)
- Implementado selector de los 12 personajes jugables (`nt_character_data.h/.c`, `nt3ds_characters.t3x`, `nt3ds_charselect.t3x`) con barra inferior `sprCharSelect`, splash `sprBigPortrait`, banner `sprCharSplat`, vista previa `Idle` animada, descripciones ilustrativas Pasiva/Activa desde `scrRaces.gml`, y animaciones completas (`Idle`/`Walk`/`Hurt`/`Dead` + absorción en portal) para todos los mutantes.
- Añadidas las 12 armas enemigas fuera de Desert + `PopoNade` (`Grunt`), transformación `Ratking → RatkingRage`, retroceso de `Grunt` (`<= 48 px`) y fix de culling en Mapa Debug.
- Verificación ejecutada: `make test` **10/10 PASS** (GCC 16 UCRT64, sin sanitizers), `check_hud_formats.js` **20 calls PASS**, ARM `make all` **exit 0** (18 atlas `.t3x`, 0 placeholders, 0 warnings nuevos, `nt3ds_runtime.3dsx` generado). **No probado en Old 3DS ni emulador.**
- Próximo paso: el usuario debe validar el **Checklist de consola — Etapa H** en `nt-recreated-public/nt3ds/HITO4C_REPORT.md` antes de abrir el siguiente hito (jefes, habilidades, mutaciones, XP o audio según autorice).


## Hito 4C — Cierre final listo para validación en Old 3DS (11-dic-2026)
- Completadas las habilidades 1:1 restantes (`Guardian` 3× `GuardianBullet` + teleport, `DogGuardian` carga + salto, `Salamander` flujo sinusoidal, `Raven` ráfaga 3, `Grunt` roll, `Necromancer` revive cadáveres), población gradual con `scrAreaGetDifficulty`, cofres exactos en Crib (salón inferior 11×7) y supresión en Palace 7-3, fix de líneas negras entre tiles (`GPU_NEAREST` + redondeo entero de cámara/tiles), y nueva sección de **Personajes** (`L`/`R`) en la Galería de Sprites.
- Verificación real: `make test` **10/10 PASS**, HUD checker **22 calls PASS**, ARM `make all` **exit 0** (0 warnings). **Pendiente de prueba en Old 3DS para dar por cerrado Hito 4C.**


## Hito 4C — Revisión final 1:1 lista para validación en Old 3DS (11-dic-2026)
- Añadidos `Raven` vuelo (`sprRavenLift`/`Fly`/`Land`), `Necromancer` (`sprNecrogun` + `ReviveCircle`/`sprNecroReviveArea`), rayos instantáneos de `LaserCrystal`/`InvLaserCrystal`/`LightningCrystal`, `SnowBot` carga con `sprSnowBotFire`, y `SnowMan` (suelta 3 `Bandit` con skins `sprSnowBandit*` + `sprBanditGun` en Área 5). Los 61 perfiles están disponibles en el Mapa Debug.
- Verificación real: `make test` **10/10 PASS**, HUD checker **22 calls PASS**, ARM `make all` **exit 0** (18 atlas `.t3x`, 0 placeholders, 0 warnings). **Pendiente de prueba en Old 3DS.**


## Hito 4C — Auditoría total (65 entidades) y fix de iconos CharSelect completados (11-dic-2026)
- Regla de rigor obligatorio (cuestionario GML) añadida a `AGENTS.md`.
- Confirmado en GML que `Guardian` usa `spr_walk = sprGuardianIdle` (no existe `sprGuardianWalk`); añadidos `sprGuardianFire`/`sprGuardianDisappear`, `sprBanditGun` en `Jock`, `sprLaserSight` en `SnowTank`, `sprDogGuardianCharge`/`JumpUp`, estados `spr_fire` en `ExploGuardian`/`FireBaller`/`SuperFireBaller`/`Crab`/`Turtle`/`Wolf`, y los 4 enemigos no-jefe restantes (`CrownGuardian`, `PopoFreak`, `SuperFrog`, `FrogEgg` → **65 perfiles en Mapa Debug**).
- Corregida profundidad Z en `render_char_select_top()` (`C2D_SpriteSetDepth(&icon, 0.45f)`) para mostrar los 12 sprites `sprCharSelect` sobre los recuadros.
- Verificación real: `make test` **10/10 PASS**, HUD checker **22 calls PASS**, ARM `make all` **exit 0** (18 atlas `.t3x`, 0 placeholders, 0 warnings). **Pendiente de prueba en Old 3DS.**


## Hito 4C — Correcciones de densidad, cadencia, sprites Debug y HUD inferior (11-dic-2026)
- Eliminado fallback artificial de `spawn_world_branch_at()` para igualar densidad gradual del GML; corregido `Necromancer` (`primary_area_id = 6`), `SnowMan` en atlas de Área 5, `Turret` (`sprTurretIdle`), detonación de `ExploFreak` a `< 28 px`, balas enemigas dañando barriles/props, cadencias enemigas según `Alarm_1.gml`, iconos de munición corregidos (invertidos según `scrDrawPlayerHUD.gml:229`) a escala 2× y línea `3DS: %u FPS` sobre `CPU`.
- Verificación real: `make test` **10/10 PASS**, HUD checker **22 calls PASS**, ARM `make all` **exit 0** (18 atlas `.t3x`, 0 placeholders, 0 warnings). **Pendiente de prueba en Old 3DS.**


## Hito 4C — ToxicBarrel, SuperFrog, daño 1:1 sin i-frames enemigos, cadáveres, props excluidos y PopoExplosion/IDPDSpawn (11-dic-2026)
- Añadido `ToxicBarrel` (**66 perfiles en Mapa Debug**), `ToxicGas`, `SuperFrog` (veneno + 20 balas radiales), `FrogEgg` (eclosiona en `SuperFrog`), `Exploder` (8 balas radiales + cadena con `ToxicBarrel`), rotura de `RadChest`/`RadMaggotChest` al caminar sobre ellos, exclusión de props en `nt_game_live_enemies()`, eliminación de i-frames enemigos en `nt_game_damage_enemy` (restaura daño 1:1 multi-hit de Shotgun/Shovel/Machinegun/Grenade), tope de velocidad en cadáveres, `PopoExplosion` azul (8 daño) y portales azules `IDPDSpawn` en Palace.
- Verificación real: `make test` **10/10 PASS**, HUD checker **22 calls PASS**, ARM `make all` **exit 0** (18 atlas `.t3x`, 0 placeholders, 0 warnings). **Pendiente de prueba en Old 3DS.**


## Hito 4C — Pasada de fidelidad 1:1 GML (35 puntos de consola) cerrada técnicamente (11-dic-2026)
- Completados los 35 ajustes de fidelidad GML de armas del jugador (Crossbow `sprLaserSight`, Shovel alcance +14 px y reflejo de proyectiles hostiles, Grenade Launcher sin fade prematuro y con destrucción de paredes) y enemigos/props (`WaterMine` Oasis 101, `BuffGator` `EnemyFlak`→16, `Gator` aviso+6, `Exploder`/`SuperFrog` `ExploderExplo` sin explosión naranja, `SuperFrog` disparo cada 3 ticks, `FrogEgg` estático→`Exploder`, `ExploGuardian` carga 60 ticks→14 radiales, `Guardian`/`CrownGuardian` `sprGuardianDisappear` + `BigGuardianBullet`→28, `Inspector`/`EliteInspector` `sprInspectorControl` + desvío de balas, `PopoFreak` arma + ráfaga doble + 3 `PopoNade`, `SnowTank` láser + doble seno, `Turret`/`JungleBandit`/`Grunt`/`Crab`/`Raven`/`Wolf`/`Turtle`/`FireBaller`/`SuperFireBaller`/`Molefish`/`Molesarge`/`EliteGrunt`/`Shielder`/`EliteShielder`/`Jock`/`Ratking`/`SnowBot`).
- Verificación real: `make -C nt-recreated-public/nt3ds test` **10/10 PASS** (con regresiones nuevas en `test_35_item_gml_regressions` y smoke headless); `check_hud_formats.js` **22 calls PASS**; build ARM `make all` exit **0** sin warnings nuevos, 18 atlas `lz11` con **0 placeholders**, `nt3ds_runtime.3dsx` generado.
- **No probado en Old 3DS ni emulador.** Siguiente paso: validación del usuario en consola sobre los 35 puntos antes de iniciar el siguiente hito (jefes / habilidades / mutaciones / XP / audio según decida el usuario).


## Hito 4C — Pasada de fidelidad 1:1 GML (17 puntos de consola) cerrada técnicamente (11-dic-2026)
- Implementados y probados en PC los 17 puntos reportados: `DogGuardian` 3 saltos + `PortalClear`, destrucción de muros al morir (`ExploGuardian`/`DogGuardian`/`Guardian`/`CrownGuardian`), roll visible de `Grunt`/`EliteGrunt`, `ToxicBarrel` sin explosión naranja, `FrogEgg` sin retroceso (`friction=1000`), orientación de armas enemigas, corrección de doble-origen en `draw_player_weapon` (`Shovel`), escala 1:1 en balas del jugador, barrido/extents de hitboxes, brillo lento en `RadChest`, `MeleeFake`/`JungleAssassinHide`, gates/densidad GML de spawns (HQ `1/12`, Scrapyards `4/5`, Pizza Sewers 4+1), `PortalShock` + atracción de loot + invulnerabilidad en portal, e IDPD empaquetados en Palace (Area 7) además de HQ (Area 106).
- Verificación real: `make test` **10/10 PASS**, `check_hud_formats.js` **22 calls PASS**, build ARM `make all` exit **0** con **0 warnings** y 18 atlas `lz11` (**0 placeholders**). **No probado en Old 3DS ni emulador.**


## Hito 4C — Pasada de fidelidad 1:1 GML (16 puntos de consola) cerrada técnicamente (11-dic-2026)
- Implementados y verificados en PC los 16 puntos: HUD de HP (`sprHealthBar` + `sprHealthFill` + `player_last_hp` + flash hurt + `"%d/%d"`) en la derecha de la pantalla inferior, Pasada 2 de spawns sin `break` prematuro (no más zonas con 0–1 enemigos), destello blanco/negro de `PopoNade` (20 ticks) y `Grenade` (10 ticks), normalización 360° de armas jugador/enemigos + `Shovel` `wepflip`/`±120°`, reflejo melee GML `typ==0/1/2` conservando sprite original (`visual_kind`), pausas entre ataques enemigos, frames en vuelo de `Bullet1`/`Bullet2`/`Bolt`, escala `PlasmaBall`, disparo desde la boca del arma (`+8 px`), y `SnowMan`/`WaterMine` sin knockback ni fallback a punto.
- Verificación real: `make test` **10/10 PASS**, `check_hud_formats.js` **23 calls PASS**, build ARM `make all` exit **0** con **0 warnings** y 18 atlas `lz11` (**0 placeholders**). **No probado en Old 3DS ni emulador.**


## Hito 4C — Pasada de fidelidad 1:1 GML (17 puntos ronda 2) cerrada técnicamente (11-dic-2026)
- Implementados y probados en PC los 17 puntos de ronda 2: `sprExploderExplo` en vez de círculo, `EliteShielder` teletransporte sin spawn de IDPD (`bullet_hit=13`), frame 1 en vuelo en proyectiles enemigos + reflejo conservando `visual_kind`, reglas de facción IDPD (`team=3`) vs enemigos (`team=1`), anillo azul `sprIDPDPortalCharge` + blink en `PopoNade`, `Molesarge` 5 `EnemyBullet3` + `friction=0.6` en `EnemyBullet3` (`BuffGator`/`Molesarge`), `Turtle` giro `sprTurtleFire` de 50 ticks, `DogGuardian` salto inmediato en Debug con `speed=8`, rayos ramificados en `LightningCrystal`, `RatkingRage` destrucción de muros (confirmado `//instance_destroy()` comentado en GML), y pasada final de explosiones siempre encima de todos los sprites.
- Verificación real: `make test` **10/10 PASS**, `check_hud_formats.js` **23 calls PASS**, build ARM `make all` exit **0** con **0 warnings** y 18 atlas `lz11` (**0 placeholders**). **No probado en Old 3DS ni emulador.**


## Hito 4C — Auditoría global de pausas de ataque, bateo de PopoNade y sprites de proyectiles cerrada técnicamente (11-dic-2026)
- Corregida la causa raíz de disparo continuo en todos los enemigos con ráfaga (reinicio de `alarm_ticks` con los valores GML exactos al terminar `ammo == 0` en `Alarm_2`).
- Implementado bateo melee de `PopoNade` (velocidad 12, `visual_kind = 19`, `hostile = 0`, explosión aliada que daña incluso a IDPD).
- Empaquetado `sprLightning` y actualizados `NT_GAME_DRAW_ENEMY_LASER_BEAM` (`sprEnemyLaser`) y `NT_GAME_DRAW_ENEMY_LIGHTNING` (`sprLightning`) para eliminar líneas/círculos en proyectiles.
- Verificación real: `make test` **10/10 PASS**, `check_hud_formats.js` **23 calls PASS**, build ARM `make all` exit **0** con **0 warnings** y 18 atlas `lz11` (**0 placeholders**). **No probado en Old 3DS ni emulador.**


## Hito 4C — Fix de crash Luma3DS (`main.c:1838` / `C2Di_AppendVtx`) + 11 ajustes GML/UI (11-dic-2026)
- Decodificado crash Luma3DS (`PC=0x001096D0`, `LR=0x00124F50`, `FAR=0`): `C2D_Init(C2D_DEFAULT_MAX_OBJECTS * 2)` (`8192`), validación de `C2D_SpriteSheetCount` + `image.tex && image.subtex` en la barra de HP, reintento de semilla en `regenerate_level` y guarda `g_game.tiles` en `render_top()`.
- Implementados los 11 ajustes: `Salamander` `sprTrapFire` 1/tick (`hostile=22`), melee destruye `EnemyBullet2`/`GuardianBullet`/`ExploguardianBullet`/`BigGuardianBullet` (+50% drop)/`JockRocket` (explota) y batea `CarThrow`, `FireBaller`/`SuperFireBaller` exactos, escudo `Shielder`/`EliteShielder` sin bucle (`PopoShield/Other_7.gml:9-10`), `RadMaggotChest` continuo 4 frames, `WaterMine` dispersión visible y barra de vida `1.25×`.
- Verificación real: `make test` **10/10 PASS**, `check_hud_formats.js` **23 calls PASS**, build ARM `make all` exit **0** con **0 warnings** y 18 atlas `lz11` (**0 placeholders**). **No probado en Old 3DS ni emulador.**


## Estado actualizado (2026-12-11 — spawns L0/L1, Turret pop-up, Palace 7-3 cofres)
- Corregida densidad de spawns pre-loop (`55`/`70` tiles elegibles ref, `repeat(N)` independiente por iteración, `styleb` 1/6, clústeres de loop en `loops > 0`), reinicio de `g_loops=0` a `1-1` al morir/iniciar partida, retornos de zonas secretas y `L%u` en HUD.
- Implementado ciclo 1:1 de `BecomeTurret` → `sprTurretAppear` (11 frames) → `Turret` activa.
- Restaurados los 2 cofres fijos de Palace 7-3 (`WeaponChest` a `-32, -16` y `AmmoChest` a `+32, -16` del jugador).
- Verificado en PC (`10/10` PASS, HUD `23` calls PASS) y build ARM limpio (`0` warnings, `nt3ds_runtime.3dsx` actualizado). Pendiente: prueba en Old 3DS / Azahar / Citra.
