// World radio for the car's globe page, from the Radio Browser community directory
// (https://api.radio-browser.info). Only streams the car can play are kept: plain
// http (the car has no TLS), MP3 or AAC, last check OK. Results are cached in
// Firestore so the car's globe costs Radio Browser one request per country per day.
import { promises as dns } from "node:dns";
import { getFirestore } from "firebase-admin/firestore";
import { HttpError, fetchCapped, sha256 } from "./guard";

const UA = { "User-Agent": "GMarketCar/2.0 (head-unit radio globe)" };
const db = () => getFirestore();
const clean = (s: unknown, n = 60) => String(s ?? "").replace(/[|\r\n\t]+/g, " ").replace(/[^\x20-\x7e]/g, "").replace(/\s+/g, " ").trim().slice(0, n);

// Servers come from the directory's own DNS record (its docs: never hard-code one).
let servers: { list: string[]; at: number } = { list: [], at: 0 };
async function rbServers(): Promise<string[]> {
  if (servers.list.length && Date.now() - servers.at < 3_600_000) return servers.list;
  let list: string[] = [];
  try { list = (await dns.resolveSrv("_api._tcp.radio-browser.info")).map((s) => s.name); } catch { /* fall through */ }
  if (!list.length) list = ["all.api.radio-browser.info"];
  list.sort(() => Math.random() - 0.5);
  servers = { list, at: Date.now() };
  return list;
}
async function rb(path: string, maxBytes = 8 * 1024 * 1024): Promise<any> {
  let last: unknown;
  for (const host of (await rbServers()).slice(0, 3)) {
    try {
      const r = await fetchCapped(`https://${host}${path}`, { timeoutMs: 30_000, maxBytes, init: { headers: UA } });
      if (r.status === 200) return JSON.parse(r.body.toString("utf8"));
      last = new Error(`radio-browser ${r.status}`);
    } catch (e) { last = e; }
  }
  console.error("radio-browser", String(last));
  throw new HttpError(503, "radio_unavailable", 300);
}

export type Station = { id: string; name: string; url: string; genre: string; cc: string; lat: number; lon: number; codec: string; kbps: number };
function playable(s: any): boolean {
  const url = String(s.url_resolved || s.url || "");
  const codec = String(s.codec || "").toUpperCase();
  return /^http:\/\/[\x21-\x7e]+$/.test(url) && url.length < 200 && (codec === "MP3" || codec === "AAC" || codec === "AAC+") &&
    Number(s.lastcheckok) === 1 && !!clean(s.name);
}
function station(s: any): Station {
  const lat = Number(s.geo_lat), lon = Number(s.geo_long), ok = Number.isFinite(lat) && Number.isFinite(lon) && (lat !== 0 || lon !== 0);
  return { id: String(s.stationuuid || "").replace(/[^0-9a-f-]/gi, "").slice(0, 36), name: clean(s.name), url: String(s.url_resolved || s.url),
    genre: clean(String(s.tags || "").split(",")[0], 24), cc: clean(s.countrycode, 2).toUpperCase(),
    lat: ok ? Math.round(lat * 100) / 100 : 999, lon: ok ? Math.round(lon * 100) / 100 : 999, codec: clean(s.codec, 8), kbps: Number(s.bitrate) || 0 };
}

// Countries with stations the car can play. 2.0.17: the count is of playable stations
// (plain http, MP3/AAC, last check OK) from the whole http list, not the directory's
// totals, which include https and other codecs: the 2.0.16 car showed countries with
// "N stations" that had none to play. lat/lon is the average of located playable
// stations, or 999 when none are located (the car uses the outline's centre). 1 day.
export type Country = { cc: string; name: string; count: number; lat: number; lon: number };
export async function radioCountries(): Promise<Country[]> {
  const ref = db().doc("cache/radio-countries-v2"), c = await ref.get();
  if (c.exists && Date.now() - (c.get("at") as number) < 86_400_000) return c.get("list") as Country[];
  const names: any[] = await rb("/json/countries");
  const all: any[] = await rb("/json/stations/search?hidebroken=true&is_https=false&limit=100000", 64 * 1024 * 1024);
  const agg = new Map<string, { n: number; located: number; lat: number; lon: number }>();
  for (const s of all) {
    if (!playable(s)) continue;
    const st = station(s); if (!/^[A-Z]{2}$/.test(st.cc)) continue;
    const a = agg.get(st.cc) || { n: 0, located: 0, lat: 0, lon: 0 }; a.n++;
    if (st.lat !== 999) { a.located++; a.lat += st.lat; a.lon += st.lon; }
    agg.set(st.cc, a);
  }
  const list: Country[] = names.map((n) => { const cc = String(n.iso_3166_1 || "").toUpperCase(), a = agg.get(cc);
      return { cc, name: clean(n.name, 40), count: a ? a.n : 0,
        lat: a && a.located ? Math.round(a.lat / a.located * 10) / 10 : 999, lon: a && a.located ? Math.round(a.lon / a.located * 10) / 10 : 999 }; })
    .filter((x) => /^[A-Z]{2}$/.test(x.cc) && x.count >= 1)
    .sort((x, y) => y.count - x.count).slice(0, 220);
  await ref.set({ list, at: Date.now() });
  return list;
}

// Up to 100 playable stations of one country, most listened first, with coordinates
// when the directory has them (the car draws those as dots). Cached 1 day per country.
// 2.0.17: the car asks for 10 at a time (offset/limit); older cars get the first 40.
export const STATIONS_MAX = 100;
export async function radioStations(cc: string): Promise<Station[]> {
  if (!/^[A-Z]{2}$/.test(cc)) throw new HttpError(400, "country");
  const ref = db().doc(`cache/radio2-${cc}`), c = await ref.get();
  if (c.exists && Date.now() - (c.get("at") as number) < 86_400_000) return c.get("list") as Station[];
  const raw: any[] = await rb(`/json/stations/search?countrycode=${cc}&hidebroken=true&is_https=false&order=clickcount&reverse=true&limit=400`);
  const seen = new Set<string>(), list: Station[] = [];
  for (const s of raw) { if (!playable(s)) continue; const st = station(s); const k = st.name.toLowerCase();
    if (seen.has(k)) continue; seen.add(k); list.push(st); if (list.length >= STATIONS_MAX) break; }
  await ref.set({ list, at: Date.now() });
  return list;
}

// Free-text search for the assistant ("jazz in France", "BBC"): name or tag, optional country.
export async function radioSearch(query: string, cc = ""): Promise<Station[]> {
  const q = clean(query, 40); if (!q && !cc) return [];
  const key = sha256(`${q.toLowerCase()}|${cc}`).slice(0, 24), ref = db().doc(`cache/radiosearch-${key}`), c = await ref.get();
  if (c.exists && Date.now() - (c.get("at") as number) < 86_400_000) return c.get("list") as Station[];
  const country = /^[A-Z]{2}$/.test(cc) ? `&countrycode=${cc}` : "";
  const by = async (field: string) => q ? (await rb(`/json/stations/search?${field}=${encodeURIComponent(q)}${country}&hidebroken=true&is_https=false&order=clickcount&reverse=true&limit=60`)) as any[] : [];
  const raw = [...(await by("name")), ...(await by("tag"))];
  if (!q) raw.push(...(await rb(`/json/stations/search?countrycode=${cc}&hidebroken=true&is_https=false&order=clickcount&reverse=true&limit=60`)));
  const seen = new Set<string>(), list: Station[] = [];
  for (const s of raw) { if (!playable(s)) continue; const st = station(s); if (seen.has(st.id)) continue; seen.add(st.id); list.push(st); if (list.length >= 8) break; }
  await ref.set({ list, at: Date.now() });
  return list;
}
export async function radioById(id: string): Promise<Station | null> {
  if (!/^[0-9a-f-]{36}$/i.test(id)) return null;
  const raw: any[] = await rb(`/json/stations/byuuid/${id}`);
  return raw.length && playable(raw[0]) ? station(raw[0]) : null;
}
export const stationLine = (s: Station) => `station=${s.name}|${s.url}|${s.genre}|${s.lat}|${s.lon}|${s.id}`;
