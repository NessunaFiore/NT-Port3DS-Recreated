// NT 3DS ranking server (Cloudflare Worker + D1). Binding: env.DB.
// Mirrors the Android-port GML flow: a seed per day, a seed + fixed loadout per week,
// one submission per player per period, list sorted by kills (UberCont/Other_62.gml, scrSendDailyData.gml).
// The client is untrusted: every field is validated and bounded here.

const JSON_HEADERS = { "content-type": "application/json; charset=utf-8", "cache-control": "no-store" };
const json = (obj, status = 200) => new Response(JSON.stringify(obj), { status, headers: JSON_HEADERS });
const err = (status, code) => json({ ok: false, error: code }, status);

// ---- deterministic seeds (no cron needed: everything derives from the UTC date) ----
function fnv1a(str) {
  let h = 0x811c9dc5;
  for (let i = 0; i < str.length; i++) { h ^= str.charCodeAt(i); h = Math.imul(h, 0x01000193); }
  return h >>> 0;
}
function mulberry32(a) {
  return function () {
    a |= 0; a = (a + 0x6d2b79f5) | 0;
    let t = Math.imul(a ^ (a >>> 15), 1 | a);
    t = (t + Math.imul(t ^ (t >>> 7), 61 | t)) ^ t;
    return ((t ^ (t >>> 14)) >>> 0) / 4294967296;
  };
}
const pad = (n) => String(n).padStart(2, "0");
function dayId(d) { return `${d.getUTCFullYear()}-${pad(d.getUTCMonth() + 1)}-${pad(d.getUTCDate())}`; }
function isoWeek(d) { // ISO 8601 week (Monday start) in UTC
  const t = new Date(Date.UTC(d.getUTCFullYear(), d.getUTCMonth(), d.getUTCDate()));
  const dow = t.getUTCDay() || 7;
  t.setUTCDate(t.getUTCDate() + 4 - dow);
  const y = t.getUTCFullYear();
  const w = Math.ceil(((t - Date.UTC(y, 0, 1)) / 86400000 + 1) / 7);
  return { year: y, week: w, id: `${y}-W${pad(w)}` };
}
function periodInfo(kind, now = new Date()) {
  if (kind === "daily") {
    const id = dayId(now);
    const next = Date.UTC(now.getUTCFullYear(), now.getUTCMonth(), now.getUTCDate() + 1);
    return { id, seed: (fnv1a("nt3ds-daily:" + id) % 2147483646) + 1, nextIn: Math.floor((next - now) / 1000) };
  }
  const w = isoWeek(now);
  const dow = now.getUTCDay() || 7;
  const next = Date.UTC(now.getUTCFullYear(), now.getUTCMonth(), now.getUTCDate() + (8 - dow));
  return { id: w.id, week: w.week, seed: (fnv1a("nt3ds-weekly:" + w.id) % 2147483646) + 1, nextIn: Math.floor((next - now) / 1000) };
}
function previousPeriodId(kind) {
  const d = new Date(Date.now() - (kind === "daily" ? 86400000 : 7 * 86400000));
  return kind === "daily" ? dayId(d) : isoWeek(d).id;
}
// scrValidateWeeklyLoadout.gml: char Fish..Rogue (1..12), skin A/B, crown 1..13 (crwn_none = 1), weapon id from the GML ranges.
function weeklyLoadout(seed) {
  const r = mulberry32(seed);
  const irange = (a, b) => a + Math.floor(r() * (b - a + 1));
  const ranges = [[2, 36], [47, 55], [57, 97], [104, 125]];
  const wr = ranges[Math.floor(r() * ranges.length)];
  return { char: irange(1, 12), bskin: irange(0, 1), crown: irange(1, 13), wep: irange(wr[0], wr[1]) };
}

// ---- validation ----
const intIn = (v, lo, hi) => (Number.isInteger(v) && v >= lo && v <= hi ? v : null);
function cleanName(s) { // scrSendDailyData.gml cuts to 15; keep it plain ASCII so the 3DS font can draw it
  if (typeof s !== "string") return null;
  const t = s.toUpperCase().replace(/[^A-Z0-9 _\-]/g, "").trim().slice(0, 15);
  return t.length ? t : null;
}
const UID_RE = /^[0-9a-f]{16}$/;

async function handleSubmit(req, env) {
  let body;
  try { body = await req.json(); } catch { return err(400, "bad_json"); }
  const kind = body.kind;
  if (kind !== "daily" && kind !== "weekly") return err(400, "bad_kind");
  const info = periodInfo(kind);
  if (body.period !== info.id) return err(409, "period_closed"); // the run belongs to a finished period
  if (typeof body.uid !== "string" || !UID_RE.test(body.uid)) return err(400, "bad_uid");
  const name = cleanName(body.name);
  const race = intIn(body.race, 1, 12), skin = intIn(body.skin, 0, 1);
  const area = intIn(body.area, 0, 127), subarea = intIn(body.subarea, 0, 3), loops = intIn(body.loops, 0, 99); // secret areas are 100+
  const kills = intIn(body.kills, 0, 30000);
  if (!name || race === null || skin === null || area === null || subarea === null || loops === null || kills === null)
    return err(400, "bad_fields");
  // Plausibility (not proof): the weekly run must use the assigned character.
  if (kind === "weekly" && race !== weeklyLoadout(info.seed).char) return err(400, "wrong_loadout");
  const now = Math.floor(Date.now() / 1000);
  if (kind === "daily") { // one attempt per day
    const res = await env.DB.prepare(
      "INSERT INTO runs (kind,period,uid,name,race,skin,area,subarea,loops,kills,created) VALUES (?,?,?,?,?,?,?,?,?,?,?) ON CONFLICT(kind,period,uid) DO NOTHING")
      .bind(kind, info.id, body.uid, name, race, skin, area, subarea, loops, kills, now).run();
    if (!res.meta.changes) return err(409, "already_submitted");
  } else { // weekly: keep the best score
    await env.DB.prepare(
      "INSERT INTO runs (kind,period,uid,name,race,skin,area,subarea,loops,kills,created) VALUES (?,?,?,?,?,?,?,?,?,?,?) " +
      "ON CONFLICT(kind,period,uid) DO UPDATE SET name=excluded.name,race=excluded.race,skin=excluded.skin,area=excluded.area," +
      "subarea=excluded.subarea,loops=excluded.loops,kills=excluded.kills,created=excluded.created WHERE excluded.kills>runs.kills")
      .bind(kind, info.id, body.uid, name, race, skin, area, subarea, loops, kills, now).run();
  }
  return json({ ok: true });
}

async function handleBoard(url, env) {
  const kind = url.searchParams.get("kind");
  if (kind !== "daily" && kind !== "weekly") return err(400, "bad_kind");
  const period = url.searchParams.get("period") === "prev" ? previousPeriodId(kind) : periodInfo(kind).id;
  const offset = Math.min(Math.max(parseInt(url.searchParams.get("offset") || "0", 10) || 0, 0), 5000);
  const limit = Math.min(Math.max(parseInt(url.searchParams.get("limit") || "10", 10) || 10, 1), 20);
  const uid = url.searchParams.get("uid") || "";
  const rows = await env.DB.prepare(
    "SELECT name,race,skin,area,subarea,loops,kills FROM runs WHERE kind=? AND period=? ORDER BY kills DESC, created ASC LIMIT ? OFFSET ?")
    .bind(kind, period, limit, offset).all();
  const total = await env.DB.prepare("SELECT COUNT(*) AS n FROM runs WHERE kind=? AND period=?").bind(kind, period).first();
  let mine = null;
  if (UID_RE.test(uid)) {
    const m = await env.DB.prepare("SELECT kills,created FROM runs WHERE kind=? AND period=? AND uid=?").bind(kind, period, uid).first();
    if (m) {
      const above = await env.DB.prepare(
        "SELECT COUNT(*) AS n FROM runs WHERE kind=? AND period=? AND (kills>? OR (kills=? AND created<?))")
        .bind(kind, period, m.kills, m.kills, m.created).first();
      mine = { rank: above.n + 1, kills: m.kills };
    }
  }
  return json({ ok: true, period, total: total.n, offset, rows: rows.results, mine });
}

export default {
  async fetch(req, env) {
    const url = new URL(req.url);
    try {
      if (req.method === "GET" && url.pathname === "/v1/daily") {
        const p = periodInfo("daily");
        return json({ ok: true, period: p.id, seed: p.seed, next_in: p.nextIn });
      }
      if (req.method === "GET" && url.pathname === "/v1/weekly") {
        const p = periodInfo("weekly");
        return json({ ok: true, period: p.id, week: p.week, seed: p.seed, time_left: p.nextIn, ...weeklyLoadout(p.seed), startwep: weeklyLoadout(p.seed).wep, bstartwep: -1, startcursed: false });
      }
      if (req.method === "GET" && url.pathname === "/v1/board") return await handleBoard(url, env);
      if (req.method === "POST" && url.pathname === "/v1/submit") {
        if (Number(req.headers.get("content-length") || 0) > 1024) return err(413, "too_big");
        return await handleSubmit(req, env);
      }
      if (url.pathname === "/" || url.pathname === "/v1/ping") return json({ ok: true, service: "nt3ds-ranking" });
      return err(404, "not_found");
    } catch (e) {
      return err(500, "server_error");
    }
  },
};
