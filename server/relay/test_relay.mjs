// Host test of the relay logic with a stand-in for the Cloudflare runtime:  node server/relay/test_relay.mjs
import assert from "node:assert";
import { readFileSync, writeFileSync } from "node:fs";
import { tmpdir } from "node:os";
import { join } from "node:path";
import { pathToFileURL } from "node:url";

const src = readFileSync(new URL("./worker.js", import.meta.url), "utf8")
  .replace(/^import .*cloudflare:workers.*$/m, "class DurableObject { constructor(ctx, env) { this.ctx = ctx; this.env = env; } }");
const file = join(tmpdir(), "nt3ds_relay_under_test.mjs");
writeFileSync(file, src);
const mod = await import(pathToFileURL(file).href);

const storage = () => { const m = new Map(); return { async get(k) { return structuredClone(m.get(k)); }, async put(k, v) { m.set(k, structuredClone(v)); },
  async delete(k) { m.delete(k); }, async deleteAll() { m.clear(); }, async setAlarm() {} }; };
const sockets = [];
globalThis.WebSocketPair = class { constructor() { const make = () => { let a; return { readyState: 1, got: [], code: 0,
  send(d) { this.got.push(d); }, close(c) { this.code = c; this.readyState = 3; }, serializeAttachment(v) { a = structuredClone(v); }, deserializeAttachment() { return structuredClone(a); } }; };
  this[0] = make(); this[1] = make(); } };
globalThis.Response = class { constructor(body, init = {}) { this.body = body; this.status = init.status || 200; } };

const lobby = new mod.Lobby({ storage: storage() }, {});
const env = { LOBBY: { idFromName: (n) => n, get: () => lobby } };
const room = new mod.Room({ storage: storage(), getWebSockets: () => sockets, acceptWebSocket: (s) => sockets.push(s) }, env);
const join_ = async (role, key, name = "") => { const before = sockets.length;
  const r = await room.fetch({ url: `http://x/room/ABCDEF?role=${role}&key=${key}&name=${name}` });
  return { status: r.status, ws: sockets.length > before ? sockets[sockets.length - 1] : null }; };

assert.equal((await join_("guest", "g1")).status, 404);                 // nobody is hosting yet
const host = (await join_("host", "h1", "ana <b>")).ws;
assert.equal(await lobby.list(), "ABCDEF ANA B\n");                     // listed, name cleaned
assert.equal((await join_("host", "intruder")).status, 409);
const guest = (await join_("guest", "g1")).ws;
assert.deepEqual([host.got.at(-1), guest.got.at(-1)], ["peer", "peer"]);
assert.equal(await lobby.list(), "");                                    // a full room is not listed
assert.equal((await join_("guest", "g2")).status, 409);

const bytes = new Uint8Array(64).buffer;
await room.webSocketMessage(host, bytes);
assert.equal(guest.got.at(-1), bytes);
assert.notEqual(host.got.at(-1), bytes);

await room.webSocketClose(guest);                                       // the link drops
assert.equal(host.got.at(-1), "gone");
const back = (await join_("guest", "g1")).ws;                           // and comes back
assert.equal(host.got.at(-1), "peer");
const again = (await join_("guest", "g1")).ws;                          // a second reconnect replaces the first
assert.equal(back.readyState, 3);
const seen = host.got.length;
await room.webSocketClose(back);                                        // the replaced socket closing says nothing
assert.equal(host.got.length, seen);

await room.webSocketMessage(again, "bye");
assert.equal(host.got.at(-1), "left");

await room.webSocketMessage(host, new ArrayBuffer(257));
assert.equal(host.code, 1009);
const flood = (await join_("host", "h1")).ws;
for (let i = 0; i < 300; i++) await room.webSocketMessage(flood, bytes);
assert.equal(flood.code, 1008);

for (let i = 0; i < 30; i++) assert.equal(await lobby.allow("1.2.3.4"), true);
assert.equal(await lobby.allow("1.2.3.4"), false);
assert.equal((await mod.default.fetch({ url: "http://x/list", headers: new Map() }, env)).status, 200);
assert.equal((await mod.default.fetch({ url: "http://x/room/abc?role=host", headers: new Map() }, env)).status, 404);
assert.equal((await mod.default.fetch({ url: "http://x/room/ABCDEF?role=host", headers: new Map() }, env)).status, 426);
console.log("relay OK");
