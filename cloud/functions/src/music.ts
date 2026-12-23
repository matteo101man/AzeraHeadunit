// Music the assistant may download for the car, only from sources that allow it:
//   lib  - the owner's own uploads (Storage music/, cloud/tools/push-music.py)
//   ia   - Internet Archive audio items that carry a licence URL (public domain / CC)
//   ccm  - ccMixter (Creative Commons remixes; download needs a ccmixter.org referer)
//   jam  - Jamendo (Creative Commons; only tracks with audiodownload_allowed), needs
//          the JAMENDO_CLIENT_ID secret (free from devportal.jamendo.com); skipped without it.
// No YouTube/Spotify/rip sources. A chosen track is copied once into Storage
// fetch/<id>.mp3 and the car downloads it from /fetch/file in ranges like updates.
import { getStorage } from "firebase-admin/storage";
import { HttpError, fetchCapped, sha256 } from "./guard";

const UA = { "User-Agent": "GMarketCar/2.0 (head-unit music assistant)" };
const MAX_TRACK = 40 * 1024 * 1024;
export type Track = { id: string; title: string; artist: string; source: string; license: string; seconds: number };
const clean = (s: unknown, n = 60) => String(s ?? "").replace(/[|\r\n\t]+/g, " ").replace(/\s+/g, " ").trim().slice(0, n);
const asciiName = (s: string) => s.normalize("NFKD").replace(/[^\x20-\x7e]/g, "").replace(/[\\/:*?"<>|]+/g, " ").replace(/\s+/g, " ").trim();

async function json(url: string, headers: Record<string, string> = {}): Promise<any> {
  const r = await fetchCapped(url, { timeoutMs: 12_000, maxBytes: 4 * 1024 * 1024, allowHttp: url.startsWith("http://"), init: { headers: { ...UA, ...headers } } });
  if (r.status !== 200) throw new Error(`${new URL(url).host} ${r.status}`);
  return JSON.parse(r.body.toString("utf8"));
}

async function searchLibrary(q: string): Promise<Track[]> {
  const words = q.toLowerCase().split(/\s+/).filter(Boolean);
  const [files] = await getStorage().bucket().getFiles({ prefix: "music/" });
  return files.map((f) => f.name.slice(6)).filter((n) => n && /\.mp3$/i.test(n) && words.every((w) => n.toLowerCase().includes(w))).slice(0, 4)
    .map((n) => { const base = n.replace(/\.mp3$/i, ""); const [artist, title] = base.includes(" - ") ? base.split(" - ", 2) : ["", base];
      return { id: `lib:${n}`, title: clean(title), artist: clean(artist), source: "your library", license: "yours", seconds: 0 }; });
}
async function searchArchive(q: string): Promise<Track[]> {
  const query = `(${q.replace(/[():"]/g, " ")}) AND mediatype:audio AND licenseurl:*`;
  const j = await json(`https://archive.org/advancedsearch.php?q=${encodeURIComponent(query)}&fl[]=identifier&fl[]=title&fl[]=creator&fl[]=licenseurl&rows=4&sort[]=downloads+desc&output=json`);
  return (j.response?.docs || []).map((d: any) => ({ id: `ia:${clean(d.identifier, 100)}`, title: clean(d.title), artist: clean(Array.isArray(d.creator) ? d.creator[0] : d.creator),
    source: "Internet Archive", license: clean(d.licenseurl, 80), seconds: 0 }));
}
async function searchCcMixter(q: string): Promise<Track[]> {
  const j = await json(`http://ccmixter.org/api/query?f=json&search=${encodeURIComponent(q)}&search_type=all&sort=rank&limit=4`);
  return (Array.isArray(j) ? j : []).map((u: any) => ({ id: `ccm:${Number(u.upload_id) || 0}`, title: clean(u.upload_name), artist: clean(u.user_real_name || u.user_name),
    source: "ccMixter", license: clean(u.license_name, 60), seconds: 0 })).filter((t: Track) => t.id !== "ccm:0");
}
async function searchJamendo(q: string, clientId: string): Promise<Track[]> {
  if (!clientId) return [];
  const j = await json(`https://api.jamendo.com/v3.0/tracks/?client_id=${encodeURIComponent(clientId)}&format=json&limit=4&search=${encodeURIComponent(q)}&audiodlformat=mp32&include=licenses&boost=popularity_total`);
  return (j.results || []).filter((t: any) => t.audiodownload_allowed && t.audiodownload).map((t: any) => ({ id: `jam:${Number(t.id) || 0}`, title: clean(t.name),
    artist: clean(t.artist_name), source: "Jamendo", license: clean(t.license_ccurl, 80), seconds: Number(t.duration) || 0 }));
}

export async function findMusic(query: string, jamendoId: string): Promise<Track[]> {
  const q = clean(query, 80); if (!q) return [];
  const parts = await Promise.allSettled([searchLibrary(q), searchJamendo(q, jamendoId), searchArchive(q), searchCcMixter(q)]);
  parts.forEach((p, i) => { if (p.status === "rejected") console.error("findMusic", ["lib", "jam", "ia", "ccm"][i], String(p.reason)); });
  return parts.flatMap((p) => (p.status === "fulfilled" ? p.value : [])).slice(0, 10);
}

// Resolve a track id to a source URL (plus headers) and a car file name.
async function resolve(id: string, jamendoId: string): Promise<{ url?: string; headers?: Record<string, string>; storage?: string; name: string }> {
  const [kind, rest] = [id.slice(0, id.indexOf(":")), id.slice(id.indexOf(":") + 1)];
  if (kind === "lib") { if (!/^[\x20-\x7e]{1,120}$/.test(rest) || /[\\/:*?"<>|]/.test(rest)) throw new HttpError(400, "id"); return { storage: `music/${rest}`, name: rest }; }
  if (kind === "jam") {
    if (!jamendoId) throw new HttpError(503, "jamendo_off");
    const j = await json(`https://api.jamendo.com/v3.0/tracks/?client_id=${encodeURIComponent(jamendoId)}&format=json&id=${Number(rest) || 0}&audiodlformat=mp32`);
    const t = j.results?.[0]; if (!t || !t.audiodownload_allowed || !t.audiodownload) throw new HttpError(404, "not_downloadable");
    return { url: t.audiodownload, name: `${clean(t.artist_name, 40)} - ${clean(t.name, 50)}.mp3` };
  }
  if (kind === "ia") {
    if (!/^[A-Za-z0-9._-]{1,100}$/.test(rest)) throw new HttpError(400, "id");
    const m = await json(`https://archive.org/metadata/${rest}`);
    if (!m.metadata?.licenseurl) throw new HttpError(404, "no_licence");
    const f = (m.files || []).filter((x: any) => /mp3$/i.test(String(x.name)) && Number(x.size || 0) > 0 && Number(x.size) < MAX_TRACK)
      .sort((a: any, b: any) => Number(/VBR/i.test(b.format)) - Number(/VBR/i.test(a.format)))[0];
    if (!f) throw new HttpError(404, "no_mp3");
    const title = clean(f.title || m.metadata.title, 50), artist = clean(Array.isArray(m.metadata.creator) ? m.metadata.creator[0] : m.metadata.creator, 40);
    return { url: `https://archive.org/download/${rest}/${encodeURIComponent(f.name).replace(/%2F/g, "/")}`, name: `${artist ? artist + " - " : ""}${title}.mp3` };
  }
  if (kind === "ccm") {
    const j = await json(`http://ccmixter.org/api/query?f=json&ids=${Number(rest) || 0}`);
    const u = Array.isArray(j) ? j[0] : null; const f = (u?.files || []).find((x: any) => /\.mp3$/i.test(String(x.download_url || x.file_name)));
    if (!f) throw new HttpError(404, "no_mp3");
    return { url: String(f.download_url), headers: { Referer: "http://ccmixter.org/" }, name: `${clean(u.user_real_name || u.user_name, 40)} - ${clean(u.upload_name, 50)}.mp3` };
  }
  throw new HttpError(400, "id");
}

// Copy the track into Storage (once) and describe it for the car's download job.
export type Fetched = { fetchId: string; name: string; size: number; sha256: string };
export async function prepareDownload(id: string, jamendoId: string): Promise<Fetched> {
  const r = await resolve(id, jamendoId);
  let name = asciiName(r.name).slice(0, 72); if (!/\.mp3$/i.test(name)) name = `${name.replace(/\.+$/, "")}.mp3`;
  if (name.length < 5) name = `Track ${sha256(id).slice(0, 6)}.mp3`;
  const fetchId = sha256(id).slice(0, 20), path = `fetch/${fetchId}.mp3`, file = getStorage().bucket().file(path);
  if (!(await file.exists())[0]) {
    let body: Buffer;
    if (r.storage) { const [b] = await getStorage().bucket().file(r.storage).download(); body = b; }
    else { const got = await fetchCapped(r.url!, { maxBytes: MAX_TRACK, timeoutMs: 70_000, allowHttp: true, init: { headers: { ...UA, ...(r.headers || {}) } } });
      if (got.status !== 200) throw new HttpError(502, `source_${got.status}`); body = got.body; }
    if (body.length < 10_000 || (body[0] !== 0x49 && !(body[0] === 0xff && (body[1] & 0xe0) === 0xe0))) throw new HttpError(502, "not_mp3");   // ID3 or MPEG sync
    await file.save(body, { resumable: false, metadata: { metadata: { sha256: sha256(body), name } } });
  }
  const [meta] = await file.getMetadata();
  return { fetchId, name, size: Number(meta.size), sha256: String(meta.metadata?.sha256 || "") };
}
