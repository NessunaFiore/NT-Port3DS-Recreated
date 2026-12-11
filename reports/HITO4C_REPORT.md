# Hito 4C — Punto de prueba 1: etapas A-C

## Alcance

Se cerraron técnicamente A (mapa debug), B (Sniper, MeleeBandit, JungleFly y BigMaggot) y C (portal/absorción). No se inició D-H. Jefes, habilidades, mutaciones, XP y audio continúan fuera.

## Etapa A — mapa debug

El selector inicial posterior al idioma permite Start Game o Enemy Debug Map. La galería abre una celda cerrada para cada perfil que ya existe en la tabla de área 1; R/L cambia, X reinicia celda y B vuelve. Dummy fijo/inmortal y aislamiento de daño/ammo son adaptaciones de la build. No se fingen portados los enemigos del inventario global; el sprite `sprTargetIdle` aún usa placeholder. Regresión `test_debug_cell_is_sealed_and_safe` comprueba límites, seguridad y disparo del jugador a través de muros.

## Etapa B — correcciones de enemigos

- **JungleFly inmóvil:** `objects/JungleFly/Other_10.gml:3-9` suma `motion_add(direction,1)` cada Step salvo hurt; el port solo lo hacía con `walk_ticks`. Ahora mueve autónomamente cada tick. Ammo inicial corregida a 3 (`Create_0.gml:22`). Firing timings permanecen adaptados.
- **MeleeBandit:** alarma GML anuncia ataque 10 ticks (`Alarm_1.gml:12`) y `Alarm_2.gml:1-9` crea EnemySlash a velocidad 2; `Draw_0.gml:4-5` dibuja sprPipe. Ahora dispara slash con un aviso rojo y arma visible placeholder. El falso cadáver es **MeleeFake**, otro objeto con padre prop, no MeleeBandit; su activación/spawn vive en `MeleeFake/Step_0.gml` y `Destroy_0.gml` y no se fusionó.
- **Sniper:** `Destroy_0.gml:3` crea Explosion y `:8-10` GroundFlame. Explosion usa daño 5 y animación .4 (`Explosion/Create_0.gml:3-4`); `scr_explosion_generic_hit` aplica knockback 6 (`scripts/scr_hit/scr_hit.gml:188-213`). El núcleo ahora crea efecto animado y aplica área 64×64, daño y knockback. Visual de Explosion/GroundFlame es placeholder; faltan FX secundarios y RNG de GroundFlame. La mira roja se dibuja contra la cuadrícula Wall según `Sniper/Draw_0.gml:3-11`; `sprLaserSight` no está en atlas.
- **BigMaggot:** la rareza proviene de `FloorMaker/Create_0.gml:3`, `rng_float/rng_float.gml:4`, `rng_next_float/rng_next_float.gml:4` y `scrRngStatesInit.gml:1` (rng_m 2147483647): `!rng_float(...,6)` solo activa styleb cuando el entero RNG es cero. `scrPopEnemies.gml:24-25` pesa cuatro opciones: MaggotSpawn, BigMaggot, BigMaggot, Maggot. Se corrigió el antiguo umbral 1/6 y el selector que elegía siempre la primera fila. FloorMaker→Floor no se preserva (`Floor/Create_0.gml:16`), así que ese muestreo C queda adaptado y RNG no reproduce la secuencia de GameMaker. `BigMaggot/Other_10.gml:3-8` también acelera cada Step; corregido. Estados completos de burrow/reappear siguen pendientes.

`test_area1_enemy_regressions_from_gml` verifica JungleFly autónomo/ammo, slash de MeleeBandit y explosión de Sniper sobre BigMaggot. `test_big_maggot_styleb_weights_match_source` comprueba las cuatro filas ponderadas.

## Etapa C — portal y absorción

Se revisaron `Portal/Create_0.gml`, `Step_0.gml`, `Collision_Player.gml`, `Other_7.gml`, `Collision_Wall.gml` y `scrWallDestroy.gml`.

No existe sprite especial de absorción: `Portal/Create_0.gml:39-45` atrae, gira `angle` 30°/Step y asigna `spr_hurt`, frame 1. Portado con hurt Fish, rotación y ocultación. El orden corregido es Fish gira/desaparece → portal ejecuta fade → carga. El portal ahora se dibuja último y permanece en loop idle.

Conteos de `.yy`: spawn 3 frames, idle 5 y disappear 10, todos 32×32; `Portal/Create_0.gml:2` fija `image_speed=.4`. La slice usa 8 ticks spawn, idle cíclico y 25 ticks disappear. `Portal/Collision_Wall.gml:4` llama `scrWallDestroy`, que elimina Wall superpuesto y crea FloorExplo. El runtime copia el mapa a almacenamiento mutable y comprueba el bbox 32×32 para Wall→Floor. En el caso normal, `Corpse/Alarm_0.gml:16-21` posiciona sobre Floor, por lo que no debe destruir terreno. El test de colisión es sintético. FloorExplo también es placeholder; PortalShock/PortalClear, luz, partículas completas y audio no se portaron.

`test_portal_waits_for_logical_zero_and_then_transitions` comprueba portal solo tras cadáver elegible, 31 ticks de absorción (contador 30 hasta <0), 25 ticks de desaparición, orden player→portal y portal como última llamada draw. `test_portal_wall_overlap_destroys_terrain` comprueba Wall→Floor.

## Verificación ejecutada (estado real)

Desde `nt-recreated-public/nt3ds`, `make test`:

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

`node nt-recreated-public/nt3ds/tools/check_hud_formats.js`:

```text
printf format check passed: 14 calls; literal formats and argument counts match.
```

Build ARM `make all` código 0; build previo a la última edición exclusiva de tests compiló main.c/nt_gameplay.c, enlazó ELF y `.3dsx` sin warnings. La ejecución final informó `.3dsx` up-to-date. No se ejecutó en Azahar/Citra ni Old 3DS; no se reporta como probado allí. MinGW no soporta los sanitizers configurados, así que las suites corrieron sin sanitizer.

## Checklist de consola — Punto de prueba 1

- Selector inicial: Enemy Debug Map; R/L cambia perfil; X reinicia; B regresa. Dummy permanece, tiros atraviesan las paredes y ataques hostiles no salen de la celda ni dañan al jugador.
- Sniper: mira roja termina en muro y al morir explota con efecto/daño.
- MeleeBandit: arma y aviso visibles, ejecuta slash y vuelve a perseguir. (Arma/señal son placeholders temporales.)
- JungleFly: se desplaza sin recibir daño y dispara Maggots.
- BigMaggot: aparición rarísima cuando la fuente styleb lo selecciona; RNG C no da la secuencia GML.
- Portal: sale en cadáver final elegible; anima por encima; Fish se acerca/gira y desaparece antes del fade del portal; luego carga.
- Revalidar también pruebas heredadas de consola: Ammo/HP se recogen automáticamente al acercarse y GameOver permite ver muerte y reiniciar con A. Solo constan reportadas por usuario en la build anterior; no revalidadas en esta build.

## Comandos desde PowerShell en `NT_3DS`

```powershell
$env:PATH = 'C:\msys64\ucrt64\bin;C:\devkitPro\msys2\usr\bin;' + $env:PATH
& 'C:\devkitPro\msys2\usr\bin\make.exe' -C nt-recreated-public/nt3ds test
node nt-recreated-public/nt3ds/tools/check_hud_formats.js
$env:PATH = 'C:\devkitPro\devkitARM\bin;C:\devkitPro\tools\bin;C:\devkitPro\msys2\usr\bin;C:\Program Files\nodejs;' + $env:PATH
& 'C:\devkitPro\msys2\usr\bin\make.exe' all PYTHON='.venv\Scripts\python.exe' NODE=node
```

Instalar `nt3ds_runtime.3dsx` junto a `romfs` con el Homebrew Launcher, o abrirlo en Azahar/Citra. La prueba de consola queda pendiente del usuario. No avanzar a Etapa D hasta recibir el resultado de A-C.


## Revisión posterior a prueba de consola — correcciones 4C A-C (10-dic-2026)

Observaciones del usuario en Enemy Debug: JungleFly solo embestía; BigMaggot no generaba Maggots al morir; no había Barrel; faltaban sprites de arma de Bandit/Sniper/MeleeBandit, alerta de MeleeBandit y explosión del Sniper; Ammo/HP no expiraban; Fish salía del centro al girar dentro del portal.

### Contraste GML y cambios

- `objects/JungleFly/Alarm_1.gml:5-14`: solo dispara cuando tiene línea libre, supera los rolls y la distancia es `>96`; `Alarm_2.gml:1-8` emite FiredMaggot en ráfaga. El dummy estaba a 64 px del JungleFly en la galería. El mapa ahora separa dummy y enemigo; el test fuerza el estado de alarma a distancia válida y confirma que consume munición. El tiempo de alarma inicial también se cambió a `50+random(10)` según `Create_0.gml:24` (antes usaba el default de otra familia).
- `objects/BigMaggot/Destroy_0.gml:1-4` crea MaggotExplosion; se agenda el burst de seis Maggots con el delay de la explosión ya usado por MaggotSpawn. Regresión mata BigMaggot y comprueba seis hijos y contador lógico.
- `objects/Barrel` es hijo de `prop`, no de `enemy`: `Create_0.gml:1-11`, `Destroy_0.gml:1-8`; `scrPopEnemies.gml:30-35` crea 1 Barrel y 3 Bandits. Se incluyó como entidad destructible dentro del pool crítico, con flag de prop para no afectar el contador lógico/kills, y ahora se modela la rama de población completa. Su explosión usa el efecto Explosion común. Regresión verifica destrucción sin alterar enemigos lógicos.
- Sprites de armas según `objects/Bandit/Draw_0.gml:4-5` (`sprBanditGun`), `objects/Sniper/Draw_0.gml:16-17` (`sprSniperGun`) y `objects/MeleeBandit/Draw_0.gml:4-5` (`sprPipe`); aviso: `MeleeBandit/Alarm_1.gml:6-14` crea HitWarning y el objeto usa `sprAssassinNotice`. `prepare_area_assets.py` agrega esas secuencias al atlas de área 1. También agrega `sprExplosion`, creado al morir Sniper en `Sniper/Destroy_0.gml:3-11`; `Explosion/Create_0.gml:3-4` fija image_speed=.4 y daño 5. Mira Sniper continúa como línea porque el sprite `sprLaserSight` no se agregó aún.
- MeleeBandit se coloca en rango de ataque para la demostración aislada (`<64`, `MeleeBandit/Alarm_1.gml:4-14`); no cambia la colocación de población normal. Se corrige la ruta de movimiento adaptada que alejaba indefinidamente al dummy. El GML usa `Alarm_2.gml:1-11` para crear EnemySlash.
- Duración Ammo/HP: `AmmoPickup/HPPickup Create_0.gml:4` arma alarma de 200+random(30) ticks a loop 0; `Alarm_0.gml:1-10` parpadea con intervalo 2, decrementa `blink` desde 30 y destruye al pasar de cero, creando SmallChestFade. El port conserva ese plazo base (262–292 ticks en tick lógico de 30 Hz) y parpadeo. Multiplicador de loops/custom mode y Crown Haste quedan TODO(source)/fuera de la slice.
- Portal: se separó el ángulo de apuntado de `portal_entry_rotation`; citro2d usa centro (0.5,0.5) del sprite para ubicar/rotar Fish en su origen visual, y no usa la rotación como dirección de flip/apuntado. Falta prueba de consola de esta nueva build.

### Assets y límites

`prepare_area_assets.py` generó 16 atlas y reportó cero sprites fuente reemplazados por placeholders. Bandit/Sniper/MeleeBandit, aviso y explosión se integran en el atlas Desert; assets convertidos siguen fuera de Git. Siguen adaptados/no completos GroundFlame, `sprLaserSight`, iluminación/FX secundarios y el comportamiento íntegro de cada IA.

### Regresiones añadidas

- BigMaggot muerte → burst diferido de seis.
- Barrel destructible como prop → explosión, contador lógico sin cambios.
- JungleFly Debug con distancia fuente válida → consumo de munición.
- MeleeBandit Debug dentro de rango → EnemySlash.
- Pickup temporal con expiración → libera pool y programa SmallChestFade.

### Verificación ejecutada tras los cambios de gameplay

Desde `nt-recreated-public/nt3ds`, salida literal de `make test`:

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

HUD checker: `printf format check passed: 14 calls; literal formats and argument counts match.`

ARM build inicial encontró API inválida (`C2D_SpriteSetOrigin` no existe en citro2d); fue sustituida por `C2D_SpriteSetCenter`. Rebuild final `make all` terminó con exit 0, generó los 16 `.t3x`, compiló `main.c`, `nt_area_atlases.c`, core y datos, enlazó ELF y `.3dsx` sin warnings nuevos. La salida final fue:

```text
printf format check passed: 14 calls; literal formats and argument counts match.
main.c
nt_area_atlases.c
nt_area_params.c
nt_entity.c
nt_gameplay.c
nt_hud.c
nt_input.c
nt_levelgen.c
nt_pool.c
nt_enemy_data.c
nt_weapon_data.c
linking nt3ds_runtime.elf
built ... nt3ds_runtime.3dsx
```

No se probó en Azahar/Citra ni Old 3DS esta versión. Antes del checkpoint de consola no avanzar a etapa D. Checklist: JungleFly debe lanzar FiredMaggots a distancia; BigMaggot debe generar seis Maggots al morir; debug debe permitir seleccionar/disparar a Barrel; tres armas enemigas y alerta MeleeBandit deben verse; explosión Sniper debe usar sprExplosion; Ammo/HP deben parpadear y desaparecer tras su vida útil; Fish debe girar sin salir del centro del portal.

## Actualización posterior — trabajo D y revisión E (10-dic-2026)

### Correcciones solicitadas por el usuario

- Orientación del arma de Bandit/Sniper/MeleeBandit: voltear el eje local que usa Draw GML (`yscale=right` o `wepflip`) en vez de voltear según coseno del ángulo. El generador ahora extrae `wepangle=choose(-140,140)` y `wepflip=1` desde `MeleeBandit/Create_0.gml:18-21`; en el ataque se invierte y restaura el ángulo de wind-up. El pipeline conserva todos los frames de `sprSlash`; el renderer usa la secuencia para EnemySlash. Test host verifica rango/flip/restauración y que el slash se emita; animación visual requiere consola.
- GoldScorpion: la muerte ya encolaba los 60 EnemyBullet2 que dicta `GoldScorpion/Destroy_0.gml:15-21`; test asegura que el servicio inserta las 60 entidades. No se implementaron aún los cinco AcidStreak de `Destroy_0.gml:6-13`.
- Barrel y Sniper permanecen anclados en su posición de muerte; test de regresión verifica que no hereden velocity. Source: `Barrel/Destroy_0.gml:1-8`, `Sniper/Destroy_0.gml:3-11`.
- La pantalla previa ofrece Start / Debug Map / Sprite Gallery; START ya regresa a esa pantalla sin terminar el proceso. El título de galería se movió a la tabla de idiomas ES/EN y el checker/test de idioma lo cubre.

### Etapa D — primera implementación de armas

`generate_weapon_data.js` extrae siete armas de los macros/tablas GML. Debug coloca Revolver, Machinegun, Shotgun, Crossbow, Grenade Launcher, Plasma Gun y Shovel en celdas candidatas; se añaden sprites de arma/proyectil al pipeline y dibujo por tipo. Un test ahora dispara cada perfil y verifica su registro en tabla. No se declara etapa D fiel/cerrada: el Grenade todavía carece del rebote de pared, alarma/fuse y explosión descritos en `objects/Grenade/Create_0.gml:3-12`, `Collision_Wall.gml:14-22`, `Alarm_0.gml:1` y `Destroy_0.gml:8-11`; los efectos/mascaras/colisiones especiales de varios tiros necesitan cierre y revisión GML. Por ello ninguna arma añadida se marca como `portado (fiel)`.

### Etapa E — revisión de fuente, aún no portada

Creé `CHESTS_SOURCE_NOTES.md`: incluye selección por área/subárea/loop, reglas de `scrPopChests`, colisiones de Weapon/Ammo/HealthChest y Create/alarms de Mimic/WepMimic/SuperMimic. Los cofres y mimics **no se han implementado ni agregado a los atlas**. Faltan eventos padre (`chestprop`, `enemy`, `hitme`), scripts de contenido, entidades/pools/estados, selección y pruebas. No avanzar a F; E queda pendiente y no forma parte de un checkpoint completado.

### Prueba host y estado de ejecución

Se corrigió la regresión del test de pickups al pasar de 3 a 7 armas de prueba: la limpieza compara el número dinámico de pickups supervivientes, no una constante previa al cambio. Suite final (después del cambio de perfiles y flip MeleeBandit):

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

`node nt-recreated-public/nt3ds/tools/check_hud_formats.js`: `printf format check passed: 15 calls; literal formats and argument counts match.` Build ARM forzada final después de incorporar todos los frames de Slash terminó con exit 0; 16 atlas generados, cero frames fuente reemplazados por placeholder, compiló `language.c`, `main.c`, núcleo C99 y tablas, enlazó ELF, SMDH y `.3dsx`, sin warnings visibles. No se probó en emulador/consola.

### Estado honesto / parada

No se empezó Etapa F. D es una slice inicial adaptada, Grenade no fiel; E está investigada/documentada pero pendiente de código. El usuario debe probar en consola antes de continuar por cambio de selector/render. Checklist visual: START devuelve al selector (no cierra), Galería es una tercera opción y responde ES/EN; 7 armas son recogibles/disparables; armas enemigas no aparecen invertidas; MeleeBandit avisa/gira arma y ejecuta Slash animado; GoldScorpion emite la ráfaga al morir; Barrel y Sniper no se desplazan al morir. Cofres/mimics no deben aparecer como completados porque aún no están portados.

## Correcciones observadas por el usuario — revisión 4C (10-dic-2026)

### Interpretación corregida
El espejo incorrecto señalado era el de las armas ENEMIGAS. El arma del jugador se veía bien antes del cambio y no debe voltearse como la de ellos. Restauré en `source/platform/main.c` la convención previa del jugador (X constante; Y espejada en el semiplano de `90° < angle < 270°`) y mantuve separado el espejo enemigo, derivado del `right`/`wepflip` que usa cada Draw GML. Los sprites `sprBanditGun`, `sprSniperGun` y `sprPipe` ahora usan el origen extraído del recurso, no el centro geométrico del frame. En MeleeBandit, `wepflip` no se multiplica por `right`: GML usa `yscale=wepflip` de forma independiente (`objects/MeleeBandit/Draw_0.gml:4-5`). La posición de recoil `-wkick` de Bandit aún no tiene un contador de recoil equivalente; queda TODO(source/port), no se inventó.

### Causas y cambios
- **Bandit/MeleeBandit círculo de un frame**: el update asignaba estado FIRE, pero sus entradas del atlas no tienen frames FIRE (`fire_count=0`). El renderer devolvía fallo y mostraba el círculo de fallback. Ahora un enemy sin animación FIRE conserva walk o idle mientras dispara; armas/avisos/proyectiles siguen su propio estado. Añadí prueba de seis FiredMaggots para JungleFly.
- **Shovel/estela**: GML crea tres `Slash` en offsets `-60/0/+60`, los asigna a `sprHeavySlash`, velocidad 3 y daño 16 (`scripts/scrFire/scrFire.gml:194-205`); Slash usa `image_speed=0.4` (`objects/Slash/Create_0.gml:1-10`). El atlas solo exportaba `sprSlash`, y el renderer fijaba la imagen del proyectil del jugador en índice 0. El pipeline ahora añade frames reales de `sprHeavySlash`; Shovel tiene draw kind dedicado y anima por edad lógica a 0.4 frame/tick. El diseño de tres cortes es del GML, no una ráfaga agregada por el port.
- **MeleeBandit**: GML alterna wind-up `wepangle`, crea HitWarning y luego `EnemySlash` con ángulo + variación ±5 y movimiento 2 (`objects/MeleeBandit/Alarm_1.gml:5-12`, `Alarm_2.gml:1-11`). EnemySlash usa `image_speed=0.4`, daño 5 (`objects/EnemySlash/Create_0.gml:1-4`). La implementación conserva un único slash de ataque; la animación visual usa frames por edad. No añadí una estela nueva ni una repetición de golpes.
- **JungleFly burst**: fuente define `fire=6`, espera inicial 5, y Alarm_2 crea un FiredMaggot cada 2 ticks hasta decrementar fire (`objects/JungleFly/Alarm_1.gml:7-14`, `Alarm_2.gml:1-9`). La causa era una asignación del port que colapsaba `fire_ticks` a 1 cada Step. Quitada; la regresión exige seis proyectiles.
- **Granada**: GML define daño directo 15, knockback 10, fricción 0.1, Alarm1=6, fuse 60 (`objects/Grenade/Create_0.gml:3-11`); muro rebota y reduce speed a 0.6 (`Collision_Wall.gml:14-22`); Alarm0 destruye y Destroy crea Explosion (`Alarm_0.gml:1`, `Destroy_0.gml:1-11`). El port ahora rebota, aplica la fricción/factor, detona por fuse o impacto a enemigo y crea explosión de 5 de daño (`objects/Explosion/Create_0.gml:3-4`). La expansión/radio de explosión en C usa la aproximación existente de 32 px; radio/máscara exactos siguen TODO(source), falta prueba física en consola.
- **MaggotSpawn cadáver**: revisé el padre `enemy/Destroy_0.gml:10-27` y `CorpseActive/Collision_Wall.gml:1-13`: el cadáver base recibe el movimiento anterior, se limita a 16, se divide por tamaño y rebota contra muro (`move_bounce_solid(false)`). La mutación Impact Wrists solo añade 8 (`enemy/Destroy_0.gml:17-20`), fuera de alcance; sin mutaciones se conserva el impulso base. Añadí regresión host que verifica movimiento o inversión por colisión. No existe instrucción GML de rebote espontáneo en suelo; el rebote es contra muro.
- **Galería**: su opción ya estaba en el selector, pero la vista dependía de que estuviera cargado el atlas del área 1. Al entrar, ahora guarda el área activa, carga temporalmente el atlas del área 1 independientemente del área elegida y restaura el atlas original al salir. Es infraestructura de la build, no lógica original del juego.

### Verificación realizada
`make test` desde `nt-recreated-public/nt3ds`, GCC UCRT64 (sin sanitizer disponible), salida final literal:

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

`node nt-recreated-public/nt3ds/tools/check_hud_formats.js`: `printf format check passed: 15 calls; literal formats and argument counts match.` Build ARM incremental, comando `C:\devkitPro\msys2\usr\bin\make.exe all PYTHON='C:/Users/doove/OneDrive/Documentos/NT_3DS/.venv/Scripts/python.exe' NODE=node`, terminó código 0; informó `.3dsx` up to date. La compilación forzada realizada durante esta revisión ya había regenerado `sprHeavySlash`/orígenes, compilado `main.c`, `nt_area_atlases.c`, `nt_gameplay.c`, y enlazado `.3dsx` con código 0.

Pruebas previas fallidas y corregidas: (1) regresión de grenade no habilitaba el bypass de munición de debug; al fixture se le activó `debug_map_active`, no se alteró la lógica testeada; (2) la primera prueba de cadáver asumía movimiento recto aunque la celda podía bloquearlo; corregida para aceptar desplazamiento o rebote/inversión como dicta GML. La prueba final completa pasa.

### Estado de hardware y pausa
No ejecutado en Azahar/Citra ni en Old 3DS. Como hubo cambios de sprite, render, orientación y acceso a galería, se necesita checkpoint visual antes de continuar etapas E/F. En la consola revisar: (1) el Player conserva la orientación anterior al fallo y solo las armas enemigas se espejan; (2) Bandit no presenta círculo/pixel al atacar; (3) Shovel usa tres cortes HeavySlash animados, no una tira falsa; (4) MeleeBandit muestra wind-up/aviso y un solo corte animado; (5) JungleFly emite burst visible de seis; (6) Granada rebota, se detona y muestra explosión al cabo de 60 ticks o impacto; (7) cadáver MaggotSpawn mantiene el impulso base y rebota solo en pared; (8) Sprite Gallery abre desde selector estando en cualquier área y al salir devuelve al área previa.

D y E siguen parciales; cofres/mimics no implementados. No empezar F.

### Estado Git del workspace
El checkout anidado `nt-recreated-public` tiene HEAD `3a9005de` (`resourcepack loader fixes:`), pero ya presenta más de mil entradas modificadas/untracked (incluye cambios previos de metadatos de recursos); `nt3ds/` aparece como directorio no rastreado y el código de plataforma está fuera del checkout anidado. No hice reset, limpieza ni commit para evitar borrar trabajo existente. Assets originales y conversiones no se añadieron intencionalmente.

## Hito 4C — checkpoint tras corrección de Slash y portal (10-dic-2026)

### Estado

- Usuario confirmó que la funcionalidad del build previo cumple; observó que el Slash de melee sale como un tiro recto y pidió que Fish se dibuje sobre el portal durante la entrada.
- Slash/Shovel corregido: los tres Slash usan offsets source -60/0/+60 del bucle GML `scripts/scrFire/scrFire.gml:194-205`; test `test_shovel_slashes_use_source_three_angle_fan` pasa.
- Draw de Fish durante entrada queda después del portal conforme a `objects/Portal/Collision_Player.gml`, que asigna depth delante; el test de draw-order espera Portal antes de Player. La nueva revisión necesita confirmación visual en Old 3DS.
- D continúa adaptado, no declarado fiel completo. Bolt, Plasma y Grenade todavía tienen diferencias documentadas en `WEAPONS_SOURCE_NOTES.md`.
- E no implementada. `CHESTS_SOURCE_NOTES.md` enumera dependencias que faltan: herencia `chestprop` / `enemy` / `hitme`, contenido con `scrDecideWep`, selección de ammo y variants.

### Verificación ejecutada

`make test` desde `nt-recreated-public/nt3ds`:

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

HUD checker desde la raíz: `node nt-recreated-public/nt3ds/tools/check_hud_formats.js` → `printf format check passed: 15 calls; literal formats and argument counts match.`

Build ARM desde la raíz: `C:\devkitPro\msys2\usr\bin\make.exe all PYTHON='C:/Users/doove/OneDrive/Documentos/NT_3DS/.venv/Scripts/python.exe' NODE=node` → exit 0; enlazó ELF y generó `.3dsx`. No se probó Azahar/Citra/Old 3DS esta revisión.

### Siguiente trabajo

Completar D antes de E: revisar tablas de todos los eventos de Bolt/Grenade/Plasma y sus máscaras/scripts de impacto, implementar regresiones de pared/vida/daño, y verificar visualmente slash y profundidad portal en Old 3DS. Después E debe comenzar como etapa independiente, generando datos desde GML para cofres, recompensas y mimics, con tests antes de pasar a F.

## Hito 4C — Corrección y cierre de Etapa E (Punto de Prueba 2: D-E) (11-dic-2026)

### Observaciones del usuario atendidas
1. **Galería de sprites congelada**: al entrar desde el menú inicial (`g_gallery_mode = true`, `g_start_mode_confirmed = false`), el bucle principal ponía a 0 `g_logic_accum_ticks` y nunca incrementaba `g_enemy_anim_accum`. Corregido en `source/platform/main.c`: en modo galería el acumulador avanza a 30 Hz (`+0.4f/tick`, `objects/enemy/Create_0.gml:3`) sin ejecutar simulación; se añade además el 6.º estado `tell` para inspeccionar Mimics.
2. **Solo aparecía cofre de munición (sin cofre de armas, grandes, malditos ni sprites)**:
   - `nt_game_spawn_level_chests` solo generaba 1 cofre total. Ahora sigue `scripts/scrPopChests/scrPopChests.gml:3-69,100-110,157-189`, `objects/AmmoChest/Create_0.gml:10-13`, `objects/GenCont/Alarm_1.gml:78-88` y `objects/GenCont/Alarm_2.gml:68-69`: en todo nivel normal genera **ambos** (1 cofre de armas + 1 cofre de munición), excluyendo `area_vault` (100), `area_campfire` (0) y la subárea final de `area_hq` (106).
   - Variantes integradas: `WeaponChest`, `BigWeaponChest` (cuando `nochest > 0`, `random(4) < nochest`, suelta 3 armas y reinicia `nochest`), `CursedChest` / `CursedBigChest` (3 armas malditas en `area_cursed_caves` 104), `GiantWeaponChest` (2 en `area_crib` 107; suelta 6 armas adaptado desde 10 al límite `NT_GAME_PICKUP_CAPACITY = 16`), `AmmoChest` (otorga 2× ammo directa vía `scrAmmoDecideType`), `AmmoChestMystery` (25 % fuera del subnivel final de Palace; 3× ammo aleatoria), y `HealthChest` condicional (`hp < max_hp/2`, 50 %, +4 HP).
   - `nt_game_on_level_advance` actualiza `nochest`, `same_weapons_for` y `level_hard` al cruzar el portal (`objects/GameCont/Other_5.gml:1-24`).
   - Sprites reales empaquetados en los 16 atlas (`prepare_area_assets.py` + `generate_chest_data.js`): cerrado con brillo de 7 frames (`chestprop/Step_0.gml:4-7` con wrap `< 7.0f`), efecto de apertura `FXChestOpen` (`sprFXChestOpen`, 8 frames a 0.4 = 20 ticks, `objects/FXChestOpen/Create_0.gml:1`) y cofre abierto persistente en `opened_chests[]` (`objects/ChestOpen/Other_7.gml:1-2`, corregido el bug que borraba el cofre tras 4 ticks y emitía `SmallChestFade` duplicado).
3. **Sin armas de prueba en el suelo al iniciar + loadout de 2 armas (primaria + secundaria)**:
   - Se eliminó `nt_game_spawn_test_weapons` de `regenerate_level()` en `source/platform/main.c`. Las armas en partida normal solo provienen de cofres o drops de enemigos (`scrDrop.gml:77-90`, ahora también con `weapon_chance` y los 5 tipos de munición vía `nt_ammo_type_pickup_amount`).
   - El jugador empieza solo con `Revolver` (primaria) y `secondary_weapon_id = 0` con munición inicial de Fish (120 balas). En partida normal `Y` intercambia primaria ↔ secundaria (`scrSwapWeps.gml:1-18`) solo si existe secundaria; recoger con `B` un arma nueva (`has_ammo = 1`) otorga 2× munición una sola vez (`Player/Collision_WepPickup.gml:38-45`), llena la ranura secundaria si está vacía (retirando el pickup del suelo) o intercambia la primaria al suelo si ambas ranuras están ocupadas. En **Mapa Debug**, `Y` sigue ciclando libremente las 7 armas sin coste de munición.
   - `nt_hud.h/.c` muestra el arma secundaria (`2nd`/`Arma2`) y la barra inferior resalta la munición primaria (`bg=2`) y secundaria (`bg=1`).
4. **Animación de armas en el suelo (`WepPickup`)**:
   - `prepare_area_assets.py` exporta los 7 frames de las 7 armas (`sprRevolver`, `sprMachinegun`, `sprShotgun`, `sprCrossbow`, `sprNader`, `sprPlasmaGun`, `sprShovel`). `update_drop_pickups` anima el brillo de 7 frames (`WepPickup/Step_0.gml:4-7`) más deslizamiento/fricción 0.4 y giro (`WepPickup/Create_0.gml:4-8`). `main.c` dibuja el sprite real, frame animado y rotación de las 7 armas.
5. **Mimics en Mapa Debug y en todas las áreas**:
   - `prepare_area_assets.py` empaqueta las animaciones completas (`idle`, `walk`, `hurt`, `dead`, `fire`, `tell` + orígenes) de `Mimic`, `WepMimic` y `SuperMimic` en los 16 atlas (`NtAreaAtlas.mimic_sprites[3]` + `nt_area_mimic_sprite_find`), eliminando el bloqueo `current_area_id() != 1` de `draw_enemy_sprite`.
   - En `nt_game_debug_cell_start`, los 3 Mimics aparecen en el tile `3.5` (a 32 px del dummy en `2.5`, dentro de `< 48 px` de `Mimic/Other_10.gml:5`) con `alarm_ticks = 15` (0.5 s) para mostrar su animación `tell` (`sprMimicTell`/`sprWepMimicTell`/`sprSuperMimicTell`) antes de despertar y perseguir al dummy (`rage = 1`, velocidad máx 3.5).

### Verificación ejecutada (estado real — probado en PC / compila ARM)

1. `make -C nt-recreated-public/nt3ds test` (GCC 16 UCRT64, sin sanitizers):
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
2. `node nt-recreated-public/nt3ds/tools/check_hud_formats.js`:
```text
printf format check passed: 15 calls; literal formats and argument counts match.
```
3. Build ARM forzado desde raíz `NT_3DS` (`make -B all PYTHON='.venv/Scripts/python.exe' NODE=node`):
   - Exit code `0`, 0 warnings nuevos, 16 atlas `.t3x` generados con `0 source sprites replaced by placeholders`, `nt3ds_runtime.elf`, `nt3ds_runtime.smdh` y `nt3ds_runtime.3dsx` enlazados.
   - **No probado en Azahar/Citra ni en Old 3DS**: queda pendiente de validación del usuario. No se inició Etapa F.

### Checklist de consola — Punto de Prueba 2 (Etapas D-E)
1. **Galería de sprites (desde menú inicial)**: los frames se animan a 30 Hz (ya no están congelados) y Up/Down incluye el 6.º estado `tell` para Mimic/WepMimic/SuperMimic.
2. **Inicio de partida normal**: Fish empieza **solo** con Revolver (120 balas), sin armas de prueba tiradas alrededor del spawn. Pulsar `Y` con 1 sola arma no cambia nada.
3. **Cofres por nivel**: en niveles normales (ej. Desert 1-1) aparecen **ambos**: un cofre de armas y un cofre de munición (o misterio). Al acercarse, se abren automáticamente con su sprite de brillo cerrado, efecto `FXChestOpen` y sprite de cofre abierto que permanece en el suelo.
4. **Variantes de cofres**: dejar un cofre de armas sin abrir y cruzar el portal incrementa la probabilidad de `BigWeaponChest` (3 armas); en `cursed_caves` (R hasta área 104) aparece `CursedBigChest`; en `crib` (área 107) aparecen 2 `GiantWeaponChest`; en `campfire` (0), `vault` (100) y subárea final de `hq` (106) no aparecen cofres normales; con HP < 4 puede aparecer `HealthChest`.
5. **Armas en el suelo y 2 ranuras**: las armas soltadas por cofres o enemigos animan su brillo de 7 frames, muestran el sprite correcto de las 7 armas y se deslizan/rotan al salir. Recoger la 2.ª arma con `B` la equipa, pasa Revolver a secundaria (`2nd`/`Arma2` en HUD) y elimina el pickup del suelo; `Y` alterna entre primaria y secundaria; recoger una 3.ª arma intercambia la primaria al suelo.
6. **Mimics en Mapa Debug y zonas**: en Mapa Debug, `Mimic`, `WepMimic` y `SuperMimic` nacen cerca del dummy, reproducen su animación `tell` al medio segundo y luego despiertan y lo persiguen; en Mapa Debug `Y` sigue ciclando las 7 armas libremente sin gastar munición.
7. **Estabilidad y presupuesto**: comprobar 30 FPS estables, HUD legible en 320 px ES/EN (con línea `2nd`/`Arma2`) y barra inferior resaltando primaria y secundaria.

## Hito 4C — Etapas F y G: enemigos de todas las zonas, población GML y presupuesto de memoria (Punto de Prueba 3) (11-dic-2026)

### Confirmación previa del usuario
El usuario confirmó en Old 3DS que los 7 puntos del **Checklist Punto de Prueba 2 (D–E)** quedaron completos y preguntó si el comportamiento de las Mimics en partida normal es fiel al GML (ya que no apareció ninguna durante su prueba).

### Respuesta sobre Mimics y ajuste GML
- En partida normal, `Mimic` solo reemplaza `AmmoChest` en **Sewers o superior (`area >= 2`) o `loops > 0`** con probabilidad **1/11 (~9 %)** (`scripts/scrPopChests/scrPopChests.gml:33-69`), `SuperMimic` reemplaza `HealthChest` en Sewers+/loops con probabilidad **1/51 (~2 %)** y `WepMimic` reemplaza `WeaponChest` solo tras mantener las mismas armas más de 4 niveles (`same_weapons_for > 4`). Por eso en Desert 1-1 a loop 0 nunca aparecen.
- Su comportamiento es **adaptado**: comparten las estadísticas (`HP`, `meleedamage`, `raddrop`), la alarma de `tell` (`90..240` ticks en `Mimic/Alarm_1.gml`, `WepMimic/Alarm_1.gml`, `SuperMimic/Alarm_1.gml`), el despertar a `< 48 px` o por daño y los drops al morir (`2× scrDrop(200,0)`, arma en `WepMimic`, HP en `SuperMimic`). En esta revisión se ajustó su velocidad máxima al despertar de `3.5` a **`2.0`** para coincidir con `objects/Mimic/Other_10.gml:10` (`if speed > 2 speed = 2`).

### Etapa F — Enemigos no-jefe de todas las zonas (57 perfiles, 13 áreas)
- [generate_enemy_data.js](file:///c:/Users/doove/OneDrive/Documentos/NT_3DS/nt-recreated-public/nt3ds/tools/generate_enemy_data.js) ahora recorre los 13 casos de `scripts/scrPopEnemies/scrPopEnemies.gml` más variantes dinámicas (`GoldScorpion`, `RadMaggot`, `FastRat`, `RatkingRage`, `SnowBotCar`, `GoldSnowTank`, `JungleAssassin`, `Turret`, `Mimic`, `WepMimic`, `SuperMimic`, `Barrel`), resolviendo herencia `parentObjectId` (`crystaltype`, `MeleeBandit`, `Ratking`, `SnowBot`, `enemy`). Emite **57 registros de enemigos** con `max_hp`, `melee_damage`, `rad_drop`, `mask_extents`, `dead_frame_count`, `max_speed` (`Other_10.gml`), `primary_area_id`, `behavior_family` y **59 registros `scrDrop`**.
- [prepare_area_assets.py](file:///c:/Users/doove/OneDrive/Documentos/NT_3DS/nt-recreated-public/nt3ds/tools/prepare_area_assets.py) empaqueta los enemigos de cada zona en el `.t3x` de su propia área (`nt_world_enemy_sprites[]` + `nt_area_enemy_sprite_find(area_id, name)`), manteniendo cada atlas ligero para Old 3DS con **0 placeholders** en los 16 atlas.
- [nt_gameplay.c](file:///c:/Users/doove/OneDrive/Documentos/NT_3DS/nt-recreated-public/nt3ds/source/nt_gameplay.c) implementa 16 familias de comportamiento: `BANDIT`, `MAGGOT`, `MAGGOT_SPAWNER`, `FLY`, `SCORPION`, `SNIPER`, `MELEE` (`MeleeBandit`, `JungleAssassin`, `EliteInspector`), `MIMIC`, `CHARGER` (`Rat`, `FastRat`, `Freak`, `RhinoFreak`, `SnowBot`, `SnowBotCar`, `Spider`, `InvSpider`, `DogGuardian`, `BoneFish`, `Turtle`, `Jock`), `SHOTGUNNER` (`Gator`, `BuffGator`, `Molesarge`, `JungleBandit`, `Inspector`), `EXPLODER` (`Exploder` + 6 balas radiales + explosión, `ExploFreak`, `ExploGuardian`), `SPAWNER` (`Ratking`, `RatkingRage` suelta 4 `FastRat` al morir, `Necromancer`), `CRYSTAL` (`LaserCrystal`, `InvLaserCrystal`, `LightningCrystal`, `Guardian`), `HEAVY` (`SnowTank`/`GoldSnowTank` con explosión al morir, `FireBaller`, `SuperFireBaller`, `Salamander`), `TURRET` y `PROP` (`Barrel`). Todo enemigo avanza su cadáver hasta el último frame de `spr_dead`.
- **Mapa Debug** ([main.c](file:///c:/Users/doove/OneDrive/Documentos/NT_3DS/source/platform/main.c)): `begin_debug_enemy_cell` cambia automáticamente al atlas del `primary_area_id` del enemigo seleccionado (R/L recorre los 57 perfiles con sus sprites reales).

### Etapa G — Spawns por zona/subárea/loop, población GML y presupuesto de memoria
- **Tabla de spawns generada desde GML**: `nt_world_spawn_choices[]` (200 entradas de las 13 áreas en `scripts/scrPopEnemies/scrPopEnemies.gml`) con `area_id`, `branch`, pesos, repeticiones, banderas `is_loop`, `is_styleb`, `not_last` y probabilidades `chance_num/chance_den`.
- **Población fiel a `scrPopulate.gml:16-24,183-199`**: `nt_game_spawn_area_population` ejecuta:
  1. Pasada 1: por cada casilla candidata a `> 160 px` del jugador, tira `random(10 + hard) < hard` para generar enemigos de la zona actual.
  2. Pasada 2: garantiza el mínimo `_enemy_cap = 3 + floor(hard / 1.5)`.
  3. Zonas seguras (`campfire` 0, `vault` 100, `crib` 107) y subáreas finales de `palace` (7) / `hq` (106) respetan las exclusiones del GML.
- **Límite propuesto de entidades activas y memoria medida (estática, 0 `malloc` por frame)**:
  - Límite propuesto: **`NT_GAME_ENEMY_CAPACITY = 64` enemigos activos** + **`NT_GAME_SPAWN_QUEUE_CAPACITY = 512` en cola** (nunca se descarta ningún enemigo; el portal solo aparece cuando `vivos + en cola == 0`).
  - Huella medida con GCC (`sizeof(NtGame)`): **`123,312` bytes (`120.42 KiB`)**:
    - Enemigos activos (64): `6,656 B`
    - Cola de spawn (512): `6,144 B`
    - Cadáveres (32): `1,280 B`
    - Proyectiles activos (128): `9,216 B` + proyectiles hostiles pendientes (256): `6,144 B`
    - Decoración / explosiones (32): `896 B`
    - Hijos / bursts pendientes (512): `8,192 B`
    - Pickups (16) + cola pickups (576): `30,784 B`
    - Tabla de entidades base: `26,128 B`

### Verificación ejecutada (probado en PC / compila ARM; no probado en consola)
1. `make -C nt-recreated-public/nt3ds test` (GCC 16 UCRT64, sin sanitizers):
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
2. `node nt-recreated-public/nt3ds/tools/check_hud_formats.js`: `printf format check passed: 15 calls; literal formats and argument counts match.`
3. Build ARM forzado desde raíz `NT_3DS` (`make -B all PYTHON='.venv/Scripts/python.exe' NODE=node`): exit code `0`, 0 warnings nuevos, 16 atlas `.t3x` (`0 source sprites replaced by placeholders`), `nt3ds_runtime.elf`, `nt3ds_runtime.smdh` y `nt3ds_runtime.3dsx` enlazados. **No probado en Old 3DS ni Azahar/Citra.**

### Checklist de consola — Punto de Prueba 3 (Etapas F–G)
1. **Mapa Debug (todos los enemigos de todas las zonas)**: entrar a Enemy Debug Map y recorrer con R/L; al pasar a enemigos de otras zonas (Sewers, Scrapyards, Caves, City, Labs, Palace, Oasis, Pizza Sewers, Mansion, Cursed Caves, Jungle, HQ) se carga su atlas real y cada enemigo muestra sus sprites (idle/walk/hurt/dead hasta el último frame) y ataca al dummy sin salir de la celda.
2. **Población por zona (sin mezclar zonas en loop 0)**: cambiar de zona con R (Desert → Sewers → Scrapyards → Caves → City → Labs → Palace → etc.) y confirmar que aparecen los enemigos propios de cada zona y que no aparecen enemigos de zonas posteriores en Desert 1-1.
3. **Densidad y progresión**: comprobar que hay más enemigos por nivel conforme avanza el área/subárea (`hard` en `scrPopulate.gml`), y que en zonas seguras (`campfire`, `vault`, `crib`) no aparecen enemigos normales.
4. **Prueba de estrés y cola `NtSpawnQueue`**: en cualquier nivel pulsar `SELECT+Y` varias veces para superar los 64 enemigos activos; verificar en el HUD `Enemigos V/C/T` que `V` se mantiene en `<= 64`, el excedente espera en `C`, el portal NO aparece mientras `T > 0`, y los FPS / tiempos CPU (≤ 20 ms promedio, ≤ 28 ms máximo) siguen estables en Old 3DS.
5. **Mimics**: en Sewers+ (o en Mapa Debug) confirmar que `Mimic`/`WepMimic`/`SuperMimic` se mueven a velocidad 2 al despertar.

No iniciar **Etapa H (selector de personajes)** hasta recibir el resultado de este Punto de Prueba 3.

## Hito 4C — Revisión de consola Punto de Prueba 3: correcciones F y G (11-dic-2026)

### Correcciones aplicadas a partir del feedback en Old 3DS
1. **Melee slash (`EnemySlash`, `PopoSlash`, `Slash`/`HeavySlash`)**: en `nt_gameplay.c`, ni `EnemySlash`/`PopoSlash` ni `Slash` del jugador tenían `lifetime_ticks`, por lo que viajaban por todo el mapa hasta chocar con una pared. Ahora ambos fijan `lifetime_ticks = 8` (`Slash/Other_7.gml`: 3 frames / 0.4) y `update_projectiles` destruye cualquier proyectil al expirar su `lifetime_ticks`.
2. **Sprites de balas y habilidades de enemigos (17 proyectiles/escudos reales en los 16 atlas)**:
   - Empaquetados en `prepare_area_assets.py` (0 placeholders): `EnemyBullet1`, `EnemyBullet2`, `EnemyBullet3` (`sprEBullet3`), `EnemyBullet4`, `FiredMaggot`, `IDPDBullet`, `PopoSlug`, `PopoPlasma`, `JockRocket` (`sprGoldRocket`), `Fireball`, `GuardianBullet`, `ExploguardianBullet`, `EnemyLaser`, `CarThrow` (`sprFrozenCarThrown`), `PopoShield` (`sprShielderShieldAppear`), `EliteShield` (`sprEliteShielderShieldAppear`) y `PopoSlash` (`sprPopoSlash`).
   - **GoldSnowTank**: mira láser roja (`sprLaserSight` mientras `ammo > 0`), lanza `JockRocket` (`sprGoldRocket`, acelera y explota al impactar) + ráfaga sinusoidal doble de `EnemyBullet4` (`GoldSnowTank/Alarm_1..2.gml`, `Draw_0.gml`).
   - **SnowBotCar**: sprites reales `sprSnowBotCarIdle`/`Walk`/`Hurt`/`Throw`; inicia con `ammo = 1` y lanza `CarThrow` (`sprFrozenCarThrown`, velocidad 12, explota al impactar) (`SnowBotCar/Alarm_1.gml`).
   - **Ratking y RatkingRage**: eliminada la restricción `!debug_map_active` para que `Ratking` vomite ráfagas de 3–5 `FastRat` (`Ratking/Alarm_2.gml`); `RatkingRage` usa `sprRatkingRageWait`/`sprRatkingRageAttack`, embiste a velocidad 6 (`melee = 4`) y al morir suelta 5 `FastRat` (`RatkingRage/Alarm_1.gml`, `Destroy_0.gml`).
   - **Inspector**: dispara `PopoSlug` (`sprPopoSlug`, velocidad 16, daño 5) y aplica telequinesis atrayendo al jugador (`< 240 px`, `Inspector/Other_10.gml:461-468`).
   - **EliteInspector**: telequinesis + marca `sprAssassinNotice` + embestida y corte `PopoSlash` (daño 8, 8 ticks, `EliteInspector/Alarm_1..2.gml`).
   - **Shielder y EliteShielder**: ráfagas rápidas (`8× IDPDBullet` en `Shielder`, `6× PopoPlasma` en `EliteShielder`), activación de escudo (`PopoShield`/`EliteShield`, desvía proyectiles del jugador mientras está activo) y teletransporte de `EliteShielder` al terminar el escudo.
   - **EliteGrunt**: animación completa de caminar/dash y ráfaga rápida de `4× IDPDBullet` (`EliteGrunt/Alarm_1..2.gml`).
   - **JungleAssassin**: ahora dibuja `sprPipe` y `sprAssassinNotice` al atacar (antes `enemy_draw` solo comprobaba `MeleeBandit`).
   - **InvLaserCrystal / LaserCrystal / LightningCrystal**: carga y ráfaga de 4 `EnemyLaser` (`sprEnemyLaser`, velocidad 18) + teletransporte aleatorio a suelo válido dentro de 128 px en `InvLaserCrystal` (`InvLaserCrystal/Alarm_1..3.gml`).
   - **InvSpider**: al morir se divide en 2 `InvSpider` con `give_kill = 0` (`1/5` en partida normal según `InvSpider/Destroy_0.gml`, y garantizado en el primer ejemplar en Mapa Debug).
3. **Stress spawn (`SELECT+Y`) con sprites reales**: `nt_game_spawn_stress_area` selecciona un enemigo nativo del área actual (no siempre `Maggot`), eliminando los puntos de fallback fuera de Desert.
4. **Crib (`area_crib`, 107) fiel al GML**: `nt_levelgen.c` añade el post-pase de `objects/GenCont/Alarm_2.gml:28-105` (salón inferior 11×7 con marcadores simétricos para los 2 `GiantWeaponChest` + salón superior 10×7).
5. **RadChest, RadMaggotChest y GoldBarrel**: añadidos a `generate_enemy_data.js` (60 perfiles totales) y a los atlas: `GoldBarrel` en Mansion (103), `RadChest` y `RadMaggotChest` (suelta `RadMaggot`s al romperse, `RadMaggotExplosion/Alarm_0.gml`) en niveles normales y Mapa Debug.
6. **Galería de sprites**: eliminada la combinación `SELECT+X` (`input_controls.h`, `main.c`, `language.c`) para que solo sea accesible desde el menú inicial; ahora recorre los 60 perfiles de todas las zonas cargando automáticamente el atlas de cada zona.

### Verificación ejecutada (probado en PC / compila ARM; no probado en consola)
- `make -C nt-recreated-public/nt3ds test`: **10 de 10 suites PASS; 0 FAIL** (incluye `test_melee_slash_lifetime_and_enemy_abilities`).
- `node nt-recreated-public/nt3ds/tools/check_hud_formats.js`: `printf format check passed: 15 calls; literal formats and argument counts match.`
- `make -B all PYTHON='.venv/Scripts/python.exe' NODE=node` (devkitARM): exit code **0**, 0 warnings nuevos, 16 atlas `.t3x` (`0 source sprites replaced by placeholders`), `nt3ds_runtime.3dsx` generado. **Pendiente de verificación visual en Old 3DS antes de iniciar Etapa H.**

### Segunda pasada de fidelidad 1:1 GML (11-dic-2026)
- **Regla permanente en `AGENTS.md`**: añadida en Sección 2 la regla obligatoria de análisis 1:1 del GML (todas las instancias, clases padre/hija, armas, proyectiles, `instance_change`, FX y sprites) para toda mejora futura.
- **Por qué explotaban `RadChest` y `RadMaggotChest`**: en `objects/RadChest/Destroy_0.gml` y `RadMaggotChest/Destroy_0.gml`, `ExploderExplo` (`objects/ExploderExplo/Create_0.gml:1-15`, `Other_7.gml:1`) es un efecto puramente visual (`Smoke` + screenshake, **0 daño**), NO `Explosion` (5 daño). Corregido a `bullet_hit = 4u` (visual sin daño; regresión host verifica 0 daño al jugador pegado al frasco).
- **Por qué las melee (`Slash`/`EnemySlash`/`PopoSlash`) se extendían como proyectil**: antes `update_projectiles` no aplicaba `lifetime_ticks`, por lo que `Slash` (velocidad 3) y `EnemySlash` (velocidad 2) viajaban indefinidamente hasta chocar con una pared y morían al primer enemigo/muro. Ahora aplican 1:1 `Slash/Create_0.gml` (`friction = 0.1`), `Other_7.gml` (`lifetime_ticks = 8`), `Collision_hitme.gml` (`scr_projectile_generic_hit(false)` — atraviesa y golpea a todos los enemigos del arco), `Collision_Wall.gml` (se detiene en muro sin destruirse antes de tiempo) y `Collision_projectile.gml` (desvía balas enemigas).
- **SnowBotCar**: al lanzar `CarThrow` ejecuta `instance_change(SnowBot, false)` (`SnowBotCar/Alarm_1.gml:175`) cambiando `enemy->source` a `SnowBot`, comportándose y dibujándose desde ese momento como un `SnowBot` normal.
- **Palace 7-3 (`area_palace`, subárea 3)**: corregidos dos defectos en `nt_levelgen.c`: (1) en mapas 64×64 (`origin_y = 32`), las 48 filas superiores del salón del Trono se recortaban (`32 - 47 = -15`); ahora `origin_y = height - 8` cuando `origin_y < 52`; (2) antes solo se creaban 2 de las 4 alcobas de `BigGeneratorInactive` y 6 celdas quedaban aisladas; ahora se generan las **4 alcobas 2×3** (2 izquierda, 2 derecha) conectadas al salón principal (`400` celdas, 0 aisladas, `test_levelgen` PASS).
- **Semilla aleatoria en partida nueva y al morir**: `next_random_seed()` en `source/platform/main.c` genera semilla nueva desde `svcGetSystemTick() ^ osGetTime()` al arrancar, al pulsar "Start game" y en cada reinicio tras morir.
- **Sin enemigos superpuestos**: `spawn_enemy_with_flags` comprueba separación mínima de `14 px` respecto a enemigos activos y desplaza en anillos radiales sobre suelo válido.
- **Eliminado el punto amarillo de salida**: retirado `C2D_DrawCircleSolid(g_level.exit_x, ...)` en `render_top()` de `source/platform/main.c`.
- **Auditoría de las 7 armas del jugador (`scripts/scrFire/scrFire.gml`)**: confirmado que solo `Revolver` (`:81`) y `Machinegun` (`:116`) expulsan casquillos `Shell`; `Shotgun` (`:146-156`) dispara 7 `Bullet2` sin casquillo; `Crossbow`, `Grenade Launcher`, `Plasma Gun` y `Shovel` usan sus sprites reales (`sprBolt`, `sprGrenade`, `sprPlasmaBall`, `sprHeavySlash`) y reglas GML.
- **Verificación ejecutada**: `make test` **10/10 PASS** (GCC 16 UCRT64, sin sanitizers), `check_hud_formats.js` **15 calls PASS**, `make all` devkitARM **exit 0** (`main.c`, `nt_gameplay.c`, `nt_levelgen.c` → `nt3ds_runtime.3dsx`, 0 warnings). **No probado aún en Old 3DS.** Al confirmar, se inicia **Etapa H (selector de personajes)**.


## Hito 4C — Etapa H (Selector de personajes, 12 mutantes completos) + Armas enemigas 1:1 y PopoNade (11-dic-2026)

### Cambios en enemigos (auditoría 1:1)
- **Armas reales de todos los enemigos armados (15 enemigos)**: eliminado el bloqueo `current_area_id() == 1` en `NT_GAME_DRAW_ENEMY_WEAPON` (`source/platform/main.c`) y empaquetados los 12 sprites de armas enemigas faltantes + `sprPopoNade` en los 16 atlas (`prepare_area_assets.py`, **0 placeholders**): `sprBuffGatorFlakCannon`, `sprRavenGun`, `sprPopoGun`, `sprElitePopoGun`, `sprPopoSlugger`, `sprEnergyBaton`, `sprPopoHeavyGun`, `sprPopoPlasmaMinigun`, `sprJungleBanditGun`, `sprMolefishGun`, `sprMolesargeGun`, además de `sprBanditGun`, `sprSniperGun`, `sprPipe` y `sprShotgun`.
- **PopoNade (`Grunt`)**: añadido proyectil hostil `19` (`NT_GAME_DRAW_POPO_NADE`, `sprPopoNade`, fuse de 90 ticks, frenado tras 10 ticks y explosión al expirar) lanzado por `Grunt`, y corregido su retroceso a `<= 48 px` (`objects/Grunt/Alarm_1.gml:33-34`).
- **Ratking → RatkingRage y bug de culling en Mapa Debug**:
  - Verificado que `Ratking` usa `sprRatkingIdle` (4 frames) / `sprRatkingWalk` (8) / `sprRatkingFire` (2) (`objects/Ratking/Create_0.gml:6-10`) y que `RatkingRage` usa `sprRatkingRageWait` (3) / `sprRatkingRageAttack` (2) (`objects/Ratking/Alarm_2.gml:12-18`).
  - Añadida la transformación `Ratking → RatkingRage` (`instance_change(RatkingRage, false)`) tras vomitar suficientes `FastRat` (8 en Debug, 24 en partida normal), y sincronizado `alarm[1] = 1 + random(90)` (`Ratking/Create_0.gml:22`).
  - Corregido un bug real detectado por la regresión host: en Mapa Debug, los enemigos que se alejaban del dummy cruzaban el radio de culling de 256 px y se congelaban (`NT_CULL_NEAR_UPDATE`); ahora en `debug_map_active` permanecen `NT_CULL_ACTIVE`.

### Etapa H — Selector de personajes y 12 mutantes con animaciones completas
- **Datos extraídos desde GML (`generate_character_data.js` → `nt_character_data.h/.c`)**: extrae los **12 personajes jugables** (`race_id` 1..12: Fish, Crystal, Eyes, Melting, Plant, Y.V., Steroids, Robot, Chicken, Rebel, Horror, Rogue) con sus nombres, descripciones ilustrativas de habilidad **Pasiva** y **Activa** (`scripts/scrRaces/scrRaces.gml`), y conteos exactos de frames de muerte (`sprMutant{1..12}Dead`).
- **Dos atlas dedicados para preservar RAM en Old 3DS (`prepare_area_assets.py`)**:
  - `nt3ds_characters.t3x` (residente ligero): animaciones completas `Idle`, `Walk`, `Hurt`, `Dead` + orígenes de los **12 mutantes** (`sprMutant{1..12}Idle/Walk/Hurt/Dead`), para que todos caminen, reciban daño, mueran hasta el último frame y giren con su sprite `Hurt` al entrar al portal.
  - `nt3ds_charselect.t3x` (cargado **solo** en la pantalla de selección y liberado al entrar a partida): iconos `sprCharSelect` (1..12), banner `sprCharSplat` y retratos splash `sprBigPortrait` (1..12, 240×200).
- **Pantalla de selección estilo Nuclear Throne (`source/platform/main.c`)**:
  - Al elegir **"Start game"** en el menú inicial se abre el selector de personajes (antes de generar el nivel).
  - Pantalla superior: barra inferior con los 12 iconos (`sprCharSelect`), retrato splash `sprBigPortrait`, nombre sobre `sprCharSplat`, vista previa animada de `Idle` y textos ilustrativos de **Pasiva** y **Activa** (sin mecánicas de habilidad, fuera de alcance).
  - Controles: `Izq/Der` elige personaje, `A` inicia partida con semilla aleatoria y el personaje elegido, `B` (o `START`) vuelve al menú inicial. Al morir y reiniciar con `A`, se conserva el personaje elegido con una semilla nueva.

### Verificación ejecutada (probado en PC / compila ARM; no probado en consola)
1. `make -C nt-recreated-public/nt3ds test` (GCC 16 UCRT64, sin sanitizers):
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
2. `node nt-recreated-public/nt3ds/tools/check_hud_formats.js`:
```text
printf format check passed: 20 calls; literal formats and argument counts match.
```
3. Build ARM desde raíz `NT_3DS` (`make all PYTHON='.venv/Scripts/python.exe' NODE=node`):
   - Exit code **`0`**, **0 warnings nuevos**, **18 atlas `.t3x`** generados (`nt3ds_area_0..107.t3x` + `nt3ds_characters.t3x` + `nt3ds_charselect.t3x`, `0 source sprites replaced by placeholders`), `nt3ds_runtime.elf`, `nt3ds_runtime.smdh` y `nt3ds_runtime.3dsx` enlazados.
   - **No probado en Azahar/Citra ni en Old 3DS.**

### Checklist de consola — Etapa H (cierre de Hito 4C)
1. **Pantalla de selección de personaje**: desde el menú inicial pulsar **"Start game"** → debe abrirse el selector con los 12 iconos en la barra inferior, retrato splash `sprBigPortrait`, nombre sobre `sprCharSplat`, animación `Idle` y descripción ilustrativa de Pasiva/Activa. `Izq/Der` cambia de mutante; `B` vuelve al menú; `A` inicia la partida.
2. **Animaciones completas y portal de cualquier mutante**: elegir distintos personajes (ej. Crystal, Melting, Y.V., Robot, Rogue) y verificar que muestran sus propios sprites de `Idle`, `Walk`, `Hurt`, `Dead` (hasta el último frame) y giran con su `Hurt` al entrar al portal; al morir y pulsar `A`, reinicia conservando el personaje elegido con nueva semilla.
3. **Armas enemigas, PopoNade y Ratking**: en Mapa Debug / zonas confirmar que todos los enemigos armados fuera de Desert muestran su arma real (`BuffGator`, `Raven`, `Grunt`, `EliteGrunt`, `Inspector`, `EliteInspector`, `Shielder`, `EliteShielder`, `JungleBandit`, `Molefish`, `Molesarge`, `JungleAssassin`), que `Grunt` lanza `PopoNade`, y que `Ratking` empieza con `sprRatkingIdle`, vomita `FastRat`s y luego se transforma en `RatkingRage` (`sprRatkingRageWait`/`Attack`).
4. **Memoria y estabilidad**: entrar/salir varias veces del selector de personajes y comprobar 30 FPS estables y sin fugas de memoria en Old 3DS (`nt3ds_charselect.t3x` se libera al salir del selector).


## Hito 4C — Cierre final (habilidades enemigas 1:1, dificultad gradual GML, cofres Crib/7-3, costuras de tiles y Galería de Personajes) (11-dic-2026)

### Cambios aplicados
1. **Habilidades enemigas 1:1 completadas (`nt_gameplay.c`)**:
   - `Guardian` (`objects/Guardian/Alarm_1.gml:13-40`): disparo triple de `GuardianBullet` (`0°` vel 1.5, `±40°` vel 2.5 desde `x + facing * 16`) + teletransporte aleatorio a suelo válido dentro de 128 px.
   - `DogGuardian` (`objects/DogGuardian/Alarm_1.gml:9-19`): carga de 10 ticks (`alarm2_ticks = 10`) y salto a alta velocidad (`8.0f`) hacia `target_angle ± 20°`.
   - `Salamander` (`objects/Salamander/Alarm_2.gml:1-24`): ráfaga continua de llamas en onda sinusoidal (`±70°`, vel 6).
   - `Raven` (`objects/Raven/Alarm_1.gml:6-11`): ráfaga de 3 disparos (`EnemyBullet1`).
   - `Grunt` (`objects/Grunt/Alarm_1.gml:5-12`, `Other_10.gml:21-30`): combate con esquiva rodando (`speed = 5`, 18 ticks) además de `IDPDBullet` y `PopoNade`.
   - `Necromancer` (`objects/Necromancer/Alarm_1.gml:14-42`): revive el cadáver más cercano en un `Freak` (consumiendo el cadáver), o invoca un `Freak` en Mapa Debug.
   - Verificado `AcidStreak` (`objects/AcidStreak/Create_0.gml:1-3`): es puramente decorativo sin daño (`GoldScorpion` ya genera sus 60 `EnemyBullet2`).
2. **Población gradual GML y cofres exactos en Crib (107) y Palace 7-3**:
   - `nt_gameplay.c`: implementada `area_gml_difficulty(area_id, subarea, loops)` idéntica a `scripts/scrArea/scrArea.gml:170-178` (`1-1: hard=1`, `1-2: 2`, `1-3: 3`, `2-1: 4`, ..., `7-1: 13`, `+16/loop`), distancia mínima de `176 px` desde el spawn (`scrPopEnemies.gml:8` sobre bbox 32×32 de `Floor`) y exclusión de casillas con cofre (`scrPopulate.gml:21`).
   - **Crib (`107`)** ([nt_levelgen.c](file:///c:/Users/doove/OneDrive/Documentos/NT_3DS/nt-recreated-public/nt3ds/source/nt_levelgen.c)): limpiado `NT_CANDIDATE_CHEST` en el resto de tiles tras `place_walls_and_candidates` para que los 2 `GiantWeaponChest` nazcan **siempre** en las dos posiciones simétricas del salón inferior 11×7 (`objects/GenCont/Alarm_2.gml:68-69`).
   - **Palace 7-3 (`area_id == 7 && subarea == 3`)**: suprimidos cofres y enemigos normales conforme a `objects/GenCont/Alarm_0.gml:21,45-48`.
3. **Eliminación de líneas negras verticales y horizontales entre tiles ([main.c](file:///c:/Users/doove/OneDrive/Documentos/NT_3DS/source/platform/main.c))**:
   - Activado filtrado `GPU_NEAREST` (`C3D_TexSetFilter(..., GPU_NEAREST, GPU_NEAREST)`) al cargar el atlas del área en `load_area_atlas()` (evita sangrado lineal de téxeles vecinos del atlas).
   - Redondeo a píxeles enteros (`floorf(camera + 0.5f)` y `floorf(sx/sy)`) en `render_top()` para eliminar grietas subpíxel entre tiles adyacentes.
4. **Galería de Sprites con sección de Personajes Jugables (`L`/`R`) ([main.c](file:///c:/Users/doove/OneDrive/Documentos/NT_3DS/source/platform/main.c))**:
   - `L` o `R` alterna entre la sección **Enemigos** (60 perfiles, 6 estados) y la nueva sección **Personajes** (los 12 mutantes jugables `Fish`..`Rogue`, 4 estados `idle`/`walk`/`hurt`/`dead` animados a 30 Hz desde `g_char_sheet`).

### Verificación ejecutada (probado en PC / compila ARM; no probado en consola)
- `make -C nt-recreated-public/nt3ds test`: **10 de 10 suites PASS; 0 FAIL** (incluye regresiones de Palace 7-3 sin cofres/enemigos y `scrAreaGetDifficulty` 1-1→1, 2-1→4, 7-1→13).
- `node nt-recreated-public/nt3ds/tools/check_hud_formats.js`: `printf format check passed: 22 calls; literal formats and argument counts match.`
- Build ARM (`make all PYTHON='.venv/Scripts/python.exe' NODE=node`): exit code **`0`**, **0 warnings nuevos**, `nt3ds_runtime.elf` y `nt3ds_runtime.3dsx` enlazados.
- **No probado en Old 3DS ni Azahar/Citra.**


## Hito 4C — Revisión final 1:1 (Raven vuelo, Necromancer arma + ReviveCircle, rayos instantáneos de Cristales, SnowBot carga, SnowMan + 3 SnowBandits) (11-dic-2026)

### Cambios aplicados tras la prueba en Old 3DS
1. **`Raven` vuelo (`scripts/scrRavenLift/scrRavenLift.gml:1-43`, `objects/RavenFly/Step_0.gml:4-26`, `Draw_0.gml:4-8`)**:
   - Implementadas las 3 fases de vuelo en `NtGameEnemy` (`flight_phase`: 1 = `sprRavenLift` `z -= 3`, 2 = `sprRavenFly` a 6 px/tick hacia suelo válido, 3 = `sprRavenLand` `z += 3`) con su arma `sprRavenGun` acompañando la altura `y + 2 + z`.
   - Empaquetados `sprRavenLift`, `sprRavenFly`, `sprRavenLand` en el atlas de Área 3 (Scrapyards).
2. **`Necromancer` arma y círculo de invocación (`objects/Necromancer/Draw_0.gml:4-5`, `Alarm_1.gml:14-42`, `objects/ReviveCircle/Create_0.gml:1-2`, `Alarm_0.gml:1-16`)**:
   - Dibuja `sprNecrogun` en `NT_GAME_DRAW_ENEMY_WEAPON` y genera el círculo animado `ReviveCircle` (`sprNecroReviveArea`, 30 ticks a 0.4 frame/tick, `NT_GAME_DRAW_REVIVE_CIRCLE`) sobre el cadáver más cercano (o cerca de Necromancer en Mapa Debug), reviviéndolo en un `Freak` al expirar los 30 ticks. Empaquetados en el atlas de Área 6 (Labs).
3. **Cristales (`LaserCrystal`, `InvLaserCrystal`, `LightningCrystal`) 1:1 (`LaserCrystal/Alarm_1..2.gml`, `LightningCrystal/Alarm_1..2.gml`, `Laser/Alarm_0.gml:1-14`, `Laser/Step_0.gml:4-8`)**:
   - Reemplazados los disparos lentos por **raycast instantáneo**: `EnemyLaser` traza el rayo completo hasta chocar con `Wall` (hasta 320 px), aplica daño 1 instantáneo en la línea y se dibuja en `NT_GAME_DRAW_ENEMY_LASER_BEAM` encogiéndose durante 6 ticks; `LightningCrystal` traza un rayo eléctrico quebrado multi-segmento (`NT_GAME_DRAW_ENEMY_LIGHTNING`, 84–182 px hasta `Wall`).
4. **`SnowBot` carga con sprite real (`objects/SnowBot/Create_0.gml:10`, `Alarm_1.gml:7-14`)**:
   - Rama dedicada en `nt_gameplay.c`: al embestir (`distance < 140`, `walk_ticks = 40`, `melee_damage = 4`) activa `fire_ticks = 40` para dibujar `sprSnowBotFire` (`NT_GAME_STATE_FIRE`) durante toda la embestida y volver a `sprSnowBotIdle`/`Walk` al terminar.
5. **`SnowMan` y 3 Bandidos de Nieve (`objects/SnowMan/Create_0.gml:1-6`, `Destroy_0.gml:1-2`, `objects/Bandit/Create_0.gml:42-47`)**:
   - Añadido `SnowMan` a `generate_enemy_data.js` (**61 perfiles totales**, todos accesibles en el **Mapa Debug** y la **Galería**), al atlas de Área 5 (Frozen City) y a la población de Área 5.
   - Al destruirse `SnowMan`, genera **3 `Bandit`**s. En Área 5, `Bandit` empaqueta automáticamente `sprSnowBanditIdle`/`Walk`/`Hurt`/`Dead` + `sprBanditGun` (`Bandit/Create_0.gml:42-47`).

### Verificación ejecutada (probado en PC / compila ARM; no probado en consola)
- `make -C nt-recreated-public/nt3ds test`: **10 de 10 suites PASS; 0 FAIL** (incluye regresiones de `SnowMan → 3 Bandits`, `Necromancer ReviveCircle`, `LaserCrystal` beam instantáneo, `LightningCrystal` rayo eléctrico y `Raven` vuelo).
- `node nt-recreated-public/nt3ds/tools/check_hud_formats.js`: `printf format check passed: 22 calls; literal formats and argument counts match.`
- Build ARM (`make all PYTHON='.venv/Scripts/python.exe' NODE=node`): exit code **`0`**, **0 warnings nuevos**, **18 atlas `.t3x`** generados (`0 source sprites replaced by placeholders`; FX exclusivos de `Raven` en Área 3 y `Necromancer` en Área 6 para mantener Área 5 dentro de 1024×1024), `nt3ds_runtime.elf` y `nt3ds_runtime.3dsx` enlazados.
- **No probado en Old 3DS ni Azahar/Citra.**


## Hito 4C — Auditoría exhaustiva de las 65 entidades no-jefe + Fix de iconos CharSelect + Regla de rigor en AGENTS.md (11-dic-2026)

### Hallazgos de la auditoría GML y correcciones aplicadas
1. **Regla permanente en `AGENTS.md` (Sección 2)**: añadido el cuestionario obligatorio de auditoría GML (*¿Cuándo hace esto? ¿Por qué lo hace? ¿Qué lo desencadena? ¿Qué encadena? ¿Qué llama? ¿Con quiénes interactúa?*) aplicable tanto a lógica como a **todos** los sprites asociados (cuerpo en todos los estados, armas, objetos, animaciones de respuesta, avisos y proyectiles).
2. **`Guardian` sin animación de caminar**: confirmado en `objects/Guardian/Create_0.gml:5-6` (`spr_idle = sprGuardianIdle; spr_walk = sprGuardianIdle`) y en `sprites/sprGuardian*`: **en el GML original no existe `sprGuardianWalk`** (flota usando `sprGuardianIdle`). Lo que faltaba y se corrigió en `nt_gameplay.c` / `prepare_area_assets.py`: activar `fire_ticks = 12` al disparar (`sprGuardianFire`, `Guardian/Alarm_1.gml:14-15`) y empaquetar `sprGuardianDisappear` en su ranura `tell`.
3. **Brechas detectadas por la auditoría automatizada sobre todos los eventos/sprites del GML y corregidas**:
   - **`Jock`**: `objects/Jock/Draw_0.gml` dibuja `sprBanditGun` → añadido en `enemy_draw`.
   - **`SnowTank`**: `objects/SnowTank/Draw_0.gml` dibuja `sprLaserSight` → añadido en `enemy_draw` con `aiming = 1`.
   - **`DogGuardian`**: `DogGuardian/Alarm_1.gml:11` usa `sprDogGuardianCharge` y `sprDogGuardianJumpUp` → empaquetados en sus ranuras `fire`/`tell`.
   - **`ExploGuardian`, `FireBaller`, `SuperFireBaller`, `Crab`, `Turtle`, `Wolf`**: ahora activan `fire_ticks = 12` al disparar para reproducir sus `spr_fire` reales.
4. **4 enemigos no-jefe restantes incorporados al Mapa Debug (65 perfiles totales)**:
   - Añadidos `CrownGuardian` (Área 100 Vault), `PopoFreak` (Área 106 HQ), `SuperFrog` y `FrogEgg` (Área 2) en `generate_enemy_data.js` y `prepare_area_assets.py`. Los únicos objetos hijos de `enemy` excluidos son clases abstractas (`bossenemy`, `crystaltype`), dummies de tutorial (`Dummy`, `TutorialTarget`), proyectiles ya portados (`FiredMaggot`) y spawns de jefe/van (`BigDogMissile`, `ScrapBossMissile`, `Van`, `HostileHorror`).
5. **Iconos de `CharSelect` ocultos tras rectángulos (`source/platform/main.c`)**:
   - Causa raíz: la barra inferior (`0.3f`) y el marco amarillo (`0.35f`) tenían profundidad Z mayor que `C2D_DrawSprite(&icon)` (profundidad por defecto `0.0f`), tapando los 12 sprites `sprCharSelect`. Corregido con barra a `0.10f`, marco a `0.20f` y `C2D_SpriteSetDepth(&icon, 0.45f)`.

### Verificación ejecutada (probado en PC / compila ARM; no probado en consola)
- `generate_enemy_data.js`: `Generated 65 world enemy records, 200 world spawn entries across 13 areas, 63 scrDrop records from GML.`
- `prepare_area_assets.py`: `Generated 18 area atlases; 0 source sprites replaced by placeholders.`
- `make -C nt-recreated-public/nt3ds test`: **10 de 10 suites PASS; 0 FAIL** (instancia, actualiza, mata y anima cadáver hasta el último frame de los 65 perfiles).
- `node nt-recreated-public/nt3ds/tools/check_hud_formats.js`: `printf format check passed: 22 calls; literal formats and argument counts match.`
- Build ARM (`make all PYTHON='.venv/Scripts/python.exe' NODE=node`): exit code **`0`**, **0 warnings nuevos**, **18 atlas `.t3x`** con `lz11`, `nt3ds_runtime.elf`, `nt3ds_runtime.smdh` y `nt3ds_runtime.3dsx` enlazados.
- **No probado en Old 3DS ni Azahar/Citra.**


## Hito 4C — Correcciones de consola: densidad GML, Necromancer/SnowMan/Turret/ExploFreak, barriles vs balas enemigas, cadencia enemiga, iconos de munición y línea `3DS:` FPS (11-dic-2026)

### Causas raíz halladas y correcciones aplicadas
1. **Exceso de enemigos fuera de Desert/Sewers (`nt_gameplay.c`)**:
   - Causa raíz: `spawn_world_branch_at()` tenía un fallback artificial que forzaba un spawn aunque fallaran todas las ramas probabilísticas `if (random(...) < 1)`. En `scripts/scrPopEnemies/scrPopEnemies.gml`, áreas como Palace (`random(2) > 1` + `random(4) < 1`), Labs, City, Caves, Scrapyards, Oasis y Mansion **no tienen rama `else`** y simplemente no generan enemigo cuando fallan esas tiradas. Eliminado el fallback artificial y añadida la puerta `random(2) > 1` de Palace (`scrPopEnemies.gml:113`).
2. **`Necromancer` sin arma ni `ReviveCircle` en Mapa Debug (`generate_enemy_data.js`)**:
   - Causa raíz: `Necromancer` aparecía primero en la rama de loop de Área 5 (`scrPopEnemies.gml:91`), quedando con `primary_area_id = 5` mientras `sprNecrogun` y `sprNecroReviveArea` solo estaban empaquetados en Área 6 (Labs). Corregido `primaryAreaOf['Necromancer'] = 6` (y `Turret = 6`, `Raven = 3`).
3. **`SnowMan` sin sprites en Mapa Debug (`prepare_area_assets.py`)**:
   - Causa raíz: `SnowMan` faltaba en la lista de props permitidos de `area_enemy_objects()`, por lo que no entraba al atlas de Área 5. Añadido `"SnowMan"` → ahora empaquetado con `sprSnowMan`, `sprSnowManHurt`, `sprSnowManDead` (**0 placeholders**).
4. **`Turret` en bucle infinito de salir del suelo (`prepare_area_assets.py`)**:
   - Causa raíz: `Turret/Create_0.gml:5-6` asigna `spr_idle = sprTurretAppear` (11 frames) y `spr_walk = sprTurretIdle` (1 frame). Fijado `ENEMY_SPRITE_OVERRIDES["Turret"] = {"idle": "sprTurretIdle", "tell": "sprTurretAppear"}` para que permanezca desplegada en `sprTurretIdle` y use `sprTurretFire` al disparar.
5. **`ExploFreak` y barriles golpeados por balas enemigas (`nt_gameplay.c`)**:
   - `ExploFreak` ahora detona al acercarse a `< 28 px` del objetivo (generando `Explosion`).
   - En `update_projectiles()`, los proyectiles hostiles (`team = 1`) ahora también dañan props destructibles (`team = 0`: `Barrel`, `GoldBarrel`, `RadChest`, `RadMaggotChest`, `SnowMan`).
6. **Cadencia de disparo enemiga alineada al GML (`nt_gameplay.c`)**:
   - `Turret`: `alarm 50..60` (`Turret/Alarm_1.gml:1`), dispara en `3/4` a `< 160 px`.
   - `Shotgunner` (`Gator`/`BuffGator`/`Molesarge`/`JungleBandit`): `alarm 30..45`, dispara en `1/3` (`Gator/Alarm_1.gml:6`).
   - `Heavy` (`SnowTank`/`FireBaller`/`SuperFireBaller`): `alarm 40..60`, dispara en `1/3`.
   - `Crystal` (`LaserCrystal`/`InvLaserCrystal`/`LightningCrystal`/`Guardian`/`CrownGuardian`): `alarm 55..85` (`LaserCrystal/Alarm_1.gml:11`).
   - `EliteGrunt`: `alarm 25..40`, ráfaga en `1/3`; familia `Bandit` (`Wolf`/`Crab`/`Molefish`/`Grunt`/`Raven`): `alarm 25..40`, dispara en `1/4` (`Bandit/Alarm_1.gml:7`).
7. **Iconos de munición y línea `3DS:` FPS en pantalla inferior (`nt_hud.c`, `source/platform/main.c`)**:
   - Corregida la inversión de frames según `scripts/scrDrawPlayerHUD/scrDrawPlayerHUD.gml:218,229` (`_frames - ceil(pct * _frames)`: frame 0 = lleno, último frame = vacío) y dibujados a **escala 2×**, centrados y más juntos en la parte inferior (`x = 20 + i * 56`, `y = 196`).
   - Añadida la línea fija **`3DS: %u FPS (30/30)`** justo encima de `CPU` en `nt_hud.c` (test `test_hud.c` actualizado).

### Verificación ejecutada (probado en PC / compila ARM; no probado en consola)
- `make -C nt-recreated-public/nt3ds test`: **10 de 10 suites PASS; 0 FAIL** (incluye `test_hud` con `3DS: -- FPS (30/30)` y regresión de `ExploFreak`).
- `node nt-recreated-public/nt3ds/tools/check_hud_formats.js`: `printf format check passed: 22 calls; literal formats and argument counts match.`
- Build ARM (`make all PYTHON='.venv/Scripts/python.exe' NODE=node`): exit code **`0`**, **0 warnings nuevos**, **18 atlas `.t3x`** (`0 placeholders`), `nt3ds_runtime.3dsx` generado.
- **No probado en Old 3DS ni Azahar/Citra.**


## Hito 4C — ToxicBarrel, SuperFrog/FrogEgg, daño de armas 1:1 sin i-frames enemigos, cadáveres, props excluidos de enemigos, RadChest al caminar y PopoExplosion/IDPDSpawn (11-dic-2026)

### Cambios aplicados con rigor 1:1 desde el GML
1. **`ToxicBarrel`, `ToxicGas`, `Exploder`, `SuperFrog` y `FrogEgg`**:
   - **`ToxicBarrel`** (`objects/ToxicBarrel/Destroy_0.gml:1-9`, Área 2 Sewers): añadido a `generate_enemy_data.js` (**66 perfiles totales**, todos en Mapa Debug) y al atlas/población de Área 2. Al destruirse crea `Explosion` (encadenando la detonación de `Exploder` cercanos) + 8 nubes `ToxicGas` (`sprToxicGas`, fricción `0.01`, intangibles los primeros 10 ticks, luego daño 1 periódico; `Exploder`, `SuperFrog`, `FrogEgg` y `ToxicBarrel` son inmunes).
   - **`Exploder`** (`objects/Exploder/Destroy_0.gml:4-12`): actualizado a **8 `EnemyBullet2` radiales** (cada `45°`, vel 4).
   - **`SuperFrog`** (`objects/SuperFrog/Create_0.gml`, `Alarm_2.gml:1-2`, `Destroy_0.gml:5-28`): al caminar suelta `ToxicGas` y dispara `EnemyBullet2` en ángulo aleatorio; al morir suelta `ToxicGas` + **20 `EnemyBullet2` radiales** (cada `18°`, vel 4).
   - **`FrogEgg`**: eclosiona en `SuperFrog` si permanece vivo o libera `ToxicGas` al romperse.
2. **Por qué salían disparados los cadáveres al morir (`nt_gameplay.c`)**:
   - En `nt_game_damage_enemy` el knockback se sumaba íntegro a `entity->vx/vy` justo antes de morir y el cadáver heredaba hasta `16 px/tick`. Corregido escalando el knockback (`×0.45`), anclando todos los props (`is_prop`) y `Sniper` en `vx = vy = 0` y limitando el deslizamiento inicial del cadáver a `<= 5 px/tick` con fricción `0.4` (`Corpse/Create_0.gml:4`).
3. **`RadChest` y `RadMaggotChest` al caminar sobre ellos (`objects/RadChest/Collision_Player.gml:1-4`)**:
   - Además de recibir daño de proyectiles enemigos, ahora se rompen automáticamente cuando el jugador pasa por encima (`distance < 18 px`, generando `ExploderExplo` sin daño y `RadMaggot`s si está contaminado).
4. **Consistencia 1:1 del daño de las 7 armas del jugador (`scripts/scr_hit/scr_hit.gml`)**:
   - Causa raíz: `nt_game_damage_enemy` tenía una guarda `if (enemy->hurt_ticks) return false;` que daba 6 ticks de invulnerabilidad a los enemigos (en GML solo `Player` tiene `nexthurt`, **los enemigos nunca tienen i-frames**), haciendo que Shotgun (7 perdigones), Shovel (3 cortes), Machinegun (5 ticks) y Grenade (impacto + explosión) perdieran golpes. Eliminada la guarda de i-frames en enemigos manteniendo el destello visual `NT_GAME_STATE_HURT`.
5. **Por qué barriles y contenedores de rad se contaban como enemigos (`nt_gameplay.c`)**:
   - Causa raíz: `nt_game_live_enemies()` devolvía `game->enemy_pool.live` (que incluía los props destructibles). Ahora cuenta exclusivamente `!enemy->is_prop`, de modo que `Barrel`, `GoldBarrel`, `ToxicBarrel`, `RadChest`, `RadMaggotChest` y `SnowMan` nunca aparecen en el contador de enemigos.
6. **Explosión azul IDPD (`PopoExplosion`) y portales IDPD en Palace (`IDPDSpawn`)**:
   - `PopoNade` (`objects/PopoNade/Destroy_0.gml:1`, `PopoExplosion/Create_0.gml:23`) ahora detona en **`PopoExplosion`** azul (`sprPopoExplo`, **8 de daño**).
   - En Palace (`scripts/scrPopEnemies/scrPopEnemies.gml:120-122`, `random(16) < 1`), los refuerzos IDPD aparecen mediante su portal azul **`IDPDSpawn`** (`sprIDPDPortalCharge` 40 ticks → `sprIDPDPortalClose` 12 ticks, `IDPDSpawn/Create_0.gml:28`, `Alarm_0.gml:1-3`, `Alarm_1.gml:10-48`), soltando **2 `Grunt`** (50 %), **1 `Inspector`** (25 %) o **1 `Shielder`** (25 %).

### Verificación ejecutada (probado en PC / compila ARM; no probado en consola)
- `generate_enemy_data.js`: `66` registros de enemigos/props, `200` entradas de spawn, `63` registros `scrDrop`.
- `prepare_area_assets.py`: `18` atlas, **0 placeholders**.
- `make -C nt-recreated-public/nt3ds test`: **10 de 10 suites PASS; 0 FAIL**.
- `node nt-recreated-public/nt3ds/tools/check_hud_formats.js`: `printf format check passed: 22 calls; literal formats and argument counts match.`
- Build ARM (`make all PYTHON='.venv/Scripts/python.exe' NODE=node`): exit code **`0`**, **0 warnings nuevos**, **18 atlas `.t3x`**, `nt3ds_runtime.3dsx` generado.
- **No probado en Old 3DS ni Azahar/Citra.**


## Hito 4C — Pasada de fidelidad 1:1 GML (35 puntos de consola) (11-dic-2026)

### Resumen de cambios implementados (con soporte de atlas sin placeholders)
1. **Generador de datos y 18 atlas (`generate_enemy_data.js`, `prepare_area_assets.py`)**:
   - Añadido `WaterMine` (prop de Oasis 101, `max_hp = 20`, 67 registros totales de entidades/enemigos).
   - Empaquetados con **0 placeholders** (`Generated 18 area atlases; 0 source sprites replaced by placeholders.`): `sprWaterMine`/`Hurt`/`Dead` (Area 101), `sprEFlak` (`flak_bullet`, Area 2), `sprBigGuardianBullet` (`big_guardian_bullet`, Area 100), `sprPopoFreakGun` (`popo_freak_gun`, Area 106), `sprInspectorControl` (`inspector_control`, Area 106), `sprGuardianBullet` (orbe real), `sprShielderShieldAppear` / `sprEliteShielderShieldAppear`, `tell = sprGuardianDisappear` para `Guardian`/`CrownGuardian` y `tell = sprExploGuardianCharge` para `ExploGuardian`.
2. **Armas del jugador (`nt_gameplay.c`)**:
   - **Crossbow (#35)**: línea roja `sprLaserSight` desde el jugador hasta la pared más cercana.
   - **Shovel (#11, #34)**: genera sus 3 `HeavySlash` 14 px por delante del jugador (alcance largo) y refleja proyectiles hostiles (`hostile = 0`, 1.2× velocidad en dirección de puntería).
   - **Grenade Launcher (#33)**: corregido bug crítico por el que las granadas entraban en `Bullet2` fade (`speed < 6.0f`) y desaparecían antes de llegar al fuse de 60 ticks; ahora explotan siempre con `sprExplosion` (`NT_GAME_DRAW_ENEMY_EXPLOSION`) y destruyen paredes adyacentes (`Explosion/Collision_Wall.gml`).
3. **Enemigos y props 1:1 (`nt_gameplay.c`, `nt_gameplay.h`, `source/platform/main.c`)**:
   - `BuffGator` (#2): aviso `sprAssassinNotice` (15 ticks) + `EnemyFlak` (`sprEFlak`, `hostile=20`) que se divide en 16 `EnemyBullet3`.
   - `Gator` (#5): aviso `sprAssassinNotice` (10 ticks) + 6 `EnemyBullet3` (`±25°`, vel `10..14`).
   - `Exploder` (#3) y `SuperFrog` (#29): reemplazada la explosión naranja por `ExploderExplo` (`bullet_hit=4`, 0 daño); `SuperFrog` dispara `EnemyBullet2` cada 3 ticks (`SuperFrog/Alarm_2.gml:1-2`) + `ToxicGas`.
   - `SuperFireBaller` (#4) y `FireBaller` (#19): retroceden mientras disparan (3 `Fireball` en línea a vel `3,4,5` vs 1 `Fireball` a vel `3`).
   - `Raven` (#6): siempre ráfaga de 3 `EnemyBullet1` (`±8°`, vel `4`, `alarm2=5`).
   - `LightningCrystal` (#7): ráfaga de 4 rayos `EnemyLightning` en cadena.
   - `SnowTank` (#8): mira láser `sprLaserSight` + 16 pares sinusoidales `EnemyBullet4` (`±sin*20°`, vel `12`).
   - `ExploGuardian` (#9): carga de 60 ticks (`sprExploGuardianCharge`, `TELL`) → 14 `ExploguardianBullet` radiales (vel `10`); si muere cargando, 14 más lentos (vel `4`), sin explosión naranja.
   - `Wolf` (#10): embestida (`spr_fire`, vel `5`) + 3 `EnemyBullet1` (`0°, ±20°`, vel `4`).
   - `Turret` (#12): ráfaga rápida de 10 `EnemyBullet1` (`alarm2=3`, vel `8`) y posicionamiento medio en Mapa Debug para disparar siempre al dummy.
   - `JungleBandit` (#13): ráfaga rápida de 6 `EnemyBullet3` (`±8°`, vel `11..13`).
   - `Guardian` (#14) y `CrownGuardian` (#27): `sprGuardianDisappear` (18 ticks `TELL`) antes de teletransportarse; `Guardian` dispara orbes `sprGuardianBullet` reales y `CrownGuardian` dispara `BigGuardianBullet` (`hostile=21`, 12 daño) que se divide en 28 `GuardianBullet` (4×7).
   - `Grunt` (#15): ráfaga rápida de 4 `IDPDBullet` (`±3°`, vel `8`), voltereta y `PopoNade`.
   - `Crab` (#16): 8 ticks de doble chorro `EnemyBullet2` (`±20°`, vel `5..7`, `sprCrabFire`).
   - `WaterMine` (#17): prop de Oasis 101; al destruirse crea `Explosion` + 16 `EnemyBullet3` radiales (`22.5°`, vel `5..12`).
   - `Turtle` (#18): giro de caparazón (`sprTurtleFire`, `fire_ticks=50`) durante embestida de 50 ticks.
   - `Jock` (#20): retirada el arma `sprBanditGun`.
   - `Molefish` (#21) y `Molesarge` (#22): `Molefish` dispara `EnemyBullet1` (`±2°`, vel `4`) a `> 96 px`; `Molesarge` retrocede (vel `3`) y dispara 3 `EnemyBullet3` (`±10°`, vel `10..12`).
   - `EliteGrunt` (#23): impulso jetpack (`max_speed=10`) + cohete `JockRocket`/`PopoRocket` + ráfaga de 4 `IDPDBullet`.
   - `Shielder` (#24) y `EliteShielder` (#24, #25): animación de escudo en bucle (`sprShielderShieldAppear` / `sprEliteShielderShieldAppear`) + efecto azul de portal de teletransporte al finalizar escudo en `EliteShielder`.
   - `Inspector` y `EliteInspector` (#26): aura `sprInspectorControl` (`NT_GAME_DRAW_INSPECTOR_CONTROL`) y telequinesis activa sobre proyectiles del jugador en un radio de 96 px.
   - `PopoFreak` (#28): arma `sprPopoFreakGun`, ráfaga doble de 8 ticks `IDPDBullet` (`±50°` y `±20°`) y suelta 3 `PopoNade` al morir (1/4 normal, 100 % en Debug).
   - `FrogEgg` (#30): totalmente estático (`max_speed = 0`) y eclosiona en `Exploder` (`FrogEgg/Alarm_1.gml:6`).
   - `Ratking` (#31): umbral GML real de 24 `FastRat` también en Mapa Debug (camina a vel `<= 2` sin transformarse prematuramente).
   - `SnowBot` (#32): velocidad máx al caminar `3.0` y al embestir `8.0` (`SnowBot/Other_10.gml:11-12`).
   - **Mapa Debug**: los proyectiles hostiles ya no son consumidos por el jugador invulnerable para que se aprecien completos hasta el dummy/pared.

### Verificación ejecutada (probado en PC / compila ARM; no probado en consola)
1. `make -C nt-recreated-public/nt3ds test` (GCC 16 UCRT64, sin sanitizers, incluye `test_35_item_gml_regressions` y `smoke_test`):
```text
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
2. `node nt-recreated-public/nt3ds/tools/check_hud_formats.js`:
```text
printf format check passed: 22 calls; literal formats and argument counts match.
```
3. Build ARM (`make all PYTHON='.venv/Scripts/python.exe' NODE=node`): exit code `0`, 0 warnings nuevos, 18 atlas `.t3x` comprimidos con `lz11`, `nt3ds_runtime.elf` y `nt3ds_runtime.3dsx` generados. **Pendiente de prueba en Old 3DS / Azahar / Citra por el usuario.**


## Hito 4C — Pasada de fidelidad 1:1 GML (17 puntos de consola) (11-dic-2026)

### Cambios aplicados
1. **`DogGuardian` (#1)**: ataque encadenado de 3 saltos (`DogGuardian/Alarm_1.gml:9-18`, `Alarm_2.gml:1-5`, `Other_10.gml:18-35`, `Alarm_3.gml:1-21`): carga 10 ticks (`sprDogGuardianCharge`), salto a vel `8` (`sprDogGuardianJumpUp`, 16 ticks) y aterrizaje con `PortalClear` que destruye muros cercanos (`clear_walls_radius`).
2. **Destrucción de terreno al morir (#2)**: `ExploGuardian`, `DogGuardian`, `Guardian` y `CrownGuardian` ejecutan `PortalClear` (`clear_walls_radius(28 px)`) al destruirse (`Destroy_0.gml`).
3. **`Grunt` y `EliteGrunt` roll (#3, #4)**: `Grunt` ejecuta giro de 720° a vel `5` durante 18 ticks (`Grunt/Other_10.gml:21-30`) y `EliteGrunt` ejecuta dash jetpack rotado a vel `7` durante 22 ticks (`EliteGrunt/Step_0.gml:31-42`), visibles tanto en partida normal como en Mapa Debug (`draw_enemy_sprite` rota el cuerpo al rodar).
4. **`ToxicBarrel` (#5)**: adaptado el efecto de destrucción a `ExploderExplo` (`bullet_hit=4`) + nube de `ToxicGas` (sin explosión naranja).
5. **`FrogEgg` (#6)**: `friction = 1000` (`FrogEgg/Create_0.gml:18`) — ignora el retroceso al recibir daño para no deslizarse ni rodar.
6. **Orientación de armas enemigas (#7)**: `update_enemy_animation` ya no sobrescribe `facing` con `vx` en enemigos con arma de fuego, y `main.c` espeja verticalmente las armas enemigas según el semiplano de `gun_angle` (evitando armas de cabeza).
7. **Posición de armas del jugador (#8)**: corregido en `main.c` (`draw_player_weapon`) el bug de doble sustracción de origen (`C2D_SpriteSetCenter` ya alinea `(ox, oy)` a `(sx, sy)`), devolviendo `Shovel` y todas las armas a su posición exacta.
8. **Sprites y tamaños de proyectiles (#9)**: `NT_GAME_DRAW_BULLET` y `NT_GAME_DRAW_PELLET` dibujan a escala nativa `NT_WORLD_SCALE` 1:1 centrados (eliminado el estirado artificial 16×16).
9. **Hitboxes enemigos y barrido de proyectiles (#10)**: `projectile_hit_enemy` usa ahora los extents reales de `slash` (`18 px`), `bolt`, `grenade` y `plasma`; `update_projectiles` barre punto medio y punto final en proyectiles rápidos (`> 8 px/tick`) para eliminar el tunneling.
10. **Velocidad idle de `RadChest` / `RadMaggotChest` (#11)**: `RadChest/Create_0.gml:15` + `chestprop/Step_0.gml:4-7` (brillo lento ocasional en vez de ciclo continuo a `0.4/tick`).
11. **`MeleeBandit` falsa muerte (#12) y `JungleAssassin` ocultamiento (#13)**: empaquetados `sprMeleeFake` y `sprJungleAssassinHide` (`NT_GAME_STATE_TELL`), nacen ocultos (`rage = 2`) sin arma visible y despiertan por cercanía (`< 64 px` con LOS), daño o al ser el último enemigo (en Mapa Debug despiertan tras 1 s).
12. **Generación de enemigos y probabilidades exactas (#14, #15)**: añadidos los gates faltantes de `scrPopEnemies.gml:57` (Scrapyards `random(5)<4`), `scrPopEnemies.gml:172` (HQ `random(12)<1`), el override exacto de Pizza Sewers (`scrPopulate.gml:259-269`: exactamente 4 `Turtle` + 1 `Rat`) y normalización de densidad de Pasada 1 a la referencia GML de ~110 pisos cuando un mapa tiene más casillas candidatas.
13. **Portal completo del GML (#16)**: `PortalShock` (radio 72 px) al aparecer abre cofres cercanos y rompe `RadChest`/`RadMaggotChest`; atrae `WepPickup` a `< 96 px` (`Portal/Create_0.gml:47-50`), atrae `Ammo`/`HP` al jugador desde cualquier distancia y otorga invulnerabilidad total mientras `portal_entering` (`Portal/Collision_Player.gml:7-8`).
14. **IDPD visibles en modo normal (#17)**: empaquetados los 6 miembros de la IDPD (`Grunt`, `Inspector`, `Shielder`, `EliteGrunt`, `EliteInspector`, `EliteShielder`) también en el atlas de Palace (Area 7) además de HQ (Area 106), con **0 placeholders** en los 18 atlas.

### Verificación ejecutada (probado en PC / compila ARM; no probado en consola)
- `make -C nt-recreated-public/nt3ds test` (incluye `test_17_item_gml_regressions` y `smoke_test`): **10 de 10 suites PASS; 0 FAIL.**
- `node nt-recreated-public/nt3ds/tools/check_hud_formats.js`: `printf format check passed: 22 calls; literal formats and argument counts match.`
- Build ARM (`make all PYTHON='.venv/Scripts/python.exe' NODE=node`): exit code **0**, **0 warnings nuevos**, 18 atlas `.t3x` (`lz11`), `nt3ds_runtime.elf` y `nt3ds_runtime.3dsx` generados. **Pendiente de prueba en Old 3DS / Azahar / Citra.**


## Hito 4C — Pasada de fidelidad 1:1 GML (16 puntos de consola) (11-dic-2026)

### Cambios aplicados
1. **HUD de HP del jugador en pantalla inferior derecha (#1)**: empaquetados `sprHealthBar` y `sprHealthFill` (frames 0=flash blanco, 1=HP actual, 2=daño rezagado `lsthealth`) en todos los atlas; dibujado en `x = 220, y = 8` de la pantalla inferior (`scripts/scrDrawPlayerHUD/scrDrawPlayerHUD.gml:17-97`) sin tapar el texto del sistema a la izquierda (ancho acotado a `210 px`), con barra de daño rezagado (`player_last_hp`), destello blanco al recibir daño y texto `"%d/%d"` centrado.
2. **Zonas con 0 o 1 enemigo (#2)**: corregida Pasada 2 en `nt_game_spawn_area_population` para no ejecutar `break` tras un fallo probabilístico de `spawn_world_branch_at` (HQ `1/12`, Palace `1/2`, Scrapyards `4/5`), garantizando alcanzar `min_cap = 3 + floor(hard / 1.5)`.
3. **Destello pre-explosión de `PopoNade` (#3) y `Grenade` (#9)**: implementada la lógica de `Grenade/Draw_0.gml:4-11` (`flash_at = 20` para `PopoNade`, `flash_at = 10` para `Grenade`) con tinte alterno blanco/negro (`C2D_PlainImageTint` + `C2D_DrawSpriteTinted`).
4. **Posición de armas del jugador en los 360° (#4)** y **de enemigos (#5)**: normalizado `angle` a `[0, 360)` en `draw_player_weapon` y `NT_GAME_DRAW_PLAYER` (evitando armas al revés en ángulos negativos); `Shovel` usa `player_melee_flip` y `±120°` (`Player/Draw_0.gml:29-31,108-111`); exportado el origen real de `sprPopoFreakGun`.
5. **Reflejo y destrucción melee fiel al GML (#6, #8, #14)**: `Slash/Collision_projectile.gml:1-25` — `typ==0` (láser/slash/explosión) no se afecta, `typ==2` (`FiredMaggot`, `CarThrow`) se destruye, `Grenade` (incluso propia) se batea a vel `12`, y `typ==1` (balas/orbes/cohetes/flak/bolas de fuego/`PopoNade`) se refleja **conservando su sprite original** (`NtGameProjectile.visual_kind`). Las muertes melee no anulan gases (`decor_ring`) ni balas de muerte (`pending_hostile_projectiles`).
6. **Pausas/tiempos de ataque de enemigos (#7)**: auditadas y ajustadas las pausas entre ráfagas/ataques (`SuperFireBaller` 20..40, `SuperFrog` solo al caminar, `Crab` 55, `Turret` 75, `PopoFreak` 55, `Raven` 45, `Grunt` 40..55, `FireBaller` 30..45).
7. **Sprites reales de balas del jugador (#10, #12) y salida desde el arma (#11)**: `prepare_area_assets.py` empaqueta el frame 1 (proyectil en vuelo, no el frame 0 de fogonazo) de `sprBullet1` y `sprBullet2`; `Bolt` pasa de frame 0 a 1 tras tick 0; `PlasmaBall` escala proporcionalmente a `visual_scale`; todos los proyectiles de jugador y enemigos con arma salen desde la boca del arma (`+8 px` en dirección de tiro, `+14 px` en `Shovel`).
8. **`WaterMine` (#13) y `SnowMan` (#15, #16)**: `is_prop` ya no recibe knockback (evitando deslizamiento/giro/punto amarillo) y `draw_enemy_sprite` hace fallback a `idle` si falta cualquier estado (`WALK`/`FIRE`/`TELL`/`HURT`); `WaterMine` lanza 16 `EnemyBullet3` desde `y - 12` (`WaterMineExplode/Step_0.gml:17`); `SnowMan` suelta 3 `Bandit`/`SnowBandit` en `x ± 4, y ± 4` (`SnowMan/Destroy_0.gml:1-2`) con `sprEnemyBullet1` a escala 1:1.

### Verificación ejecutada (probado en PC / compila ARM; no probado en consola)
- `make -C nt-recreated-public/nt3ds test` (incluye `test_16_item_gml_regressions` y `smoke_test`): **10 de 10 suites PASS; 0 FAIL.**
- `node nt-recreated-public/nt3ds/tools/check_hud_formats.js`: `printf format check passed: 23 calls; literal formats and argument counts match.`
- Build ARM (`make all PYTHON='.venv/Scripts/python.exe' NODE=node`): exit code **0**, **0 warnings**, 18 atlas `.t3x` (`lz11`, **0 placeholders**), `nt3ds_runtime.elf` y `nt3ds_runtime.3dsx` generados. **Pendiente de prueba en Old 3DS / Azahar / Citra.**


## Hito 4C — Pasada de fidelidad 1:1 GML (17 puntos ronda 2) (11-dic-2026)

### Cambios aplicados
1. **Props sin círculo al destruirse/herirse (#1)**: empaquetado `sprExploderExplo` (6 frames) en `prepare_area_assets.py` para reemplazar el círculo placeholder de `NT_GAME_DRAW_FLOOR_EXPLOSION` en `main.c`.
2. **`EliteShielder` teletransporte (#2)**: separado el portal visual de teletransporte (`bullet_hit = 13u`) de `IDPDSpawn` (`bullet_hit = 12u`) para que teletransportarse nunca genere entidades IDPD extra.
3. **Sprites de proyectiles en vuelo y reflejados (#3, #8, #9, #11, #15)**: todos los proyectiles enemigos de 2 frames (`sprEnemyBullet1`, `sprEBullet3`, `sprIDPDBullet`, `sprEnemyBullet4`, `sprPopoSlug`) avanzan al frame 1 al volar (dejando frame 0 solo para el tick de salida) y los reflejados con melee conservan `visual_kind` exactamente igual al sprite original.
4. **Reglas de facción IDPD (`team_popo = 3`) vs enemigos (`team_enemy = 1`) (#4, #5, #6)**: `PopoExplosion` y proyectiles IDPD dañan al jugador y a enemigos no-IDPD pero son inofensivos para unidades IDPD; proyectiles de enemigos no-IDPD sí dañan a unidades IDPD.
5. **`PopoNade` aviso circundante + blink (#7)**: durante los últimos 30 ticks dibuja el anillo azul `sprIDPDPortalCharge` alrededor de la granada + parpadeo blanco/negro en los últimos 20 ticks (`PopoNade/Step_0.gml:1-6`, `Grenade/Draw_0.gml:4-11`).
6. **`Molesarge` (#8) y `BuffGator` / `EnemyBullet3` (#15)**: `Molesarge` dispara sus 5 `EnemyBullet3` (`0°, ±15°, ±30°`, `Molesarge/Alarm_1.gml:14-48`); `EnemyBullet3` ahora aplica `friction = 0.6` por tick (`EnemyBullet3/Create_0.gml:4`) y se desvanece al frenarse (`speed < 2.2`).
7. **`Turtle` (#10)**: fijado `alarm2_ticks = 50u` junto a `fire_ticks = 50u` para que mantenga la animación de giro `sprTurtleFire` durante toda su embestida de 50 ticks (`Turtle/Other_10.gml:3-9`).
8. **`Guardian` (#12)**, **`DogGuardian` (#13)**, **`LightningCrystal` (#14)** y **`RatkingRage` (#16)**:
   - `DogGuardian` inicia con `alarm_ticks = 15u` en Debug y mantiene `speed = 8` mientras `rage == 2u` (`DogGuardian/Other_10.gml:24`), ejecutando sus 3 saltos encadenados.
   - `LightningCrystal` dibuja rayos quebrados de 10 segmentos con ramificaciones cian/blancas (`LightningCrystal/Alarm_2.gml:6-15`).
   - `RatkingRage` destruye muros al chocar durante su carga (`RatkingRage/Collision_Wall.gml:4`); confirmado en GML (`RatkingRage/Other_10.gml:8`) que `//instance_destroy()` está comentado, por lo que no muere solo tras cargar y solo suelta los 5 `FastRat` al ser asesinado (`RatkingRage/Destroy_0.gml:8-15`).
9. **Orden de dibujado de explosiones (#17)**: en `nt_game_draw` todas las explosiones (`Explosion`, `PlasmaImpact`, `ExploderExplo`, `PopoExplosion`) se dibujan en una pasada final **encima** de todos los sprites, pickups y cadáveres.

### Verificación ejecutada (probado en PC / compila ARM; no probado en consola)
- `make -C nt-recreated-public/nt3ds test` (incluye `test_17_item_round2_regressions` y `smoke_test`): **10 de 10 suites PASS; 0 FAIL.**
- `node nt-recreated-public/nt3ds/tools/check_hud_formats.js`: `printf format check passed: 23 calls; literal formats and argument counts match.`
- Build ARM (`make all PYTHON='.venv/Scripts/python.exe' NODE=node`): exit code **0**, **0 warnings**, 18 atlas `.t3x` (`lz11`, **0 placeholders**), `nt3ds_runtime.elf` y `nt3ds_runtime.3dsx` generados. **Pendiente de prueba en Old 3DS / Azahar / Citra.**


## Hito 4C — Auditoría global de pausas de ataque, bateo de granadas enemigas y sprites de proyectiles (11-dic-2026)

### Cambios aplicados
1. **Auditoría global de tiempos de ataque y pausas de recarga (#1)**:
   - Causa raíz detectada: `alarm_ticks` se descontaba mientras el enemigo ejecutaba su ráfaga (`ammo > 0`), de modo que al agotarse `ammo` en `Alarm_2`, `alarm_ticks` ya estaba en 0 y disparaba otra ráfaga sin pausa.
   - Corregido en `nt_gameplay.c` para **todos** los enemigos con ráfaga/ataque auditados contra sus `Alarm_1.gml` / `Alarm_2.gml` del GML: `Scorpion` (40..50), `GoldScorpion` (40..50), `SnowTank` (45..70), `GoldSnowTank` (35..50), `BuffGator` (45..65), `Gator` (30..45), `ExploGuardian` (35..50), `Guardian`/`CrownGuardian` (30..55), `Wolf` (30..50), `Crab` (40..50), `Turret` (50..60), `JungleBandit` (25..35), `PopoFreak` (35..50), `Grunt` (25..40), `Ratking` (40..50), `Shielder`/`EliteShielder`/`EliteGrunt` (35..50), `Salamander` (30..45), `Raven` (25..35) y `LaserCrystal`/`InvLaserCrystal`/`LightningCrystal` (50..65).
2. **Bateo de granadas enemigas (`PopoNade`) con melee (#2)**:
   - `PopoNade` hereda de `Grenade` (`Slash/Collision_projectile.gml:9-18`); al golpearla con `Shovel` (`HeavySlash`), sale bateada a velocidad `12` en dirección de puntería, conserva `visual_kind = 19u` (`sprPopoNade` + anillo + blink), cambia a equipo del jugador (`hostile = 0u`, `lifetime_ticks = 60u`) y su `PopoExplosion` daña a **todos los enemigos (incluidos IDPD)** sin dañar al jugador.
3. **Sprites reales para todos los proyectiles, sin círculos (#3)**:
   - Empaquetado `sprLightning` (4 frames, Area 4) en `prepare_area_assets.py` (**0 placeholders** en los 18 atlas).
   - `NT_GAME_DRAW_ENEMY_LASER_BEAM` dibuja `sprEnemyLaser` estirado y rotado a lo largo del rayo; `NT_GAME_DRAW_ENEMY_LIGHTNING` dibuja segmentos rotados de `sprLightning` a lo largo de la cadena quebrada.

### Verificación ejecutada (probado en PC / compila ARM; no probado en consola)
- `make -C nt-recreated-public/nt3ds test` (incluye regresiones de pausa post-ráfaga en `Turret` y bateo de `PopoNade` con `Shovel`, más `smoke_test`): **10 de 10 suites PASS; 0 FAIL.**
- `node nt-recreated-public/nt3ds/tools/check_hud_formats.js`: `printf format check passed: 23 calls; literal formats and argument counts match.`
- Build ARM (`make all PYTHON='.venv/Scripts/python.exe' NODE=node`): exit code **0**, **0 warnings**, 18 atlas `.t3x` (`lz11`, **0 placeholders**), `nt3ds_runtime.elf` y `nt3ds_runtime.3dsx` generados. **Pendiente de prueba en Old 3DS / Azahar / Citra.**


## Hito 4C — Corrección de crash Luma3DS (`PC=0x001096D0`, `LR=0x00124F50`) + 11 ajustes GML/UI (11-dic-2026)

### Diagnóstico y corrección del crash (#11)
- Decodificación con `arm-none-eabi-addr2line -e nt3ds_runtime.elf -f -C -i 001096D0 00124F50`:
  - `C2D_SpriteSetPos` (`sprite.h:149`) → `render_hud` (`source/platform/main.c:1838`), `LR` en `C2Di_AppendVtx` (`citro2d-1.7.0/src/base.c:564`) con `FAR = 0x00000000` (lectura NULL).
- Correcciones aplicadas en `source/platform/main.c`:
  1. Duplicado el búfer de objetos de Citro2D (`C2D_Init(C2D_DEFAULT_MAX_OBJECTS * 2)` = `8192`) para evitar saturación de `vtxBuf` en semillas densas con muchos tiles + glifos de HUD.
  2. Comprobación de límites contra `C2D_SpriteSheetCount(g_sheet)`, inicialización a cero (`memset`) y validación `image.tex && image.subtex` antes de cada `C2D_DrawSprite` en la barra de vida.
  3. Reintento automático (hasta 8 veces) si una semilla falla `nt_levelgen_generate` y guarda `if (!g_game.tiles)` en `render_top()`.

### Cambios GML y UI (#1–#10, #12)
1. **`Salamander` (#1)**: empaquetado `sprTrapFire` (Area 3) y cambiado su flujo a `TrapFire` (`hostile=22u`, `NT_GAME_DRAW_TRAP_FIRE`) disparando 1 por tick (`ammo=30`, `alarm2=1`, `Salamander/Alarm_2.gml:12`) para formar un chorro de fuego denso e interconectado.
2. **Tabla melee `typ=2` vs bateo (#2, #4, #6, #9, #10)**:
   - `EnemyBullet2` verde (`hostile=4u`), `GuardianBullet` (`14u`), `ExploguardianBullet` (`15u`), `FiredMaggot` (`6u`) y `TrapFire` (`22u`): **destruidos** al golpear con melee (no reflejados).
   - `JockRocket` / misiles (`12u`): **destruidos y explotan** (`Explosion`) al golpear con melee (`JockRocket/Create_0.gml:7`, `Destroy_0.gml`).
   - `BigGuardianBullet` (`21u`): **destruido** por melee antes de dividirse con 50 % de drop (`BigGuardianBullet/Destroy_0.gml:7`).
   - `CarThrow` (`17u`): **bateado** con melee a velocidad `12` hacia los enemigos (`visual_kind=17u`, 20 daño).
3. **`FireBaller` y `SuperFireBaller` (#3)**: lógica exacta de `FireBaller/Alarm_1.gml` (`random(3)<1`, retrocede y dispara 1 `Fireball` vel 3, `alarm=8`) y `SuperFireBaller/Alarm_1.gml` (`random(5)<4`, retrocede y dispara 3 `Fireball` vel 3, 4, 5, `alarm=8`).
4. **Escudo de `Shielder` y `EliteShielder` (#5)**: `PopoShield/Other_7.gml:9-10` — reinicia `image_index = 0` al activar escudo y congela en el último frame (`count - 1`) en lugar de hacer bucle.
5. **`RadMaggotChest` (#7)**: animación continua a `0.2/tick` sobre sus 4 frames (`< 4.0f`) sin congelarse.
6. **`WaterMine` (#8)**: velocidad inicial `8..13` y corte de fricción en `1.5` para que sus 16 `EnemyBullet3` salgan claramente más allá de la explosión.
7. **Barra de vida más grande (#12)**: escalada a `1.25×` en `hx = 202, hy = 8` con texto `"%d/%d"` a `0.46f` y texto de sistema acotado a `194 px`.

### Verificación ejecutada (probado en PC / compila ARM; no probado en consola)
- `make -C nt-recreated-public/nt3ds test`: **10 de 10 suites PASS; 0 FAIL** (incluye regresión de melee sobre `EnemyBullet2`, `JockRocket`, `GuardianBullet` y `CarThrow`, más `smoke_test`).
- `node nt-recreated-public/nt3ds/tools/check_hud_formats.js`: `printf format check passed: 23 calls; literal formats and argument counts match.`
- Build ARM (`make all PYTHON='.venv/Scripts/python.exe' NODE=node`): exit code **0**, **0 warnings**, 18 atlas `.t3x` (`lz11`, **0 placeholders**), `nt3ds_runtime.elf` y `nt3ds_runtime.3dsx` generados. **Pendiente de prueba en Old 3DS / Azahar / Citra.**


## Pase de ajuste GML: densidad de spawns pre-loop/loop, Turret (`BecomeTurret`) y cofres de Palace 7-3 (2026-12-11)

- **Densidad de enemigos y flujo Pre-Loop (`L0`) vs Loop (`L1+`)**:
  - `nt_gameplay.c`: normalización de tiles elegibles ajustada a la densidad real de `Floor` fuera del radio de 160 px (`55` para áreas `goal=110`, `70` para `goal=130`, en lugar de `90` — `scrArea.gml:125-137`, `scrPopEnemies.gml:8`).
  - `spawn_world_branch_at`: corregido `repeat(N)` para re-tirar `weight_index` en cada iteración (`scrPopEnemies.gml:102-105` en Labs, `145-147` en Mansion), corregido `styleb` a `1/6` (`1/2` en Cursed Caves, `FloorMaker/Create_0.gml:3`), y unificado `Barrel + 3 Bandits` en Desert (`scrPopEnemies.gml:30-35`).
  - Añadido Pass 3 de clústeres de enemigos solo en `loops > 0` (`scrPopulate.gml:288-305`, `random(60) < loops` → `repeat(3 + loops)`), manteniendo `L0` sin enemigos ni clústeres de loop.
  - `main.c` + `nt_hud.h`/`nt_hud.c`: `reset_run_to_desert_l0()` reinicia `g_loops = 0`, `g_subarea = 1` y área `1` (Desert) al iniciar partida nueva o al reiniciar tras morir; `advance_world_after_portal()` sigue `GameCont/Other_5.gml:56-135` (incluyendo retornos de áreas secretas `101/103→3-3`, `102→3-1`, `104→5-1`, `105→5-3`, `7-3→0-1` con `++g_loops`); el HUD muestra `L%u` en la línea de Área.
- **Labs `Turret` (`BecomeTurret` + `sprTurretAppear`)**:
  - `nt_gameplay.c`: `Turret` nace oculta bajo el suelo (`rage=2`, `BecomeTurret.yy` invisible y sin colisión, sin contar en `enemy_spawn_queue`). Si quedan `< 10` enemigos activos en modo normal se autodestruye silenciosamente (`BecomeTurret/Step_0.gml:4-7`). Al acercarse el jugador (`< 120` px, `random(90)<1` con línea de visión; o a los 15 ticks en mapa debug), despierta junto con las demás `BecomeTurret` con LOS (`BecomeTurret/Step_0.gml:12-17`), reproduce los 11 frames de `sprTurretAppear` (`NT_GAME_STATE_TELL`, `rage=1`, ~28 ticks) y pasa a `sprTurretIdle` (`rage=0`, `Turret/Other_7.gml:1`), disparando ráfagas de 10 `EnemyBullet1` (`Turret/Alarm_1.gml`, `Alarm_2.gml`).
- **Palace 7-3 cofres fijos**:
  - `nt_gameplay.c`: en `area_id == 7 && subarea >= max_subarea`, `nt_game_spawn_level_chests` genera `WeaponChest` en `(player_x - 32, player_y - 16)` y `AmmoChest` en `(player_x + 32, player_y - 16)` según `GenCont/Destroy_0.gml:148-165` (corregida además la aserción antigua en `test_gameplay.c:1893` que solo había leído `GenCont/Alarm_0.gml`).
- **Verificación**:
  - `make -C nt-recreated-public/nt3ds test`: **10 de 10 suites PASS; 0 FAIL** (`smoke_test` PASS, nuevo test `test_spawn_density_turret_popup_and_palace73_chests` PASS). *Probado en PC (GCC 16 UCRT64, sin sanitizers).*
  - `node nt-recreated-public/nt3ds/tools/check_hud_formats.js`: **PASS** (`23 calls; literal formats and argument counts match`).
  - Build ARM (`make all PYTHON='.venv/Scripts/python.exe' NODE=node`): **código 0, 0 warnings**, `nt3ds_runtime.elf` y `nt3ds_runtime.3dsx` enlazados. *Compila ARM; no probado en consola ni emulador.*
