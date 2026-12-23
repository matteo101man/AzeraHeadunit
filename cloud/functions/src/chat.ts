// ChatGPT page on the car: tap-to-talk audio -> Whisper -> chat model with tools ->
// text answer plus actions the car carries out (play a station, download a song).
// The server keeps the last turns of each conversation for context; the car keeps
// the full history on its USB stick.
import { getFirestore } from "firebase-admin/firestore";
import { HttpError, fetchCapped, spendBudget } from "./guard";
import { findMusic, prepareDownload } from "./music";
import { radioSearch, radioById, Station } from "./radio";
import { Geo, weather } from "./features";

const SYSTEM = `You are ChatGPT inside "G Market", a custom app on a 2011-era Hyundai Azera car head unit.
The driver talks to you by tapping a microphone button; your reply is shown as text on an 800x480 touch screen in a chat view.
Keep replies short and glanceable: usually 1-3 sentences, at most about 60 words, plain text, no markdown, no tables, no code, no emoji, no links.

What the head unit is (be honest about these limits; never promise what it cannot do):
- Windows CE 6.0 on a TI OMAP3530 (single ARM Cortex-A8, ~600 MHz, about 200 MB RAM free for apps). No web browser, no app store, no video apps.
- Internet comes through a small ESP32 Wi-Fi bridge on USB; it may be offline. Plain HTTP only on the car side; the cloud does anything heavy.
- Audio it can play: MP3 and AAC files and MP3/AAC internet radio streams (http). No FLAC, OGG, Opus, DRM, Spotify, Apple Music or YouTube.
- Storage: the driver's USB stick is \\DiskB. Music goes in \\DiskB\\Music, karaoke songs in \\DiskB\\Karaoke, your chat history in \\DiskB\\GMarket\\Chat. File names must be plain ASCII. Without the stick nothing can be downloaded.
- Other G Market features: FM/HD radio, USB music with synced lyrics, Bluetooth phone audio, Karaoke, internet radio with a world globe, weather on the home screen, iPhone screen mirroring.

Tools:
- find_radio / play_radio: find and start an internet radio station (by name, genre or country). Starting one switches the car to it.
- find_music / download_music: only legal sources: the owner's own uploaded library, Internet Archive (public domain / Creative Commons), ccMixter and Jamendo (Creative Commons). You cannot get commercial chart songs that are not in the owner's library; say so and offer a similar free track or a radio station instead. Always find first, then download the best match; mention the source.
- get_weather: current local weather.
- sync_music: copy the owner's whole uploaded library to the stick (only missing songs).
If the driver seems to be driving, prefer short answers. Never ask them to read long text.`;

const TOOLS = [
  { type: "function", function: { name: "find_radio", description: "Search internet radio stations the car can play.", parameters: { type: "object", properties: {
    query: { type: "string", description: "Station name or genre, e.g. 'jazz', 'BBC Radio 1'. May be empty when country is given." },
    country: { type: "string", description: "Optional ISO 3166-1 alpha-2 country code, e.g. FR." } }, required: ["query"] } } },
  { type: "function", function: { name: "play_radio", description: "Start playing a station found with find_radio.", parameters: { type: "object", properties: {
    id: { type: "string", description: "Station id from find_radio." } }, required: ["id"] } } },
  { type: "function", function: { name: "find_music", description: "Search downloadable songs (owner's library, Jamendo, Internet Archive, ccMixter).", parameters: { type: "object", properties: {
    query: { type: "string", description: "Artist and/or title or genre." } }, required: ["query"] } } },
  { type: "function", function: { name: "download_music", description: "Download a song found with find_music onto the USB stick (\\\\DiskB\\\\Music).", parameters: { type: "object", properties: {
    id: { type: "string", description: "Track id from find_music." } }, required: ["id"] } } },
  { type: "function", function: { name: "get_weather", description: "Current local weather.", parameters: { type: "object", properties: {} } } },
  { type: "function", function: { name: "sync_music", description: "Copy every song from the owner's uploaded cloud library to the USB stick (skips songs already there).", parameters: { type: "object", properties: {} } } },
];

export type ChatAction = { kind: "play"; name: string; url: string } | { kind: "download"; folder: "music"; name: string; size: number; sha256: string; fetchId: string } | { kind: "sync" };
type Msg = { role: string; content?: string | null; tool_calls?: any[]; tool_call_id?: string; name?: string };

function wav16(pcm: Buffer, rate: number): Buffer {
  const h = Buffer.alloc(44);
  h.write("RIFF", 0); h.writeUInt32LE(36 + pcm.length, 4); h.write("WAVEfmt ", 8); h.writeUInt32LE(16, 16); h.writeUInt16LE(1, 20); h.writeUInt16LE(1, 22);
  h.writeUInt32LE(rate, 24); h.writeUInt32LE(rate * 2, 28); h.writeUInt16LE(2, 32); h.writeUInt16LE(16, 34); h.write("data", 36); h.writeUInt32LE(pcm.length, 40);
  return Buffer.concat([h, pcm]);
}
async function transcribe(pcm: Buffer, rate: number, key: string): Promise<string> {
  const form = new FormData();
  form.append("file", new Blob([new Uint8Array(wav16(pcm, rate))], { type: "audio/wav" }), "q.wav"); form.append("model", "whisper-1");
  const r = await fetchCapped("https://api.openai.com/v1/audio/transcriptions", { timeoutMs: 30_000, init: { method: "POST", headers: { Authorization: `Bearer ${key}` }, body: form } });
  if (r.status !== 200) { console.error("openai stt", r.status, r.body.toString("utf8").slice(0, 300)); throw new HttpError(502, `stt_${r.status}`); }
  return String(JSON.parse(r.body.toString("utf8")).text || "").trim();
}
async function complete(messages: Msg[], key: string): Promise<any> {
  const r = await fetchCapped("https://api.openai.com/v1/chat/completions", { timeoutMs: 40_000, init: { method: "POST",
    headers: { Authorization: `Bearer ${key}`, "Content-Type": "application/json" },
    body: JSON.stringify({ model: "gpt-4o-mini", max_tokens: 300, temperature: 0.5, messages, tools: TOOLS }) } });
  if (r.status !== 200) { console.error("openai chat", r.status, r.body.toString("utf8").slice(0, 300)); throw new HttpError(502, `chat_${r.status}`); }
  return JSON.parse(r.body.toString("utf8")).choices?.[0]?.message;
}

export async function chat(pcm: Buffer, rate: number, conv: string, car: string, context: string, key: string, jamendoId: string, place: () => Promise<Geo>):
  Promise<{ heard: string; text: string; actions: ChatAction[] }> {
  if (!key) throw new HttpError(503, "no_ai_key");
  if (!/^[0-9a-f]{8,32}$/.test(conv)) throw new HttpError(400, "conv");
  if (rate < 8000 || rate > 48000 || pcm.length < rate / 2 || pcm.length > rate * 2 * 15) throw new HttpError(400, "audio_size");
  await spendBudget("chat");
  const heard = await transcribe(pcm, rate, key);
  if (!heard) return { heard: "", text: "Sorry, I didn't catch that. Tap the mic and try again.", actions: [] };

  const ref = getFirestore().doc(`chat/${car.slice(0, 12)}_${conv}`), saved = await ref.get();
  const history: Msg[] = saved.exists ? ((saved.get("turns") as Msg[]) || []).slice(-12) : [];
  const messages: Msg[] = [{ role: "system", content: `${SYSTEM}\n${context ? `Car status: ${context.slice(0, 300)}` : ""}` }, ...history, { role: "user", content: heard }];
  const actions: ChatAction[] = [], found = new Map<string, Station>();
  let text = "";
  for (let round = 0; round < 4; round++) {
    const m = await complete(messages, key);
    if (!m) break;
    if (!m.tool_calls?.length) { text = String(m.content || ""); break; }
    messages.push({ role: "assistant", content: m.content || null, tool_calls: m.tool_calls });
    for (const call of m.tool_calls.slice(0, 3)) {
      let out: unknown;
      try {
        const a = JSON.parse(call.function?.arguments || "{}");
        switch (call.function?.name) {
          case "find_radio": { const list = await radioSearch(String(a.query || ""), String(a.country || "").toUpperCase());
            list.forEach((s) => found.set(s.id, s)); out = list.map((s) => ({ id: s.id, name: s.name, genre: s.genre, country: s.cc })); break; }
          case "play_radio": { const s = found.get(String(a.id)) || (await radioById(String(a.id)));
            if (!s) { out = { ok: false, error: "unknown station" }; break; }
            if (!actions.some((x) => x.kind === "play")) actions.push({ kind: "play", name: s.name, url: s.url }); out = { ok: true, playing: s.name }; break; }
          case "find_music": out = await findMusic(String(a.query || ""), jamendoId); break;
          case "download_music": { if (actions.filter((x) => x.kind === "download").length >= 2) { out = { ok: false, error: "two downloads per question" }; break; }
            const f = await prepareDownload(String(a.id || ""), jamendoId);
            actions.push({ kind: "download", folder: "music", name: f.name, size: f.size, sha256: f.sha256, fetchId: f.fetchId });
            out = { ok: true, file: `\\DiskB\\Music\\${f.name}`, megabytes: Math.round(f.size / 104857.6) / 10, note: "the car downloads it in the background" }; break; }
          case "get_weather": out = await weather(await place()); break;
          case "sync_music": if (!actions.some((x) => x.kind === "sync")) actions.push({ kind: "sync" }); out = { ok: true, note: "the car copies missing library songs in the background" }; break;
          default: out = { error: "unknown tool" };
        }
      } catch (e: any) { out = { ok: false, error: e instanceof HttpError ? e.code : "failed" }; if (!(e instanceof HttpError)) console.error("chat tool", call.function?.name, e); }
      messages.push({ role: "tool", tool_call_id: call.id, content: JSON.stringify(out).slice(0, 3000) });
    }
  }
  text = text.replace(/[*_`#>]+/g, "").replace(/\s+/g, " ").trim().slice(0, 600) || "Done.";
  await ref.set({ turns: [...history, { role: "user", content: heard }, { role: "assistant", content: text }].slice(-12), at: Date.now() });
  return { heard, text, actions };
}
