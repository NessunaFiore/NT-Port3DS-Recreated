# Muerte del jugador / GameOver: contraste con GML

Fuente revisada: `nt-recreated-public` (`rewrite`). Referencias con línea 1-based.

## Flujo de muerte

- `objects/Player/Other_4.gml:1-5,44-49` restaura visibilidad/sprite idle, limpia recargas y establece `GameCont.deathcause=HitId.None` al crear/revivir jugador.
- `objects/Player/Step_0.gml:288-328`: cuando `can_die` y no hay inmortalidad, práctica o revive cooperativo, reinicia racha y destruye Player. La lógica incluye transformación/revive para otros modos; quedan fuera de este build single-player.
- `objects/Player/Destroy_0.gml:18-30` detiene sonidos, reproduce sonido de muerte y deja caer armas; `:71-84` crea CorpseActive con sprite/máscara, movimiento y orientación del jugador; `:98-112` actualiza estadística de jugador/ejecución/desbloqueos/datos diarios.
- `objects/Player/Destroy_0.gml:101-111` llama `scrPlayerUpdateBestRunStats(true)` y realiza persistencia/desbloqueos/daily. El port no implementa savegame ni desbloqueos, y audio está fuera de alcance.

## GameOver y estadísticas

- `objects/GameOver/GameOver.yy` declara Create y Draw, sin padre objeto. `Create_0.gml:1-19` elige mensaje por área/loop/resultado; `:21-42` crea PauseButtons; `:44-55` inicializa animación/roadmap, quita MobileUI y borra el savegame del juego original.
- `objects/GameOver/Draw_0.gml:6-16` oscurece la vista y dibuja el roadmap a `death_pos`; `:18-43` dibuja outcome/killed-by/deathcause; `:47-64` avanza roadmap y animaciones/mensaje final. `scripts/scrDrawGameOver/scrDrawGameOver.gml:1-6` está vacío, por tanto el dibujo ocurre en el evento del objeto.
- `scripts/scrPlayerUpdateBestRunStats/scrPlayerUpdateBestRunStats.gml:1-34` guarda máximos de kills/área/subárea/loop por modo; `:36-56` actualiza kills/wins/deaths al terminar. Esos registros dependen de `UberCont`, opciones y almacenamiento que no pertenecen a la slice.
- Resultado fiel a las fuentes disponible en el runtime: animación de muerte Fish ya conectada desde datos GML y conteo de kills/deaths/área/subárea del run. El HUD inferior actual agrega `RESUMEN DE PARTIDA`/`RUN SUMMARY`, área/subárea, kills y muertes; A reinicia el nivel. El resumen y la leyenda A son UI propia de la build.
- Adaptación explícita: no se portan roadmap, causa de muerte, pausa/opciones de GameOver, guardado/desbloqueos ni datos diarios. No se inventa una causa; `TODO(source)` hasta generar el mapa de causas.
