# Valores emitidos de GML

Generado por "node nt3ds/tools/generate_chest_data.js".

- Conteo base de cofres: 1 (scripts/scrPopChests/scrPopChests.gml:3).
- AmmoChest -> Mimic: area >= Sewers || loops > 0; scripts/scrPopChests/scrPopChests.gml:151. Parsed denominator 11 is a source operand, not a full equivalent probability when dynamic global thresholds apply.
- WeaponChest -> WepMimic: random(100) < same_weapons_for - 4; crib exception uses random(3) < 3; scripts/scrPopChests/scrPopChests.gml:163. Parsed denominator 100 is a source operand, not a full equivalent probability when dynamic global thresholds apply.
- HealthChest -> SuperMimic: area >= Sewers || loops >= 1; scripts/scrPopChests/scrPopChests.gml:171. Parsed denominator 51 is a source operand, not a full equivalent probability when dynamic global thresholds apply.

Los globales de armas/curce/raza/GenCont no se reducen a constantes; runtime debe dejar esas ramas como adaptación documentada.
