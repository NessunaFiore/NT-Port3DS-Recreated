# Población Desert — simulación del runtime (200 semillas por subárea)

Generado por `tests/test_population.c` al ejecutar `make test`.
C99 usa RNG propio; los branch rolls y la asignación por Floor son adaptaciones, no una secuencia RNG GameMaker. `scrPopulate.gml:183-199` fija el umbral 3 + difficulty/1.5 con dificultad base 0; una rama de `scrPopEnemies.gml:30-35` puede solicitar tres Bandits en un solo Floor.

| Desert subárea | enemigos mínimo | promedio | máximo | Bandit | Maggot | Scorpion | otros |
|---:|---:|---:|---:|---:|---:|---:|---:|
| 1-1 | 3 | 3 | 5 | 417 | 68 | 96 | 613 |
| 1-2 | 3 | 3 | 5 | 391 | 61 | 114 | 616 |
| 1-3 | 3 | 3 | 5 | 416 | 69 | 88 | 1311352 |
