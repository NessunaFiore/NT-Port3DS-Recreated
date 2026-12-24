# Servidor del ranking (Cloudflare Worker + D1)

Sin claves ni secretos: no hay ningún token en estos archivos. El Worker usa solo el binding `DB` de D1.

1. Cloudflare → Storage & databases → D1 → tu base → Console: pega `schema.sql` y ejecútalo (sin comentarios `--`: la consola junta todo en una línea; si falla, pega cada sentencia por separado).
2. Workers & Pages → tu Worker → Edit code: reemplaza todo con `worker.js` y pulsa Deploy.
3. Settings → Bindings: variable `DB` → tu base D1.

Rutas (todas JSON):
- `GET  /v1/daily`  → `{seed, period, next_in}`
- `GET  /v1/weekly` → `{seed, period, week, time_left, char, bskin, crown, wep}`
- `GET  /v1/board?kind=daily|weekly&period=cur|prev&offset=0&limit=10&uid=<16 hex>` → lista por kills y tu puesto
- `POST /v1/submit` → `{kind, period, uid, name, race, skin, area, subarea, loops, kills}`
