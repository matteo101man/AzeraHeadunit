// Endpoint implementations. Every result is cached where it can be, so repeats cost nothing.
import { getFirestore } from "firebase-admin/firestore";
import { HttpError, fetchCapped, sha256, spendBudget } from "./guard";
import sharp from "sharp";

const db = () => getFirestore();

// ---- geo-IP (1 day cache) ----
export type Geo = { lat: number; lon: number; city: string; tz: string };
export async function geo(ip: string): Promise<Geo> {
  const ref = db().doc(`geo/${sha256(ip).slice(0, 24)}`);
  const c = await ref.get();
  if (c.exists && Date.now() - (c.get("at") as number) < 86_400_000) return c.get("g") as Geo;
  const r = await fetchCapped(`https://ipwho.is/${encodeURIComponent(ip)}?fields=success,latitude,longitude,city,timezone`);
  const j = JSON.parse(r.body.toString("utf8"));
  if (!j.success) throw new HttpError(502, "geo");
  const g: Geo = { lat: j.latitude, lon: j.longitude, city: j.city || "", tz: j.timezone?.id || "UTC" };
  await ref.set({ g, at: Date.now() });
  return g;
}

export function tzOffsetMinutes(tz: string, at = new Date()): number {
  const parts = new Intl.DateTimeFormat("en-US", { timeZone: tz, hour12: false, year: "numeric", month: "2-digit", day: "2-digit", hour: "2-digit", minute: "2-digit", second: "2-digit" }).formatToParts(at);
  const v = (t: string) => Number(parts.find((p) => p.type === t)?.value);
  const local = Date.UTC(v("year"), v("month") - 1, v("day"), v("hour") % 24, v("minute"), v("second"));
  return Math.round((local - at.getTime()) / 60_000);
}

// ---- weather (15 min per area) ----
const WMO: Record<number, string> = { 0: "Clear", 1: "Mostly clear", 2: "Partly cloudy", 3: "Cloudy", 45: "Fog", 48: "Fog", 51: "Drizzle", 53: "Drizzle", 55: "Drizzle", 61: "Rain", 63: "Rain", 65: "Heavy rain", 66: "Freezing rain", 67: "Freezing rain", 71: "Snow", 73: "Snow", 75: "Heavy snow", 77: "Snow", 80: "Showers", 81: "Showers", 82: "Heavy showers", 85: "Snow showers", 86: "Snow showers", 95: "Thunderstorm", 96: "Thunderstorm", 99: "Thunderstorm" };
export async function weather(g: Geo) {
  const key = `${g.lat.toFixed(1)}_${g.lon.toFixed(1)}`, ref = db().doc(`weather/${key}`);
  const c = await ref.get();
  if (c.exists && Date.now() - (c.get("at") as number) < 900_000) return c.get("w");
  const u = `https://api.open-meteo.com/v1/forecast?latitude=${g.lat}&longitude=${g.lon}&current=temperature_2m,weather_code&daily=temperature_2m_max,temperature_2m_min,precipitation_probability_max&forecast_days=1&timezone=auto&temperature_unit=fahrenheit`;
  let j: any;
  try {
    const r = await fetchCapped(u, { timeoutMs: 20_000 });
    if (r.status !== 200) throw new Error(`open-meteo ${r.status}`);
    j = JSON.parse(r.body.toString("utf8"));
  } catch (e) {
    console.error("weather fetch", String(e));
    if (c.exists) return c.get("w");   // stale but useful beats nothing (the car shows its "updated" time)
    throw new HttpError(503, "weather_unavailable", 600);
  }
  const f = Math.round(j.current.temperature_2m), code = j.current.weather_code as number;
  const w = { city: g.city, temp_f: f, temp_c: Math.round((f - 32) * 5 / 9), code, text: WMO[code] || "Weather",
    hi_f: Math.round(j.daily.temperature_2m_max[0]), lo_f: Math.round(j.daily.temperature_2m_min[0]),
    rain_pct: j.daily.precipitation_probability_max?.[0] ?? 0, updated: Math.floor(Date.now() / 1000) };
  await ref.set({ w, at: Date.now() });
  return w;
}

// ---- lyrics (cached forever) ----
const VARIANT = /acoustic|live|demo|remix|instrumental|karaoke|unplugged|session/i;
const EN = new Set("the you i to and a me my it in is of that your on be all love we don't it's i'm can't know oh like no so just for what with not baby yeah when are this but go".split(" "));
function looksEnglish(lrc: string): boolean {
  const words = lrc.replace(/\[[^\]]*\]/g, " ").toLowerCase().match(/[a-z']+/g) || [];
  if (words.length < 20) return true;
  return words.filter((w) => EN.has(w)).length / words.length > 0.18;
}
export async function lyrics(artist: string, title: string, duration: number, openaiKey: string): Promise<string | null> {
  const id = sha256(`${artist.toLowerCase().trim()}|${title.toLowerCase().trim()}|${Math.round(duration / 5)}`).slice(0, 32);
  const ref = db().doc(`lyrics/${id}`), c = await ref.get();
  if (c.exists) return (c.get("lrc") as string) || null;
  const q = new URLSearchParams({ artist_name: artist, track_name: title });
  let list = JSON.parse((await fetchCapped(`https://lrclib.net/api/search?${q}`, { init: { headers: { "User-Agent": "gmarket-cloud/1.0" } } })).body.toString("utf8"));
  list = (list as any[]).filter((x) => x.syncedLyrics);
  if (!list.length) { await ref.set({ lrc: "", at: Date.now() }); return null; }
  list.sort((a: any, b: any) => (Number(VARIANT.test(`${a.trackName} ${a.albumName}`)) - Number(VARIANT.test(`${b.trackName} ${b.albumName}`))) ||
    (duration ? Math.abs((a.duration || 0) - duration) - Math.abs((b.duration || 0) - duration) : 0));
  const best = list[0];
  let lines: string[] = (best.syncedLyrics as string).split(/\r?\n/).filter((l) => /^\[\d+:\d+/.test(l));
  if (!looksEnglish(best.syncedLyrics) && openaiKey) {
    try {
      await spendBudget("translate");
      const texts = lines.map((l) => l.replace(/^(\[[^\]]*\])+/, "").trim());
      const r = await fetchCapped("https://api.openai.com/v1/chat/completions", { timeoutMs: 30_000, init: { method: "POST",
        headers: { Authorization: `Bearer ${openaiKey}`, "Content-Type": "application/json" },
        body: JSON.stringify({ model: "gpt-4o-mini", max_tokens: 2000, temperature: 0.2, response_format: { type: "json_object" },
          messages: [{ role: "system", content: "Translate each song lyric line to natural English. Reply as JSON {\"en\":[...]} with exactly one string per input line, same order. Empty input line -> empty string." },
                     { role: "user", content: JSON.stringify(texts) }] }) } });
      const en: string[] = JSON.parse(JSON.parse(r.body.toString("utf8")).choices[0].message.content).en;
      if (Array.isArray(en) && en.length === lines.length) lines = lines.map((l, i) => (texts[i] && en[i] ? `${l} {${String(en[i]).replace(/[{}]/g, "")}}` : l));
    } catch (e) { if (e instanceof HttpError && e.code === "budget") { /* untranslated is fine */ } }
  }
  const lrc = `[ar:${best.artistName}]\n[ti:${best.trackName}]\n[re:LRCLIB id ${best.id}]\n${lines.join("\n")}\n`;
  await ref.set({ lrc, at: Date.now() });
  return lrc;
}

// ---- album art -> RGB565 (cached 30 days) ----
export async function art(artist: string, title: string, size: number): Promise<Buffer | null> {
  size = Math.max(32, Math.min(160, size | 0));
  const id = sha256(`${artist.toLowerCase()}|${title.toLowerCase()}|${size}`).slice(0, 32);
  const ref = db().doc(`art/${id}`), c = await ref.get();
  if (c.exists && Date.now() - (c.get("at") as number) < 30 * 86_400_000) { const b = c.get("b"); return b ? Buffer.from(b as Uint8Array) : null; }
  const q = new URLSearchParams({ term: `${artist} ${title}`, entity: "song", limit: "1" });
  const j = JSON.parse((await fetchCapped(`https://itunes.apple.com/search?${q}`)).body.toString("utf8"));
  const url: string | undefined = j.results?.[0]?.artworkUrl100?.replace("100x100", "300x300");
  if (!url) { await ref.set({ b: null, at: Date.now() }); return null; }
  const img = (await fetchCapped(url)).body;
  const raw = await sharp(img).resize(size, size, { fit: "cover" }).removeAlpha().raw().toBuffer();
  const out = Buffer.alloc(size * size * 2);
  for (let i = 0, o = 0; i < raw.length; i += 3, o += 2) out.writeUInt16LE(((raw[i] >> 3) << 11) | ((raw[i + 1] >> 2) << 5) | (raw[i + 2] >> 3), o);
  await ref.set({ b: out, at: Date.now() });   // 96x96 = 18 KB, fits a Firestore doc
  return out;
}

// ---- radio stations (Firestore "radio", seeded once) ----
const SEED = [
  ["SomaFM Groove Salad", "http://ice1.somafm.com/groovesalad-128-mp3", "Chill"],
  ["SomaFM Indie Pop Rocks", "http://ice1.somafm.com/indiepop-128-mp3", "Indie"],
  ["SomaFM Lush", "http://ice1.somafm.com/lush-128-mp3", "Vocal chill"],
  ["Radio Paradise", "http://stream.radioparadise.com/mp3-128", "Eclectic"],
];
export async function radio(): Promise<string[][]> {
  const col = db().collection("radio"); let s = await col.orderBy("order").get();
  if (s.empty) { await Promise.all(SEED.map(([name, url, genre], i) => col.doc(`s${i}`).set({ name, url, genre, order: i }))); s = await col.orderBy("order").get(); }
  return s.docs.map((d) => [d.get("name"), d.get("url"), d.get("genre") || ""]).filter(([, url]) => /^http:\/\//.test(url));
}

// ---- voice: Whisper -> gpt-4o-mini -> TTS (22050 Hz mono PCM) ----
function wav16(pcm: Buffer, rate: number): Buffer {
  const h = Buffer.alloc(44);
  h.write("RIFF", 0); h.writeUInt32LE(36 + pcm.length, 4); h.write("WAVEfmt ", 8); h.writeUInt32LE(16, 16); h.writeUInt16LE(1, 20); h.writeUInt16LE(1, 22);
  h.writeUInt32LE(rate, 24); h.writeUInt32LE(rate * 2, 28); h.writeUInt16LE(2, 32); h.writeUInt16LE(16, 34); h.write("data", 36); h.writeUInt32LE(pcm.length, 40);
  return Buffer.concat([h, pcm]);
}
function resample(pcm: Buffer, from: number, to: number): Buffer {
  const n = Math.floor(pcm.length / 2), m = Math.floor(n * to / from), out = Buffer.alloc(m * 2);
  for (let i = 0; i < m; i++) { const p = i * from / to, a = Math.floor(p), f = p - a;
    const s0 = pcm.readInt16LE(Math.min(a, n - 1) * 2), s1 = pcm.readInt16LE(Math.min(a + 1, n - 1) * 2);
    out.writeInt16LE(Math.round(s0 + (s1 - s0) * f), i * 2); }
  return out;
}
export async function voice(pcm: Buffer, rate: number, key: string, context: string): Promise<{ text: string; heard: string; pcm: Buffer }> {
  if (!key) throw new HttpError(503, "no_ai_key");
  if (rate < 8000 || rate > 48000 || pcm.length < rate / 2 || pcm.length > rate * 2 * 8) throw new HttpError(400, "audio_size");
  await spendBudget("voice");
  const auth = { Authorization: `Bearer ${key}` };
  const form = new FormData();
  form.append("file", new Blob([new Uint8Array(wav16(pcm, rate))], { type: "audio/wav" }), "q.wav"); form.append("model", "whisper-1");
  const sttRes = await fetchCapped("https://api.openai.com/v1/audio/transcriptions", { timeoutMs: 30_000, init: { method: "POST", headers: auth, body: form } });
  if (sttRes.status !== 200) { console.error("openai stt", sttRes.status, sttRes.body.toString("utf8").slice(0, 300)); throw new HttpError(502, `stt_${sttRes.status}`); }
  const stt = JSON.parse(sttRes.body.toString("utf8"));
  const heard = String(stt.text || "").trim();
  if (!heard) return { text: "Sorry, I didn't catch that.", heard, pcm: Buffer.alloc(0) };
  const chatRes = (await fetchCapped("https://api.openai.com/v1/chat/completions", { timeoutMs: 30_000, init: { method: "POST", headers: { ...auth, "Content-Type": "application/json" },
    body: JSON.stringify({ model: "gpt-4o-mini", max_tokens: 80, temperature: 0.6, messages: [
      { role: "system", content: `You are K.K., a friendly music-loving assistant built into a car's dashboard. Your answer is shown as a short on-screen message the driver glances at: at most 25 words (about 150 characters), plain sentences, no lists, no markdown, no links, no emoji. ${context}` },
      { role: "user", content: heard }] }) } }));
  if (chatRes.status !== 200) { console.error("openai chat", chatRes.status, chatRes.body.toString("utf8").slice(0, 300)); throw new HttpError(502, `chat_${chatRes.status}`); }
  const chat = JSON.parse(chatRes.body.toString("utf8"));
  const text = String(chat.choices?.[0]?.message?.content || "Sorry, I couldn't answer that.").replace(/\s+/g, " ").trim().slice(0, 158);
  return { text, heard, pcm: Buffer.alloc(0) };   // text answers only: shown as a toast on the car (no TTS)
}
