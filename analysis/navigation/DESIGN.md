# G Market navigation: design (2026-11-22)

This design is based on three research passes:
- `gps/gps-findings.md`: where the car's position comes from.
- `haf/NOTES.md`: the factory Hyundai map format.
- `alternatives.md`: lighter map, routing and search options.

None of it has run in the car yet, except the GPS reader shipped in 2.0.20, which is also not car-tested yet.

## 1. Position (done in 2.0.20, needs a car check)

- **Who computes the position:** DrFish.exe runs the GPS chip on COM2 (ST-Ericsson GN library). It also fuses the gyro and speed pulses (dead reckoning).
- **What it publishes:** a 512-byte message (type 1001), 5 times a second, to the factory navigation on UDP 29000. A copy sits at the fixed address 0x000A4BF0 inside DrFish.
- **How G Market reads it** (`ui/gps-feed.c`): read-only with ReadProcessMemory, after checking five code words and requiring two identical consecutive reads.
- **What it shows and logs:** a line on the Information page, and `gps-feed.bin` in GMarketLogs (decode it with `gps/decode_hbm.py`).
- **Never touch:**
  - GPS1: — its GPS_Close stops the sensors until a reboot.
  - COM2.
  - UDP 29000 — binding it breaks the factory navigation.
- **Still to confirm in the car:** which field is latitude (0x44 vs 0x48), that the time is UTC, the fused position in tunnels, and that DrFish runs under G Market.

## 2. Map data: OpenStreetMap, converted on the PC into our own small files

The factory HAF set (2.75 GB, data from 2012) was decoded far enough to read DC streets. It is not encrypted, and HafAuthCE.dll only checks map-update codes. It is still not a good basis:

- **Incomplete copies:**
  - `NA_LE.hafp` (the parcel index) is missing from both copies. Without it, parcels can't be located except by walking every record.
  - 15 states are missing even from the better copy.
- **Old:** the data is from 2012.
- **Hard to read:** the road records have many optional fields, and the routing fields are not decoded.
- **Licensed:** it is Hyundai's data, licensed to this unit. Using it on this car is the owner's call, but it can't be shipped in G Market updates.

OpenStreetMap is current, complete and free, under ODbL. The app needs a visible "© OpenStreetMap contributors" credit.

**Our format, "AZMAP", one file per state, built on the PC:**

1. **Tiles:** a fixed grid; for example 1/32° × 1/48°, the same grid the factory uses.
   - Each tile holds roads by class, with delta-coded vertices and a name index, plus water and park polygons.
   - Tiles are zlib-compressed. zlib is already on the car, and G Market's FFmpeg build has it as well.
2. **Routing graph:** contraction hierarchies, built with RoutingKit (C++, BSD licence) on the PC.
   - The car only needs about 300 lines of C to query it, reading from flash with a small cache.
3. **Search index:** street names, cities, POIs, and house-number ranges from OSM plus TIGER.

**Estimated sizes** (to be measured with a DC build first):

| Area | Map | Plus routing and search |
|---|---|---|
| DC | about 2 MB | about 4 MB |
| California | 40–80 MB | 100–200 MB total |

The factory set is 2.75 GB for North America.

**RAM:** about 35 MB is free for us. Nothing loads a whole state into RAM; tiles and graph cells are read on demand.

## 3a. Decision (2026-11-22): no ESP32, everything on the head unit

**What the user asked for:**
- No ESP32 and no internet.
- The existing navigation idea, re-skinned in G Market style.
- Much smaller files.
- First state: Georgia.

**So, from day one:**
- Routing is fully offline: a contraction-hierarchy graph read from the stick or the internal drive.
- Search is fully offline: streets, cities and POIs.
- The cloud and Wi-Fi stage below is dropped.

**Reused from the factory system:**
- DrFish's position (2.0.20).
- K.K.'s voice path for turn prompts.
- The factory navigation's screen layout as the model for our page.

**Not re-skinning HMA2Navi.exe itself.** Its engine only reads the full 2.75 GB HAF set. That set needs the missing `NA_LE.hafp` index. It can't be trimmed to one state without rewriting the index format, which is known only from code.

The one-time map conversion happens on the PC, from the Geofabrik Georgia extract: `georgia-261121.osm.pbf`, 359 MB.

## 3. Routing and search: two stages (superseded by 3a: offline only)

- **Stage A (first): hybrid.**
  - The car sends origin, destination and a search text through the ESP32 Wi-Fi bridge.
  - Our Firebase function calls OpenRouteService for routes (free, 2,000 a day) and Nominatim or Geocodio for addresses.
  - It returns a compact route: about 3 KB of polyline plus about 0.5 KB of manoeuvres. An LA→SF route measured 3.5 KB.
  - The car only draws, follows and reroutes. When it goes off route, it asks for a new route.
  - With no internet: the map and position still work; routing waits.
- **Stage B (later): fully offline.** Add the CH graph and the search index to the state file. The route follower stays the same.

Mapbox can't be used: its terms ban vehicle apps on the standard licence. Google can't be used either: its results may not be shown on a non-Google map.

## 4. G Market screens (K.K. style, 800×480)

- **Map page:**
  - The map fills the page: our renderer draws road classes in G Market colours, with a heading-up or north-up arrow.
  - Large + and − buttons, and a "where am I" button.
  - A destination search bar opens the existing on-screen keyboard.
  - A recents list.
- **Guidance strip** along the top:
  - a big manoeuvre arrow, the distance to the next turn and the street name;
  - arrival time and remaining distance.
  - K.K. speaks the turns with the existing TTS and voice path.
- **Home tile:** the next turn and the ETA while guidance is running, like the music banner.
- **Settings:** the map state file (which state), the voice on or off, and the units.

## 5. Build order

1. **Car check of the 2.0.20 GPS line and log.** This settles the latitude/longitude order and the update rate.
2. **PC converter** (Python plus RoutingKit): OSM PBF → AZMAP. Build DC, measure the sizes, render PNG previews on the PC.
3. **Car renderer** (`ui/nav-map.c`): tile reader, drawing, pan and zoom. Test with an ARM harness, as for the globe page.
4. **Live position on the map:** follow mode, snapping to the nearest road.
5. **Firebase `/route` and `/geocode`:** compact binary replies, with rate limits. Plus the car route client.
6. **Route follower and guidance strip:** next manoeuvre, off-route detection, reroute, K.K. voice prompts.
7. **California build**, put on the stick or the internal drive.
8. **Stage B:** offline CH routing and offline search.

**Rough effort:** stage A is 3–6 weeks of focused work; stage B is another 4–8 weeks.

## 6. Progress log

**2026-11-22: Georgia drawing layer built** (`azmap/build_azmap.py`):
- Input: the Geofabrik `georgia-261121.osm.pbf` (359 MB, md5 checked). Build workspace: `D:\AzeraMapBuild` (venv, OSM extract, output).
- Result: `GA.azmap` is **30.9 MB**.
  - 1,389,557 roads, 127,643 water and park areas, 150,712 names.
  - Level 0 (highways): 22 tiles, 0.2 MB.
  - Level 1 (main roads): 994 tiles, 1.1 MB.
  - Level 2 (all roads): 35,348 tiles, 28.3 MB.
  - Build time: 195 s.
- Previews: `azmap/render_azmap.py` reads the file the way the car will. Its output is in `azmap/previews/` (downtown Atlanta, metro, state).
- Not done yet:
  - the routing graph;
  - the search index;
  - the car-side C renderer;
  - the G Market map page.

**2026-11-22: map v2, 3D chase view, road snapping, offline routing (G Market 2.0.22):**
- **Map v2** (`build_azmap.py`): `GA.azmap` is 101.6 MB. It adds land use, water, parks, woods, buildings, rail, rivers and streams.
  - Areas come from osmium area assembly and are clipped to every tile they touch.
  - Bug fixed: closed rings used to collapse during simplification, so v1 had no areas.
- **Routing graph** (`build_route.py`): `GA.azroute` is 76.0 MB, with 1.86 M junctions and 4.3 M directed links. It uses the same tiles as the map and includes the shapes.
- **Car** (`ui/nav-map.c`, `ui/nav-route.c`, `ui/inflate.c`):
  - richer palette, area drawing order, street labels;
  - snap to road, including the heading;
  - 3D chase camera with a low-poly Azera (42 faces, K.K. outlines);
  - A* routing with distance tiers: all roads within 8 km of either end, secondary and up within 25 km, primary and up beyond; heuristic weight 1.15;
  - Go/End buttons, a route line in 2D and 3D, a guidance strip (arrow, distance, "Turn left onto ..."), ETA, and a reroute after 3 off-route fixes (more than 60 m).
- **Tested on the PC** (`validate-nav-map.py`, the real code with software GDI):

  | Trip | Distance | Time | Junctions explored |
  |---|---|---|---|
  | Downtown Atlanta → Midtown | 2.2 mi | 4 min | 5.2 k |
  | Atlanta → Macon | 84.2 mi | 77 min | 17.7 k |
  | Atlanta → Savannah | 248.6 mi | 219 min | 57 k |

- **Car memory:** map about 8 MB (tile cache 5 MB, names 2.6 MB) plus routing about 8.6 MB.
- **Not done:** destination search by name (you can only pan the map and tap Go), voice turn prompts, and anything on real hardware. The car's draw and route times are unknown.
