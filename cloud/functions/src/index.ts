// G Market cloud API: one HTTPS function, contract in cloud/API.md.
import { onRequest } from "firebase-functions/v2/https";
import { defineSecret } from "firebase-functions/params";
import { initializeApp } from "firebase-admin/app";
import { getFirestore } from "firebase-admin/firestore";
import { getStorage } from "firebase-admin/storage";
import { HttpError, authCar, rateLimit, kv, sha256 } from "./guard";
import * as F from "./features";
import { STATIONS_MAX, radioCountries, radioStations, stationLine } from "./radio";
import { chat } from "./chat";
import {
  buildOpenApi,
  claimNextCommand,
  enqueueCommand,
  getCommand,
  handleMcpRequest,
  listCommands,
  submitCommandResult,
} from "./remote";

initializeApp();
const OPENAI = defineSecret("OPENAI_API_KEY");
const API_VERSION = "1";
const MAX_RANGE = 4 * 1024 * 1024;   // big files are fetched in <= 4 MB ranges (keeps every request short)
const ascii = (s: string) => /^[\x20-\x7e]{1,120}$/.test(s) && !/[\\/:*?"<>|]/.test(s);

type Req = { method: string; path: string; query: Record<string, any>; headers: Record<string, any>; rawBody?: Buffer; ip?: string };
type Res = { status(n: number): Res; set(k: string, v: string): Res; send(b: any): void };

function clientIp(req: Req): string {
  const f = String(req.headers["x-forwarded-for"] || "").split(",")[0].trim();
  return f || req.ip || "0.0.0.0";
}

// Serve a Storage object honouring "Range: bytes=a-b" (capped at MAX_RANGE per request).
async function sendObject(req: Req, res: Res, path: string) {
  const file = getStorage().bucket().file(path);
  const [exists] = await file.exists(); if (!exists) throw new HttpError(404, "missing");
  const [meta] = await file.getMetadata(); const size = Number(meta.size);
  const m = /bytes=(\d+)-(\d*)/.exec(String(req.headers.range || ""));
  const start = m ? Number(m[1]) : 0, wantEnd = m && m[2] ? Number(m[2]) : size - 1;
  if (start >= size) throw new HttpError(416, "range");
  const end = Math.min(wantEnd, start + MAX_RANGE - 1, size - 1);
  const [buf] = await file.download({ start, end });
  res.status(m || end < size - 1 ? 206 : 200).set("Content-Type", "application/octet-stream")
     .set("Content-Range", `bytes ${start}-${end}/${size}`).set("Accept-Ranges", "bytes").send(buf);
}

export const api = onRequest({ region: "us-central1", maxInstances: 2, concurrency: 20, timeoutSeconds: 90, memory: "512MiB", secrets: [OPENAI] },
  async (req: any, res: any) => {
  const r = req as Req;
  const route = r.path.replace(/^\/api/, "").replace(/\/+$/, "") || "/";
  const ep = route.split("/")[1] || "";
  try {
    const q = r.query;
    const bearer = String(r.headers["authorization"] || "").replace(/^Bearer\s+/i, "").trim();
    const keyHeader = String(r.headers["x-car-key"] || bearer || q.key || "");
    if (`${r.method} ${route}` === "GET /openapi.json") {
      const host = String(r.headers["x-forwarded-host"] || r.headers["host"] || "");
      const proto = String(r.headers["x-forwarded-proto"] || "https");
      return res.set("Content-Type", "application/json; charset=utf-8").send(buildOpenApi(`${proto}://${host}/api`));
    }
    const car = await authCar(keyHeader);
    await rateLimit(car, ep);
    switch (`${r.method} ${route}`) {
      case "GET /ping": return res.send(kv({ ok: 1, version: API_VERSION }));
      case "GET /time": { const g = await F.geo(clientIp(r));
        return res.send(kv({ utc: Math.floor(Date.now() / 1000), tz_offset_min: F.tzOffsetMinutes(g.tz), tz: g.tz })); }
      case "GET /weather": return res.send(kv(await F.weather(await F.geo(clientIp(r)))));
      case "GET /lyrics": {
        const lrc = await F.lyrics(String(q.artist || ""), String(q.title || ""), Number(q.duration || 0), OPENAI.value());
        if (!lrc) throw new HttpError(404, "no_lyrics");
        return res.set("Content-Type", "text/plain; charset=utf-8").send("﻿" + lrc); }
      case "GET /art": {
        const size = Number(q.size || 96), b = await F.art(String(q.artist || ""), String(q.title || ""), size);
        if (!b) throw new HttpError(404, "no_art");
        const s = Math.max(32, Math.min(160, size | 0));
        return res.set("Content-Type", "application/octet-stream").send(Buffer.concat([Buffer.from(`w=${s} h=${s}\n`), b])); }
      case "GET /radio": return res.send((await F.radio()).map(([n, u, g]) => `station=${n}|${u}|${g}`).join("\n") + "\n");
      case "GET /update/latest": {
        const d = await getFirestore().doc("meta/update").get(); if (!d.exists) throw new HttpError(404, "no_update");
        return res.send(kv({ version: d.get("version"), size: d.get("size"), sha256: d.get("sha256"), path: "update/file" })); }
      case "GET /update/file": {
        const d = await getFirestore().doc("meta/update").get(); if (!d.exists) throw new HttpError(404, "no_update");
        return sendObject(r, res, d.get("object")); }
      case "POST /logs": {
        const name = String(q.name || ""), body = r.rawBody || Buffer.alloc(0);
        if (!ascii(name)) throw new HttpError(400, "name");
        if (!body.length || body.length > 5 * 1024 * 1024) throw new HttpError(413, "size");
        const day = new Date().toISOString().slice(0, 10);
        await getStorage().bucket().file(`logs/${car.slice(0, 12)}/${day}/${Date.now()}-${name}`).save(body, { resumable: false });
        return res.send(kv({ ok: 1 })); }
      case "GET /music/manifest": {
        const [files] = await getStorage().bucket().getFiles({ prefix: "music/" });
        return res.send(files.filter((f) => ascii(f.name.slice(6)) && f.name.length > 6)
          .map((f) => `file=${f.name.slice(6)}|${f.metadata.size}|${f.metadata.metadata?.sha256 || ""}`).join("\n") + "\n"); }
      case "GET /music/file": { const name = String(q.name || ""); if (!ascii(name)) throw new HttpError(400, "name");
        return sendObject(r, res, `music/${name}`); }
      case "GET /radio/countries": return res.send((await radioCountries()).map((c) => `country=${c.cc}|${c.name}|${c.count}|${c.lat}|${c.lon}`).join("\n") + "\n");
      case "GET /radio/stations": {
        const all = await radioStations(String(q.country || "").toUpperCase());
        if (q.limit === undefined) return res.send(all.slice(0, 40).map(stationLine).join("\n") + "\n");   /* cars before 2.0.17 */
        const off = Math.max(0, Math.min(STATIONS_MAX, Number(q.offset) || 0)), lim = Math.max(1, Math.min(20, Number(q.limit) || 10));
        return res.send([`total=${all.length}`, `offset=${off}`, ...all.slice(off, off + lim).map(stationLine)].join("\n") + "\n"); }
      case "GET /fetch/file": { const id = String(q.id || ""); if (!/^[0-9a-f]{20}$/.test(id)) throw new HttpError(400, "id");
        return sendObject(r, res, `fetch/${id}.mp3`); }
      case "POST /chat": {
        const cfg = await getFirestore().doc("meta/config").get();
        const out = await chat(r.rawBody || Buffer.alloc(0), Number(q.rate || 16000), String(q.conv || ""), car, String(q.context || ""), OPENAI.value(),
          String(cfg.exists ? cfg.get("jamendo_client_id") || "" : ""), () => F.geo(clientIp(r)));
        await getFirestore().collection("chat-log").add({ car: car.slice(0, 12), at: Date.now(), heard: out.heard.slice(0, 300), answer: out.text.slice(0, 600), actions: out.actions.length });
        const one = (v: string) => v.replace(/[\r\n|]+/g, " ");
        const lines = [`heard=${one(out.heard)}`, `text=${one(out.text)}`,
          ...out.actions.map((x) => x.kind === "play" ? `play=${one(x.name)}|${x.url}` : x.kind === "sync" ? "sync=1" : `download=${x.folder}|${one(x.name)}|${x.size}|${x.sha256}|${x.fetchId}`)];
        return res.set("Content-Type", "text/plain; charset=utf-8").send(lines.join("\n") + "\n"); }
      case "POST /voice": {
        const ctx = `Local info: ${String(q.context || "").slice(0, 200)}`;
        const out = await F.voice(r.rawBody || Buffer.alloc(0), Number(q.rate || 16000), OPENAI.value(), ctx);
        await getFirestore().collection("voice-log").add({ car: car.slice(0, 12), at: Date.now(), heard: out.heard.slice(0, 300), answer: out.text });
        return res.set("Content-Type", "application/octet-stream").send(Buffer.concat([Buffer.from(`text=${out.text.replace(/[\r\n]+/g, " ")}\n`), out.pcm])); }
      case "GET /cmd/next": return res.set("Content-Type", "text/plain; charset=utf-8").send(await claimNextCommand(car));
      case "POST /cmd/result": return res.set("Content-Type", "text/plain; charset=utf-8").send(
        await submitCommandResult(car, String(q.id || ""), String(q.status || "ok"), r.rawBody || Buffer.alloc(0)));
      case "POST /mcp": {
        const body = r.rawBody?.length ? JSON.parse(r.rawBody.toString("utf-8")) : {};
        const out = await handleMcpRequest(car, body);
        return out.body ? res.status(out.status).set("Content-Type", "application/json; charset=utf-8").send(out.body) : res.status(out.status).send(""); }
      case "POST /remote/command": {
        const body = r.rawBody?.length ? JSON.parse(r.rawBody.toString("utf-8")) : {};
        const waitS = body.wait_s === undefined ? 25 : Number(body.wait_s);
        return res.set("Content-Type", "application/json; charset=utf-8").send(await enqueueCommand(car, body, waitS)); }
      case "GET /remote/command":
        return res.set("Content-Type", "application/json; charset=utf-8").send(await getCommand(car, String(q.id || "")));
      case "GET /remote/commands":
        return res.set("Content-Type", "application/json; charset=utf-8").send(await listCommands(car, Number(q.limit || 20)));
      default: throw new HttpError(404, "unknown");
    }
  } catch (e: any) {
    const he = e instanceof HttpError ? e : new HttpError(502, "upstream");
    if (!(e instanceof HttpError)) console.error(route, e);
    const body: Record<string, string | number> = { error: he.code };
    if (he.retryAfter) { body.retry_after = he.retryAfter; res.set("Retry-After", String(he.retryAfter)); }
    res.status(he.status).send(kv(body));
  }
});
