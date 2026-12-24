// Hito 14: the co-op relay. It pairs two players by a room code and passes their bytes on; it never reads
// the game. Text messages are control only: "peer" (the other one is there), "gone" (their link dropped, they
// may come back), "left" (they quit). "bye" from a client means it is quitting.
import { DurableObject } from "cloudflare:workers";

const MAX_BYTES = 256;            // a lockstep packet is at most 128
const MAX_PER_SECOND = 120;       // 30 a second, with room for the burst after a network stall
const ROOM_LIFE_MS = 2 * 60 * 60 * 1000;
const LIST_LIFE_MS = 10 * 60 * 1000;
const MAX_LISTED = 40;
const CREATES_PER_HOUR = 30;      // per origin, kept in memory only
const CODE = /^[A-HJ-NP-Z2-9]{6}$/;

export const cleanName = (s) => String(s || "").toUpperCase().replace(/[^A-Z0-9 _-]/g, "").trim().slice(0, 15) || "PLAYER";

export class Lobby extends DurableObject {
  constructor(ctx, env) {
    super(ctx, env);
    this.origins = new Map();
  }
  async allow(origin) {
    const hour = Math.floor(Date.now() / 3600000);
    if (this.hour !== hour) { this.hour = hour; this.origins.clear(); }
    const n = (this.origins.get(origin) || 0) + 1;
    this.origins.set(origin, n);
    return n <= CREATES_PER_HOUR;
  }
  async rooms() {
    const all = (await this.ctx.storage.get("rooms")) || {};
    const now = Date.now();
    for (const code of Object.keys(all)) if (all[code].until < now) delete all[code];
    return all;
  }
  async add(code, name) {
    const all = await this.rooms();
    if (Object.keys(all).length < MAX_LISTED) all[code] = { name: cleanName(name), until: Date.now() + LIST_LIFE_MS };
    await this.ctx.storage.put("rooms", all);
  }
  async remove(code) {
    const all = await this.rooms();
    delete all[code];
    await this.ctx.storage.put("rooms", all);
  }
  async list() {
    const all = await this.rooms();
    return Object.entries(all).sort((a, b) => b[1].until - a[1].until).map(([code, r]) => `${code} ${r.name}\n`).join("");
  }
}

export class Room extends DurableObject {
  lobby() { return this.env.LOBBY.get(this.env.LOBBY.idFromName("lobby")); }
  peers(ws) { return this.ctx.getWebSockets().filter((p) => p !== ws && p.readyState !== 3); }

  async fetch(request) {
    const url = new URL(request.url);
    const code = url.pathname.slice("/room/".length);
    const role = url.searchParams.get("role");
    const here = this.ctx.getWebSockets().filter((p) => p.readyState !== 3);
    const sameRole = here.filter((p) => p.deserializeAttachment().role === role);
    const paired = await this.ctx.storage.get("paired");
    if (role === "guest" && !paired && !here.some((p) => p.deserializeAttachment().role === "host"))
      return new Response("no such room", { status: 404 });
    // A player who comes back replaces their own dead socket; a stranger finds the room taken.
    const key = url.searchParams.get("key") || "";
    if (sameRole.length && sameRole.some((p) => p.deserializeAttachment().key !== key))
      return new Response("room full", { status: 409 });
    for (const old of sameRole) { old.serializeAttachment({ ...old.deserializeAttachment(), dead: true }); old.close(1000, "replaced"); }

    const [client, server] = Object.values(new WebSocketPair());
    this.ctx.acceptWebSocket(server);
    server.serializeAttachment({ role, key, code, second: 0, count: 0 });
    await this.ctx.storage.setAlarm(Date.now() + ROOM_LIFE_MS);
    const others = here.filter((p) => !sameRole.includes(p));
    if (others.length) {
      await this.ctx.storage.put("paired", true);
      await this.lobby().remove(code);
      server.send("peer");
      for (const p of others) p.send("peer");
    } else if (role === "host" && !paired) {
      await this.lobby().add(code, url.searchParams.get("name"));
    }
    return new Response(null, { status: 101, webSocket: client });
  }

  async webSocketMessage(ws, message) {
    const a = ws.deserializeAttachment();
    const second = Math.floor(Date.now() / 1000);
    a.count = a.second === second ? a.count + 1 : 1;
    a.second = second;
    ws.serializeAttachment(a);
    if (a.count > MAX_PER_SECOND) return ws.close(1008, "too fast");
    if (typeof message === "string") {
      if (message !== "bye") return;
      ws.serializeAttachment({ ...a, dead: true });
      for (const p of this.peers(ws)) p.send("left");
      await this.lobby().remove(a.code);
      await this.ctx.storage.delete("paired");
      return ws.close(1000, "bye");
    }
    if (message.byteLength > MAX_BYTES) return ws.close(1009, "too big");
    for (const p of this.peers(ws)) p.send(message);
  }

  async webSocketClose(ws) { await this.gone(ws); }
  async webSocketError(ws) { await this.gone(ws); }

  async gone(ws) {
    const a = ws.deserializeAttachment();
    try { ws.close(1000, "bye"); } catch (e) { /* already closed */ }
    if (a.dead) return;
    ws.serializeAttachment({ ...a, dead: true });
    for (const p of this.peers(ws)) p.send("gone");
    if (a.role === "host") await this.lobby().remove(a.code);
  }

  async alarm() {
    for (const ws of this.ctx.getWebSockets()) ws.close(1001, "expired");
    await this.ctx.storage.deleteAll();
  }
}

export default {
  async fetch(request, env) {
    const url = new URL(request.url);
    const lobby = env.LOBBY.get(env.LOBBY.idFromName("lobby"));
    if (url.pathname === "/list") return new Response(await lobby.list(), { headers: { "content-type": "text/plain" } });
    const code = url.pathname.startsWith("/room/") ? url.pathname.slice("/room/".length) : "";
    const role = url.searchParams.get("role");
    if (!CODE.test(code) || (role !== "host" && role !== "guest")) return new Response("nt3ds relay\n", { status: 404 });
    if ((request.headers.get("Upgrade") || "").toLowerCase() !== "websocket")
      return new Response("expected websocket\n", { status: 426 });
    if (role === "host" && !(await lobby.allow(request.headers.get("CF-Connecting-IP") || "?")))
      return new Response("too many rooms", { status: 429 });
    return env.ROOM.get(env.ROOM.idFromName(code)).fetch(request);
  },
};
