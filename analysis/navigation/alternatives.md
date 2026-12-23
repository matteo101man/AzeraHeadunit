# Navigation stack alternatives for the Azera head unit

Researched 2026-11-22. The aim is the smallest, fastest and simplest map display, address/POI search, routing and turn-by-turn stack we could build into our own plain-C WinCE 6 app.

Every number has a source link, or is marked **est.** with the method used. Nothing was downloaded or built for this note except one OSRM demo route, used to measure response sizes (see section 3).

## 0. Device budget (from our own logs)

From `analysis/car-logs/2026-11-21b/ram-report-*.txt` (G Market 2.0.6 to 2.0.16):

- **Physical RAM:** 202,232 KiB in total (about 197 MiB).
- **Free physical RAM:** 38,296 to 98,120 KiB. The load is 52 % just after boot and 82 % after about 13 minutes.
  - Plan on about **35 MiB** of working RAM in the worst case.
  - This was measured *with the factory `HMA2Navi.exe` running*. Replacing it would free more, but that has not been measured.
- **Virtual address space:** about 1 GB free in the G Market process. Memory-mapped map files are fine as long as the working set stays small.
- **Storage:** FAT32 allows at most 4 GiB per file. Every format below fits under that, but per-state files are safer.
- **CPU:** 600 MHz Cortex-A8 with VFP only. Prefer integer or fixed-point projection and rasterising.

Design consequence: any on-device router must work from flash with a small cache. It cannot load a state-sized graph into RAM.

## 1. Offline data formats: real sizes

Reference input: the Geofabrik `california-latest.osm.pbf` is **1.2 GB** and `district-of-columbia` is **20.1 MB**. The whole US is 11.4 GB ([Geofabrik US index](https://download.geofabrik.de/north-america/us.html)).

| Format | California | DC | Display | Names | Routing graph | Address search | CE / C fit |
|---|---|---|---|---|---|---|---|
| Factory HAF (2012) | part of 2.75 GB NA | – | yes | yes | yes | yes | proprietary; see section 4 |
| Navit binfile | **est. 0.5–0.8 GB**, full tags | est. 10–15 MB | yes | yes | yes, built at runtime from tiles | yes (town/street/house) | **WinCE CAB still built by CI** (C) |
| Mapsforge `.map` v5 | **855 MB** | **12 MB** | yes | yes | **no** | **no** | Java library only; spec is open |
| OsmAnd `.obf` | **1,565 MB** zipped, 12 parts | **25.5 MB** zipped | yes | yes | yes | yes | Java/C++ (Qt) core; protobuf |
| OpenMapTiles MBTiles (z0–14) | **1.1 GiB** | – | yes | yes | no | no | needs SQLite, protobuf and zlib |
| Protomaps PMTiles | planet z0–15 is ~120 GB; CA via `pmtiles extract` | – | yes | yes | no | no | protobuf and gzip, no SQLite |
| libosmscout | **est. 0.6–1 GB** | – | yes | yes | yes | yes | C++17; import needs ≥4 GB RAM on a PC |
| **Custom roads + graph** | **est. 100–200 MB** | **est. 2–4 MB** | roads | yes | yes, CH | street + TIGER ranges | ours, plain C |

Sources and notes for the table:

- **Mapsforge:** sizes are from [download.mapsforge.org v5/us](https://download.mapsforge.org/maps/v5/north-america/us/), dated September 2026. For comparison, Texas is 569 MB and Washington state is 281 MB.
  - The format is rendering-only and includes buildings, land use and other non-road layers.
- **OsmAnd:** sizes are from [download.osmand.net/list.php](https://download.osmand.net/list.php), dated 01.11.2026. California is split into 12 parts; Los Angeles alone is 341.8 MB and the San Francisco area is 280.7 MB.
  - OsmAnd's road-only maps are roughly 30 % of a full map. Their example is Japan: 700 MB full, 200 MB road-only ([OsmAnd maps docs](https://docs.osmand.net/docs/user/personal/maps-resources)).
- **Vector tiles:** the California MBTiles figure is MapTiler's listing ([MapTiler California](https://data.maptiler.com/downloads/dataset/osm/north-america/us/california)).
  - Protomaps says each extra zoom level roughly doubles the file size ([Protomaps downloads](https://docs.protomaps.com/basemaps/downloads)). A roads-only z6–z13 cut would be far smaller, but it would still have no routing or search.
- **Navit:**
  - The Navit docs give planet.bin as 9.6 GB in December 2012 ([Navit maps](https://navit.readthedocs.io/en/v0.5.6/maps.html)). The estimate assumes the binfile is about 0.4–0.6 times the PBF size; check it with `maptool --protobuf`.
  - The binfile is a ZIP archive of quad-tree tiles with 4-byte-aligned items ([binfile spec](https://navit.readthedocs.io/en/trunk/user/configuration/maps/binfile.html)).
- **libosmscout:** the tutorial's Nordrhein-Westfalen import produced **431.8 MiB** of mandatory files, including router.dat at 92.5 MiB and areas.dat at 189.5 MiB ([libosmscout importing](https://libosmscout.sourceforge.net/tutorials/importing/)). The California figure is scaled from that and is unverified.
- **Custom format, estimate method:**
  - The DIMACS "CAL" road graph (TIGER data, California plus Nevada) has 1,890,815 nodes and 4,657,742 arcs ([DIMACS 9](https://www.diag.uniroma1.it/challenge9/download.shtml)).
  - At about 8 B per node and about 10 B per arc, the base graph is about 60 MB. The CH upward graph with shortcuts comes to about 60–100 MB.
  - Road geometry is about 10–15 M shape points at 2–3 B each (delta varint), so 30–45 MB.
  - The street-name table and TIGER address ranges add about 15–40 MB.
  - Measure with a DC prototype before trusting this.

### Navit on WinCE today

- **The port is not dead.** The `build_wince` job in [navit-gps/navit `.github/workflows/build.yml`](https://github.com/navit-gps/navit/blob/trunk/.github/workflows/build.yml) still builds `navit.cab` with `arm-mingw32ce`, using the ghcr.io/enlyze CE build image. The script is [scripts/build_wince.sh](https://github.com/navit-gps/navit/blob/trunk/scripts/build_wince.sh).
  - The latest release is v0.5.8, dated 2026-11-21.
  - The docs list CE 4.2, 5.0 and 6.0 as supported ([Navit WinCE](https://navit.readthedocs.io/en/latest/user/platforms/maintained/wince.html)).
  - The current download page no longer lists a WinCE package ([download.navit-project.org](https://download.navit-project.org/)), so we would take the CI artifact or build it ourselves.
- **Known memory problem:** "devices with 64 MB RAM may crash when routing to distant destinations" ([Navit WinCE](https://navit.readthedocs.io/en/latest/user/platforms/maintained/wince.html)). Navit builds its route graph in RAM, so it would hit the same limit against our ~35–60 MiB free with a full California binfile.
- **No benchmark:** no published figures exist for a 600 MHz A8. Treat performance as unknown until tested in our CE emulator or the car.
- **Licence:** GPLv2 (parts LGPL). That is fine as a separate exe launched from G Market, but we cannot link it into closed code.
- **GPS input:** Navit needs a position feed such as a COM/NMEA source or a socket. Our GPS feed is still undecoded (`analysis/capabilities/gps-custom-navigation.md`).

## 2. Routing on a small CPU

- **Contraction hierarchies (CH)** are the right fit for this device.
  - Preprocessing runs on a PC. The query is a bidirectional upward Dijkstra that settles only hundreds of nodes, even on a continent-sized graph.
  - Sanders, Schultes and Vetter's *Mobile Route Planning* (ESA 2008) ran exact queries on a continental network from flash, on a **Nokia N800 at 400 MHz**:
    - cold query 56 ms;
    - full path 73 ms;
    - recomputation after a wrong exit 14 ms ([KIT](https://ae.iti.kit.edu/english/1550.php), [Springer](https://link.springer.com/doi/10.1007/978-3-540-87744-8_61)).
  - Our 600 MHz A8 with a state-sized graph should be well under 100 ms, with a block cache of only a few MB (**est.**).
  - The query code is about 300 lines of C, and porting it carries little risk.
- **A\* on a compact graph** is simpler to build but scales badly.
  - A long route such as LA to SF can settle hundreds of thousands of nodes. That means 10–30 MB of per-node state and tens of seconds of random flash I/O on this CPU (**est.**).
  - It only works if long-distance search is restricted to a highway-only layer. Old Navit and factory units use that two-level approach, but it gives no guaranteed shortest route.
- **Ports and preprocessors:**
  - [RoutingKit](https://github.com/RoutingKit/RoutingKit) is C++ under BSD-2. Use it **on the PC** to build the CH from OSM PBF, then write the CH arrays into our own file and query them in C on the car.
  - MoNav was a CH-based mobile router in C++/Qt that ran on the N900. Its last release was 0.3 in April 2011 and the project is effectively dead ([OSM wiki](https://wiki.openstreetmap.org/wiki/MoNav)).
  - Valhalla uses tiled data and has offline and mobile as design goals ([Valhalla](https://github.com/valhalla/valhalla)). It is large modern C++ with Boost and protobuf, so it is not realistic on CE.
  - OSRM is server-only.
- **RAM needed for a state graph:**
  - With CH from flash: about 2–8 MB of cache plus about 1 MB of query state.
  - With in-RAM A\*: 60–100 MB, which does **not** fit.

## 3. Hybrid: offline map on the car, routing and geocoding in the cloud

Flow: the car sends its start, heading and destination to a Firebase Function. The function calls a routing API and returns a binary route. The car follows the route against its own map and asks again when it leaves the route.

**Measured response sizes.** One OSRM demo call, LA to SF, 614.6 km, 30 steps:

| Payload | Bytes |
|---|---|
| OSRM JSON, `overview=full`, `steps=true` | 110,071 (36,718 gzip) |
| Overview polyline6 only (4,310 points) | 19,847 |
| Our binary: delta-varint at 1e-5°, full geometry | 11,096 |
| … simplified at 2 m (1,462 points) | 4,675 |
| … simplified at 5 m (840 points) | **2,995** |
| Maneuver block (30 × 8 B, plus 14 street names) | ~491 |

A long route therefore costs **about 3.5 KB**, which takes well under a second at tens of KB/s. The Function should:

1. strip the JSON;
2. simplify the geometry (Douglas-Peucker at about 5 m);
3. emit `{type, modifier, point_index, distance, name_idx}` records.

The measuring script is in the session scratchpad and is not kept in the repo.

| Service | Free tier | Terms that matter for us |
|---|---|---|
| OSRM demo / FOSSGIS | free | 1 req/s maximum, no heavy use, demo only, attribution required ([routing.openstreetmap.de](https://routing.openstreetmap.de/about.html), [OSRM policy](https://github.com/Project-OSRM/osrm-backend/wiki/API%20Usage%20Policy)). Fine for development, not for a product. |
| OpenRouteService | 2,000 directions/day, 40/min | Free; attribution required ([ORS plans](https://openrouteservice.org/plans/)). The geocode quota is not confirmed. |
| GraphHopper | 500 credits/day | **Non-commercial only**; at most 5 points per request ([pricing](https://www.graphhopper.com/pricing/)) |
| Stadia (Valhalla) | 200,000 credits/month (about 10k routes at 20 credits each) | **No commercial use on the free tier** ([pricing](https://stadiamaps.com/pricing/)) |
| Mapbox | 100k directions and 100k temporary geocodes/month | ToS: a vehicle-related app **must buy a separate licence** ([ToS](https://www.mapbox.com/legal/tos)). Not usable as-is. |
| Google Routes/Directions | 10k/month per Essentials SKU | Directions/Geocoding content must not be used with a non-Google map ([service terms](https://cloud.google.com/maps-platform/terms/maps-service-terms), [Routes policy](https://developers.google.com/maps/documentation/routes/policies)). Ruled out. |
| Nominatim (geocoding) | free | 1 req/s, **no autocomplete**, must cache, ODbL attribution ([policy](https://operations.osmfoundation.org/policies/nominatim/)) |
| Geocodio (US geocoding) | 2,500 lookups/day | Results may be stored long-term ([pricing](https://www.geocod.io/pricing/)) |
| Self-hosted OSRM or Valhalla on Cloud Run | compute cost only | No quota or terms issues; for California this is a server with a few GB of RAM. |

For a single personal car, ORS or GraphHopper for routing plus Nominatim or Geocodio for geocoding, called through our Firebase Function, are enough. Use ORS or self-hosted if the app is ever distributed commercially.

## 4. Licensing

- **OpenStreetMap (ODbL 1.0)** is free to use, including commercially.
  - Show "© OpenStreetMap contributors", or "Map data from OpenStreetMap", where users can see it without interacting, such as on a splash or about screen. It must say the data is under ODbL ([OSMF attribution guidelines](https://osmfoundation.org/wiki/Licence/Attribution_Guidelines)).
  - If we *distribute* our converted map files, those files are a derivative database and must also be offered under ODbL, or we must publish the means to recreate them (for example the conversion script). Our C code is not affected.
  - Routes and rendered pictures are "produced works" and only need attribution.
- **US Census TIGER/Line address ranges** come from a US government source and are generally treated as public domain. Data.gov entries are inconsistent (one lists CC0, others "otherRestrictions"), so check the Census terms once ([data.gov ADDRFEAT](https://catalog.data.gov/dataset/tiger-line-shapefile-2023-county-san-francisco-county-ca-address-range-feature)).
- **Hyundai HAF (2012)** is proprietary, copyrighted map data licensed for this head unit and the factory software only.
  - Converting it into our own format, or redistributing it (for example in G Market updates), is not permitted.
  - Getting around `HafAuthCE.dll` could also raise anti-circumvention (DMCA §1201) issues.
  - Reading it privately, only inside the same car, is a legal grey area at best.
  - The data is also 14 years old.
  - Plainly: **do not build on HAF data.** Use OSM. This is not legal advice.

## 5. Recommendation, ranked by simplicity

1. **Spike: Navit CE CAB as-is.** About 2–4 days.
   - Run the CI `navit.cab` in the CE emulator and then in the car, with a DC binfile and then a California road-only binfile made with a maptool filter.
   - This answers "does a full OSM nav run here at all?" quickly.
   - Expected blockers: GPS feed, RAM on long routes, a non-native UI, and GPL. Treat it as an experiment, not the product.

2. **Recommended product: hybrid, custom roads map plus cloud routing.** About 3–6 weeks.
   - **Data:** our own `.azmap` per state, made on the PC from the Geofabrik PBF with a Python/osmium converter (**est. 40–80 MB for California**, 1–2 MB for DC):
     - roads only (motorway down to residential), plus water and coastline outlines;
     - fixed-point quad-tiles with zoom-level generalisation;
     - delta-varint geometry and a street-name table.
   - **Car, in C:**
     - tile reader with an LRU cache of about 4 MB;
     - integer Mercator projection;
     - polyline rasteriser with labels (we already have font rendering);
     - GPS snap-to-route;
     - maneuver tracker, "off route → re-request", voice prompts from WAVs or our existing audio path.
   - **Cloud:** a Firebase Function that calls ORS or self-hosted OSRM, and Nominatim or Geocodio, and returns the binary route of about 3–5 KB.
   - This is the smallest and fastest option on the car, and it has no routing graph on the car.

3. **Full offline: add CH routing and address search on the car.** About 4–8 more weeks.
   - Add a CH file built on the PC with RoutingKit (**est. 60–100 MB for California**) and a C query of about 300 lines.
   - Add an offline street index from OSM names plus TIGER ranges, with house-number interpolation (**est. 15–40 MB**).
   - **California total: est. 100–200 MB**, against 855 MB for Mapsforge, 1.2 GB for PBF, 1.57 GB for OsmAnd and about 2.75 GB for the factory HAF set.
   - The cloud then becomes optional: traffic, POI search, and a fallback.

**Not recommended for CE:** OsmAnd, libosmscout, Mapsforge, MBTiles or PMTiles renderers, and Valhalla on-device. They are Java or C++17, depend on SQLite, protobuf or Boost, and their files are 5–10 times larger than needed, for no gain on an 800×480 screen.

**Minimal component list for option 2:**

1. PC converter that turns PBF into `.azmap`.
2. C tile reader and renderer.
3. GPS position source (still being decoded).
4. Route client and binary route decoder.
5. Route follower: snap, next maneuver, distance, reroute trigger.
6. Guidance UI and voice.
7. Firebase routing and geocoding Function.
8. OSM attribution screen.

Next concrete step: build the converter for **DC** (20.1 MB PBF) and measure the real `.azmap` and CH sizes. That replaces the estimates above with measurements before we commit to California.
