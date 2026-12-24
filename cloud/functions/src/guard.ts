// Checks and balances shared by every endpoint (see cloud/API.md "Limits").
import { createHash } from "node:crypto";
import { getFirestore, FieldValue } from "firebase-admin/firestore";

export class HttpError extends Error {
  constructor(public status: number, public code: string, public retryAfter = 0) { super(code); }
}

export const sha256 = (s: string | Buffer) => createHash("sha256").update(s).digest("hex");

// ---- car key ----
const carCache = new Map<string, { ok: boolean; at: number }>();
export async function authCar(key: string | undefined): Promise<string> {
  if (!key || !/^[0-9a-f]{64}$/i.test(key)) throw new HttpError(401, "no_key");
  const id = sha256(key.toLowerCase());
  const hit = carCache.get(id);
  if (hit && Date.now() - hit.at < 300_000) { if (!hit.ok) throw new HttpError(401, "bad_key"); return id; }
  const doc = await getFirestore().doc(`cars/${id}`).get();
  const ok = doc.exists && doc.get("enabled") === true;
  carCache.set(id, { ok, at: Date.now() });
  if (!ok) throw new HttpError(401, "bad_key");
  return id;
}

// ---- per-car rate limits: fixed windows, one Firestore counter per window ----
type Limit = { perMin?: number; perHour?: number; perDay?: number };
export const LIMITS: Record<string, Limit> = {
  ping: { perMin: 30 }, time: { perMin: 30 }, weather: { perHour: 10 }, lyrics: { perHour: 60 },
  art: { perHour: 60 }, radio: { perHour: 600 }, stream: { perHour: 60 }, update: { perDay: 400 },
  logs: { perDay: 20 }, music: { perHour: 300 }, fetch: { perHour: 300 },
  voice: { perMin: 6, perDay: 40 }, chat: { perMin: 6, perDay: 80 },
  cmd: { perMin: 60 }, remote: { perMin: 60 }, mcp: { perMin: 60 }, openapi: { perMin: 30 },
};
// update/music/fetch allow more because large files are fetched in <= 4 MB ranges.

export async function rateLimit(car: string, endpoint: string): Promise<void> {
  const lim = LIMITS[endpoint];
  if (!lim) throw new HttpError(404, "unknown");
  const now = Date.now();
  const windows: [string, number, number][] = [];
  if (lim.perMin) windows.push([`m${Math.floor(now / 60_000)}`, lim.perMin, 60]);
  if (lim.perHour) windows.push([`h${Math.floor(now / 3_600_000)}`, lim.perHour, 3600]);
  if (lim.perDay) windows.push([`d${Math.floor(now / 86_400_000)}`, lim.perDay, 86400]);
  const db = getFirestore();
  await db.runTransaction(async (tx) => {
    const refs = windows.map(([w]) => db.doc(`rate/${car.slice(0, 16)}_${endpoint}_${w}`));
    const snaps = await Promise.all(refs.map((r) => tx.get(r)));
    snaps.forEach((s, i) => {
      const n = (s.exists ? (s.get("n") as number) : 0);
      if (n >= windows[i][1]) throw new HttpError(429, "rate", windows[i][2]);
    });
    refs.forEach((r) => tx.set(r, { n: FieldValue.increment(1), expires: new Date(now + 2 * 86_400_000) }, { merge: true }));
  });
}

// ---- global daily OpenAI budget ----
export const BUDGET = { voice: 40, translate: 100, chat: 80 };
export async function spendBudget(kind: keyof typeof BUDGET): Promise<void> {
  const day = new Date().toISOString().slice(0, 10);
  const db = getFirestore(), ref = db.doc(`budget/${day}`);
  await db.runTransaction(async (tx) => {
    const s = await tx.get(ref);
    const n = s.exists ? ((s.get(kind) as number) || 0) : 0;
    if (n >= BUDGET[kind]) throw new HttpError(429, "budget", 3600);
    tx.set(ref, { [kind]: FieldValue.increment(1) }, { merge: true });
  });
}

// ---- bounded upstream fetch: timeout, size cap, https only (http allowed explicitly) ----
export async function fetchCapped(url: string, opts: { maxBytes?: number; timeoutMs?: number; init?: RequestInit; allowHttp?: boolean } = {}): Promise<{ status: number; body: Buffer; type: string }> {
  const u = new URL(url);
  if (u.protocol !== "https:" && !(opts.allowHttp && u.protocol === "http:")) throw new HttpError(400, "scheme");
  const res = await fetch(url, { ...opts.init, redirect: "follow", signal: AbortSignal.timeout(opts.timeoutMs ?? 10_000) });
  const final = new URL(res.url);
  if (final.protocol !== "https:" && !(opts.allowHttp && final.protocol === "http:")) throw new HttpError(502, "redirect_scheme");
  const max = opts.maxBytes ?? 3 * 1024 * 1024;
  const chunks: Buffer[] = []; let size = 0;
  if (res.body) for await (const c of res.body as unknown as AsyncIterable<Uint8Array>) {
    size += c.length; if (size > max) throw new HttpError(502, "too_large"); chunks.push(Buffer.from(c));
  }
  return { status: res.status, body: Buffer.concat(chunks), type: res.headers.get("content-type") || "" };
}

export const kv = (o: Record<string, string | number>) =>
  Object.entries(o).map(([k, v]) => `${k}=${String(v).replace(/[\r\n]+/g, " ")}`).join("\n") + "\n";
