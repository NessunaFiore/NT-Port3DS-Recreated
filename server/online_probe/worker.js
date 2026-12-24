// Disposable prototype for Hito 14, stage A. It only relays bytes; it never reads the game.
// /echo/CODE sends each message back to its sender (one console measures the round trip).
// /room/CODE forwards it to the other player (two at most).
import { DurableObject } from "cloudflare:workers";

const MAX_BYTES = 256;          // a lockstep packet is at most 128
const MAX_PER_SECOND = 90;      // 30 ticks a second, with room to spare
const MAX_PLAYERS = 2;
const LIFETIME_MS = 60 * 60 * 1000;

export class Room extends DurableObject {
  async fetch(request) {
    if (this.ctx.getWebSockets().length >= MAX_PLAYERS) return new Response("room full", { status: 409 });
    const echo = new URL(request.url).pathname.startsWith("/echo/");
    const [client, server] = Object.values(new WebSocketPair());
    this.ctx.acceptWebSocket(server);
    server.serializeAttachment({ echo, second: 0, count: 0 });
    if ((await this.ctx.storage.getAlarm()) === null) await this.ctx.storage.setAlarm(Date.now() + LIFETIME_MS);
    return new Response(null, { status: 101, webSocket: client });
  }

  async webSocketMessage(ws, message) {
    if (typeof message === "string" || message.byteLength > MAX_BYTES) return ws.close(1009, "too big");
    const a = ws.deserializeAttachment();
    const second = Math.floor(Date.now() / 1000);
    a.count = a.second === second ? a.count + 1 : 1;
    a.second = second;
    ws.serializeAttachment(a);
    if (a.count > MAX_PER_SECOND) return ws.close(1008, "too fast");
    if (a.echo) return ws.send(message);
    for (const peer of this.ctx.getWebSockets()) if (peer !== ws) peer.send(message);
  }

  async webSocketClose(ws) {
    try { ws.close(1000, "bye"); } catch (e) { /* already closed */ }
  }

  async alarm() {
    for (const ws of this.ctx.getWebSockets()) ws.close(1001, "expired");
  }
}

export default {
  async fetch(request, env) {
    const m = new URL(request.url).pathname.match(/^\/(echo|room)\/([A-Z0-9]{4,8})$/);
    if (!m) return new Response("nt3ds relay probe\n", { status: 404 });
    if ((request.headers.get("Upgrade") || "").toLowerCase() !== "websocket")
      return new Response("expected websocket\n", { status: 426 });
    return env.ROOM.get(env.ROOM.idFromName(m[1] + "/" + m[2])).fetch(request);
  },
};
