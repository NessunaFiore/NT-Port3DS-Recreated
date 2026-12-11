# Inventario de enemigos no-jefe por zonas (generado desde GML)

Fuente de spawns: `scripts/scrPopEnemies/scrPopEnemies.gml`. Objetos y herencia: `objects/<nombre>/<nombre>.yy`.
Total objetos bajo `enemy` no derivados de `bossenemy`: 69.

> Este documento es un inventario, no un port. Todos los perfiles siguen pendientes hasta revisar todos sus eventos y validar su implementación/tests. La tabla refleja los nombres en las listas estáticas de `__spawn`; spawns dinámicos y reglas por condiciones requieren revisión específica.

## Spawn candidates estáticos por área

| Área GML | Enemigos no-jefe citados en `__spawn` | Referencia |
|---|---|---|
| area_desert | Scorpion (peso-lista 4), Bandit (peso-lista 9), Maggot (peso-lista 3), JungleFly (peso-lista 2), MeleeBandit (peso-lista 1), Sniper (peso-lista 1), MaggotSpawn (peso-lista 2), BigMaggot (peso-lista 2) | scripts/scrPopEnemies/scrPopEnemies.gml:21…38 |
| area_sewers | Ratking (peso-lista 5), BuffGator (peso-lista 1), LaserCrystal (peso-lista 1), Rat (peso-lista 10), Exploder (peso-lista 6), SuperFireBaller (peso-lista 1), Gator (peso-lista 2), Bandit (peso-lista 1) | scripts/scrPopEnemies/scrPopEnemies.gml:44…53 |
| area_scrapyards | Sniper (peso-lista 6), Salamander (peso-lista 3), SnowBot (peso-lista 1), Raven (peso-lista 8), BuffGator (peso-lista 1), MeleeBandit (peso-lista 1), Exploder (peso-lista 1), Bandit (peso-lista 1) | scripts/scrPopEnemies/scrPopEnemies.gml:59…78 |
| area_caves | LaserCrystal (peso-lista 4), RhinoFreak (peso-lista 1), LightningCrystal (peso-lista 1), BuffGator (peso-lista 1), ExploFreak (peso-lista 1), Spider (peso-lista 6) | scripts/scrPopEnemies/scrPopEnemies.gml:84…86 |
| area_city | SnowTank (peso-lista 3), DogGuardian (peso-lista 1), ExploGuardian (peso-lista 1), SnowBot (peso-lista 6), Wolf (peso-lista 3), Necromancer (peso-lista 1) | scripts/scrPopEnemies/scrPopEnemies.gml:91…93 |
| area_labs | Ratking (peso-lista 1), RhinoFreak (peso-lista 4), ExploFreak (peso-lista 4), Necromancer (peso-lista 7), LaserCrystal (peso-lista 1), Freak (peso-lista 13) | scripts/scrPopEnemies/scrPopEnemies.gml:98…108 |
| area_palace | ExploGuardian (peso-lista 3), DogGuardian (peso-lista 3), Sniper (peso-lista 1), ExploFreak (peso-lista 1), JungleBandit (peso-lista 2), Guardian (peso-lista 4) | scripts/scrPopEnemies/scrPopEnemies.gml:115…121 |
| area_oasis | Crab (peso-lista 1), BoneFish (peso-lista 1) | scripts/scrPopEnemies/scrPopEnemies.gml:126…130 |
| area_pizza_sewers | Turtle (peso-lista 1) | scripts/scrPopEnemies/scrPopEnemies.gml:135…135 |
| area_mansion | FireBaller (peso-lista 3), Jock (peso-lista 2), SuperFireBaller (peso-lista 1), Molefish (peso-lista 4), Molesarge (peso-lista 1) | scripts/scrPopEnemies/scrPopEnemies.gml:139…146 |
| area_cursed_caves | InvSpider (peso-lista 4), InvLaserCrystal (peso-lista 2) | scripts/scrPopEnemies/scrPopEnemies.gml:152…152 |
| area_jungle | JungleFly (peso-lista 1), JungleBandit (peso-lista 9), Maggot (peso-lista 1) | scripts/scrPopEnemies/scrPopEnemies.gml:157…166 |
| area_hq | EliteGrunt (peso-lista 1), EliteShielder (peso-lista 1), EliteInspector (peso-lista 1), Grunt (peso-lista 2), Shielder (peso-lista 1), Inspector (peso-lista 1) | scripts/scrPopEnemies/scrPopEnemies.gml:174…182 |

## Objetos enemigos heredados (no-jefes)

| Objeto | Cadena de padres | Estado |
|---|---|---|
| Bandit | Bandit → enemy → hitme | pendiente: revisar Create/Step/Alarm/Collision/Other/Draw/Destroy y spawn |
| BigDogMissile | BigDogMissile → enemy → hitme | pendiente: revisar Create/Step/Alarm/Collision/Other/Draw/Destroy y spawn |
| BigMaggot | BigMaggot → enemy → hitme | pendiente: revisar Create/Step/Alarm/Collision/Other/Draw/Destroy y spawn |
| BoneFish | BoneFish → enemy → hitme | pendiente: revisar Create/Step/Alarm/Collision/Other/Draw/Destroy y spawn |
| BuffGator | BuffGator → enemy → hitme | pendiente: revisar Create/Step/Alarm/Collision/Other/Draw/Destroy y spawn |
| Crab | Crab → enemy → hitme | pendiente: revisar Create/Step/Alarm/Collision/Other/Draw/Destroy y spawn |
| CrownGuardian | CrownGuardian → enemy → hitme | pendiente: revisar Create/Step/Alarm/Collision/Other/Draw/Destroy y spawn |
| DogGuardian | DogGuardian → enemy → hitme | pendiente: revisar Create/Step/Alarm/Collision/Other/Draw/Destroy y spawn |
| Dummy | Dummy → enemy → hitme | pendiente: revisar Create/Step/Alarm/Collision/Other/Draw/Destroy y spawn |
| EliteGrunt | EliteGrunt → enemy → hitme | pendiente: revisar Create/Step/Alarm/Collision/Other/Draw/Destroy y spawn |
| EliteInspector | EliteInspector → enemy → hitme | pendiente: revisar Create/Step/Alarm/Collision/Other/Draw/Destroy y spawn |
| EliteShielder | EliteShielder → enemy → hitme | pendiente: revisar Create/Step/Alarm/Collision/Other/Draw/Destroy y spawn |
| ExploFreak | ExploFreak → enemy → hitme | pendiente: revisar Create/Step/Alarm/Collision/Other/Draw/Destroy y spawn |
| ExploGuardian | ExploGuardian → enemy → hitme | pendiente: revisar Create/Step/Alarm/Collision/Other/Draw/Destroy y spawn |
| Exploder | Exploder → enemy → hitme | pendiente: revisar Create/Step/Alarm/Collision/Other/Draw/Destroy y spawn |
| FastRat | FastRat → enemy → hitme | pendiente: revisar Create/Step/Alarm/Collision/Other/Draw/Destroy y spawn |
| FireBaller | FireBaller → enemy → hitme | pendiente: revisar Create/Step/Alarm/Collision/Other/Draw/Destroy y spawn |
| FiredMaggot | FiredMaggot → enemy → hitme | pendiente: revisar Create/Step/Alarm/Collision/Other/Draw/Destroy y spawn |
| Freak | Freak → enemy → hitme | pendiente: revisar Create/Step/Alarm/Collision/Other/Draw/Destroy y spawn |
| FrogEgg | FrogEgg → enemy → hitme | pendiente: revisar Create/Step/Alarm/Collision/Other/Draw/Destroy y spawn |
| Gator | Gator → enemy → hitme | pendiente: revisar Create/Step/Alarm/Collision/Other/Draw/Destroy y spawn |
| GoldScorpion | GoldScorpion → enemy → hitme | pendiente: revisar Create/Step/Alarm/Collision/Other/Draw/Destroy y spawn |
| GoldSnowTank | GoldSnowTank → enemy → hitme | pendiente: revisar Create/Step/Alarm/Collision/Other/Draw/Destroy y spawn |
| Grunt | Grunt → enemy → hitme | pendiente: revisar Create/Step/Alarm/Collision/Other/Draw/Destroy y spawn |
| Guardian | Guardian → enemy → hitme | pendiente: revisar Create/Step/Alarm/Collision/Other/Draw/Destroy y spawn |
| HostileHorror | HostileHorror → enemy → hitme | pendiente: revisar Create/Step/Alarm/Collision/Other/Draw/Destroy y spawn |
| Inspector | Inspector → enemy → hitme | pendiente: revisar Create/Step/Alarm/Collision/Other/Draw/Destroy y spawn |
| InvLaserCrystal | InvLaserCrystal → crystaltype → enemy → hitme | pendiente: revisar Create/Step/Alarm/Collision/Other/Draw/Destroy y spawn |
| InvSpider | InvSpider → enemy → hitme | pendiente: revisar Create/Step/Alarm/Collision/Other/Draw/Destroy y spawn |
| Jock | Jock → enemy → hitme | pendiente: revisar Create/Step/Alarm/Collision/Other/Draw/Destroy y spawn |
| JungleAssassin | JungleAssassin → MeleeBandit → enemy → hitme | pendiente: revisar Create/Step/Alarm/Collision/Other/Draw/Destroy y spawn |
| JungleBandit | JungleBandit → enemy → hitme | pendiente: revisar Create/Step/Alarm/Collision/Other/Draw/Destroy y spawn |
| JungleFly | JungleFly → enemy → hitme | pendiente: revisar Create/Step/Alarm/Collision/Other/Draw/Destroy y spawn |
| LaserCrystal | LaserCrystal → crystaltype → enemy → hitme | pendiente: revisar Create/Step/Alarm/Collision/Other/Draw/Destroy y spawn |
| LightningCrystal | LightningCrystal → crystaltype → enemy → hitme | pendiente: revisar Create/Step/Alarm/Collision/Other/Draw/Destroy y spawn |
| Maggot | Maggot → enemy → hitme | pendiente: revisar Create/Step/Alarm/Collision/Other/Draw/Destroy y spawn |
| MaggotSpawn | MaggotSpawn → enemy → hitme | pendiente: revisar Create/Step/Alarm/Collision/Other/Draw/Destroy y spawn |
| MeleeBandit | MeleeBandit → enemy → hitme | pendiente: revisar Create/Step/Alarm/Collision/Other/Draw/Destroy y spawn |
| Mimic | Mimic → enemy → hitme | pendiente: revisar Create/Step/Alarm/Collision/Other/Draw/Destroy y spawn |
| Molefish | Molefish → enemy → hitme | pendiente: revisar Create/Step/Alarm/Collision/Other/Draw/Destroy y spawn |
| Molesarge | Molesarge → enemy → hitme | pendiente: revisar Create/Step/Alarm/Collision/Other/Draw/Destroy y spawn |
| Necromancer | Necromancer → enemy → hitme | pendiente: revisar Create/Step/Alarm/Collision/Other/Draw/Destroy y spawn |
| PopoFreak | PopoFreak → enemy → hitme | pendiente: revisar Create/Step/Alarm/Collision/Other/Draw/Destroy y spawn |
| RadMaggot | RadMaggot → enemy → hitme | pendiente: revisar Create/Step/Alarm/Collision/Other/Draw/Destroy y spawn |
| Rat | Rat → enemy → hitme | pendiente: revisar Create/Step/Alarm/Collision/Other/Draw/Destroy y spawn |
| Ratking | Ratking → enemy → hitme | pendiente: revisar Create/Step/Alarm/Collision/Other/Draw/Destroy y spawn |
| RatkingRage | RatkingRage → Ratking → enemy → hitme | pendiente: revisar Create/Step/Alarm/Collision/Other/Draw/Destroy y spawn |
| Raven | Raven → enemy → hitme | pendiente: revisar Create/Step/Alarm/Collision/Other/Draw/Destroy y spawn |
| RhinoFreak | RhinoFreak → enemy → hitme | pendiente: revisar Create/Step/Alarm/Collision/Other/Draw/Destroy y spawn |
| Salamander | Salamander → enemy → hitme | pendiente: revisar Create/Step/Alarm/Collision/Other/Draw/Destroy y spawn |
| Scorpion | Scorpion → enemy → hitme | pendiente: revisar Create/Step/Alarm/Collision/Other/Draw/Destroy y spawn |
| ScrapBossMissile | ScrapBossMissile → enemy → hitme | pendiente: revisar Create/Step/Alarm/Collision/Other/Draw/Destroy y spawn |
| Shielder | Shielder → enemy → hitme | pendiente: revisar Create/Step/Alarm/Collision/Other/Draw/Destroy y spawn |
| Sniper | Sniper → enemy → hitme | pendiente: revisar Create/Step/Alarm/Collision/Other/Draw/Destroy y spawn |
| SnowBot | SnowBot → enemy → hitme | pendiente: revisar Create/Step/Alarm/Collision/Other/Draw/Destroy y spawn |
| SnowBotCar | SnowBotCar → SnowBot → enemy → hitme | pendiente: revisar Create/Step/Alarm/Collision/Other/Draw/Destroy y spawn |
| SnowTank | SnowTank → enemy → hitme | pendiente: revisar Create/Step/Alarm/Collision/Other/Draw/Destroy y spawn |
| Spider | Spider → enemy → hitme | pendiente: revisar Create/Step/Alarm/Collision/Other/Draw/Destroy y spawn |
| SuperFireBaller | SuperFireBaller → enemy → hitme | pendiente: revisar Create/Step/Alarm/Collision/Other/Draw/Destroy y spawn |
| SuperFrog | SuperFrog → enemy → hitme | pendiente: revisar Create/Step/Alarm/Collision/Other/Draw/Destroy y spawn |
| SuperMimic | SuperMimic → enemy → hitme | pendiente: revisar Create/Step/Alarm/Collision/Other/Draw/Destroy y spawn |
| Turret | Turret → enemy → hitme | pendiente: revisar Create/Step/Alarm/Collision/Other/Draw/Destroy y spawn |
| Turtle | Turtle → enemy → hitme | pendiente: revisar Create/Step/Alarm/Collision/Other/Draw/Destroy y spawn |
| TutorialTarget | TutorialTarget → enemy → hitme | pendiente: revisar Create/Step/Alarm/Collision/Other/Draw/Destroy y spawn |
| Van | Van → enemy → hitme | pendiente: revisar Create/Step/Alarm/Collision/Other/Draw/Destroy y spawn |
| WepMimic | WepMimic → enemy → hitme | pendiente: revisar Create/Step/Alarm/Collision/Other/Draw/Destroy y spawn |
| Wolf | Wolf → enemy → hitme | pendiente: revisar Create/Step/Alarm/Collision/Other/Draw/Destroy y spawn |
| crystaltype | crystaltype → enemy → hitme | pendiente: revisar Create/Step/Alarm/Collision/Other/Draw/Destroy y spawn |
| enemy | enemy → hitme | pendiente: revisar Create/Step/Alarm/Collision/Other/Draw/Destroy y spawn |

## Exclusión de jefes

Objetos que derivan de `bossenemy` y quedan fuera de este alcance (11): BanditBoss, FrogQueen, HyperCrystal, Last, LilHunter, Nothing, Nothing2, ScrapBoss, TechnoMancer, YVBoss, bossenemy.

## Límites del inventario

- La clasificación deriva de `parentObjectId`; una entidad que no herede de `enemy` pero se comporte como enemigo necesita inspección manual.
- Los nombres listados en `__spawn` no implican frecuencia por sala: arrays son alternativas/ponderaciones; las condiciones, repeticiones y subáreas deben leerse en contexto.
- Los hijos creados en Create/Alarm/Destroy (por ejemplo, variantes o enemigos invocados) requieren ampliar la tabla desde esos eventos.
- No se generan estadísticas de juego inventadas; cualquier dato que no pueda extraerse queda fuera y se documenta como TODO(source).

Generado por `tools/inventory_world_enemies.js`.
