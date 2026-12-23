# Offline navigation appearance

Navigation has its own sixth footer tab. Phone contains only contacts, calls,
phone files, CarPlay and mirroring. Maps and routes use local AZMAP/AZROUTE files;
position still comes from the vehicle GPS reader, independent of a phone.

The default clean daylight profile uses the factory HDR/HDB fonts, slim icons,
flat controls, narrow roads and subtle distance shading. The original Home-inspired
Comic Sans/aqua treatment remains available as the illustrated baseline in the
comparison tools. Night and cached aerial hybrid are additional trial profiles.
Map credits are in Settings > System information. Speed,
satellite count and the offline/GPS status heading are absent from navigation.

The Azera is a real, integer-projected 3D HG sedan mesh with black paint, swept
windows, mirrors, curved wheel openings, faceted alloy wheels, chrome trim and
wraparound lamps. `build-nav-car.py` reproducibly writes `ui/nav-car-mesh.h`.
It uses broad flat shading to match the K.K. character.

Street names follow projected road direction using native CE rotated text,
with standard abbreviated suffixes, light halos and collision checks. Font
orientations are cached. Labels avoid the car, guidance, controls and street card.

Mapped building footprints become depth-sorted walls and roofs. Concave roofs
are triangulated with ear clipping. **AZMAP v2 has no measured height data:**
buildings use an estimated 4.5 metres in the new profiles, or 9 metres in the
illustrated baseline. Woodland polygons get representative
faceted trees placed inside the actual mapped area. Trees are decorative samples,
not surveyed individual tree positions. Scenery is bounded to 2,048 faces, 180
buildings and 120 trees per frame. Very near or distant buildings are omitted.

Checks:

- `validate-nav-map.py --views-only`: actual Georgia map/route data, three 3D
  camera distances, 2D pan/zoom, routing, building presence and woodland trees.
- `validate-nav-ui.py`: production ARM dispatch for all six footer tabs and
  removal of the old Phone tile, with explicit CE boundary fixtures.
- `validate-touch-layout.py`: exhaustive production hit rectangles and gaps.
- `tests/nav-scenery-host.c`: concave roofs, both ring windings, forest containment,
  tree clipping and street abbreviation.
- `build.py --component app`: ARM Windows CE executable and original ROM imports.

Software GDI previews use glyphs from the factory HDR/HDB fonts for the new
profiles and host Comic Sans for the baseline, and approximate native CE
rasterization. Physical display appearance and on-device frame timing remain
unverified. The earlier complete decoder comparison covered all 39,664 map tiles;
the UI iteration does not rerun that unchanged decoder test.

The initial map viewport is Building 38300, 215 Avenue of the States, Fort Gordon
(33.409615, -82.133438). It does not create a GPS fix or change the routing start
once real GPS is available. A map that does not cover that location falls back
to its own centre. Address reference:
https://www.ihg.com/armyhotels/hotels/us/en/fortgordon/mfgrd/hoteldetail
Coordinate reference:
https://maps.roadtrippers.com/us/fort-gordon-ga/accommodation/candlewood-suites-building-38300

`draw-navigation-icons.py` creates eight matching aqua/cream illustrations,
packed in 32px and 40px premultiplied alpha formats. Native DIBs are cached and
released with the other UI graphics. The car now uses a rounded, articulated 805-face loft,
domed roof, crowned panels, curved bumpers, round wheel openings and 20-sided tyres.

`validate-nav-route-visual.py` exercises 42 displayed frames across four real
Georgia routes, including Building 38300 to Augusta. It checks start, mid-route,
turns and destination approaches in 2D and two 3D camera distances, plus an
independently projected right turn, camera-plane clipping and route-end clearing.
The active ribbon is drawn above scenery; road labels avoid its projected corridor.

## Road surfaces and destination marker

The vehicle contact shadow has been removed. Turn symbols use a continuous
shaft with a closed arrowhead, with separate slight, sharp and U-turn geometry.
The blue route is 3 px wide in 2D and capped at 5 px in modern 3D profiles
(7 px in the illustrated baseline).

The destination marker is a camera-facing pin projected from the requested
latitude/longitude, hovering 8 m above ground with a dotted ground connector.
Its screen position changes with the camera; offscreen/behind-camera points are
hidden. It is drawn over scenery and remains separate from the direction card.

`draw-road-textures.py` authors 64x64 asphalt and parking texture tiles. The CE
renderer samples them at fixed geographic points, with bounded GDI grain and
world-anchored lane paint. Roads use darker asphalt and curbs; mapped surface
parking uses lighter pavement and illustrative parking-stall lines. The surface
paint is a visual pattern rather than surveyed lane/parking-space geometry.

`analysis/navigation/azmap/add_surface_areas.py` preserves the original map and
writes `D:/AzeraMapBuild/out/surfaces/GA.azmap`, adding 30,485 parking polygon parts
from 28,801 mapped rings. Original road bytes remain unchanged in all 3,642
modified tiles. Pair this map with the existing `GA.azroute`. The original
`D:/AzeraMapBuild/out/GA.azmap` remains intact. The largest tile is 127,423 raw
bytes, within the CE decoder's 131,072-byte tile buffer.

The normal builder also supports parking area kind 9 for future rebuilds.
`tests/nav-surfaces-host.c` checks texture determinism, parking near-plane
clipping, lane/stall paint and drawing budgets. `tests/nav-appearance-host.c`
checks shadow removal, route widths, arrow continuity and destination projection.

## Layer comparison and recordings

`validate-nav-layers.py` renders four profiles at the same Fort Gordon route
position and at the same Midtown destination approach. It checks the active
route in all eight images, aerial coverage and vector fallback. `draw-map-layer-icons.py`
authors the slim day/night icons, The navigation-page footer retains the original GMarket Home, Sources, Phone, Settings and Vehicle artwork; the sixth tab uses the map icon.
The map header is removed, expanding its viewport from 368 to 424 pixels high. Other pages retain their existing appearance and all touch targets retain their size.

`validate-nav-route-visual.py --style baseline|daylight|night|hybrid` checks 42
real-route views per profile. `record-nav-drive.py --style daylight|night|hybrid`
records a complete simulated drive from Building 38300 to the Commissary,
including turns and natural arrival. The 12 fps recording is a desktop preview
of the production C renderer and does not establish head-unit frame timing.

The optional hybrid layer reads `fort-gordon-aerial.azr` from DiskB/Maps or
DiskA3/GMarket/Maps. `analysis/navigation/azmap/cache_aerial_trial.py` prepares
this 6.8 MB RGB565 cache from USGS/USDA NAIP imagery. Coverage is bounded around
Building 38300 (roughly -82.1423..-82.1290 longitude, 33.4048..33.4156 latitude).
Imagery is historical and its source date varies. The renderer makes no network
requests and falls back to daylight vector mapping outside coverage. The default
daylight profile does not allocate the imagery cache. These trials use a fixed
profile setting; a live profile selector has not been added to the head-unit UI.

## Animated Azera and destination names

`ui/nav-car-motion.c` drives four wheel meshes and two axle parts with integer
transforms. Wheel rotation follows GPS speed and elapsed time, front knuckles
steer with heading changes, and the front axle follows with a smaller angle.
The wider, shorter, taller cartoon silhouette has sprung body bounce and turn
lean while wheel hubs stay on the ground. Rolling stops and the body settles
when parked. These are visual gestures rather than a physical vehicle model.

`analysis/navigation/azmap/build_places.py` generates `places.azpoi` from the
same local Georgia OSM extract: 97,371 named places in 5,014,210 bytes. Place
names are UTF-16LE and resolved within 120 metres of the selected map point.
This is a nearest-place lookup, not an address geocoder; accuracy depends on
the source points and polygon centroids. Unnamed selections show their map
coordinates rather than a fabricated business name. The demonstration resolves
the actual source name, gFort Eisenhower Commissaryh. Put `places.azpoi` beside
the `.azmap` and `.azroute` files in DiskB/Maps or DiskA3/GMarket/Maps. A copy is
in the candidate Maps folder. Rerouting preserves the destination name.

`tests/nav-motion-host.c` checks wheel/axle articulation, spin direction, left
and right steering, bounce, parked settling, expanded viewport, place naming
and the unnamed-point fallback. The recorded drive includes animation telemetry.

## Fort Gordon favorites and additional street names

The Favorites button opens three permanent quick destinations: Candlewood Suites
(Building 38300), DFAC 13 and Fisher Hall, with the exact user-supplied addresses.
A tap starts offline routing from the current GPS position, changes to the chase
view and preserves that favorite's name on the destination pin during rerouting.
Without a fix, the list remains open with a waiting message.

The additional Census road-name reference enriches ten previously unnamed map
lines and 65 directed route edges. Use the paired files in
`D:/AzeraMapBuild/out/fort-gordon/`; the source map and route remain preserved.
Named service roads can now receive aligned road labels. Unnamed parking/service
lanes display gAccess roadh, without inventing a street name. Sources and matching
criteria are in `analysis/navigation/FORT-GORDON-MAP-SOURCES.md`.

Fisher Hall's nearest parking nodes are a six-node disconnected island. A second
nearby service segment has only an outgoing connection to the main network. The
endpoint selector now rejects small isolated service chains and requires a
two-way access chain or an ordinary road node, using a bounded 16-node probe
and 32 closest candidates. It chooses Rice Road about 164 metres from the
Fisher Hall facility point; the pin stays on the actual facility. This is an
approach to the mapped road network, not a claim of surveyed driveway coverage.
No road connections are fabricated.

`tests/nav-favorites-host.c` exercises the production touch path, no-GPS guard,
all six directed journeys, arrival, selected-name retention during rerouting
and modal closing. These changes pass the ARM build and route drawing checks;
physical head-unit timing remains unverified.

## On-screen imagery toggle and USB test package

The Satellite button in the lower-right map corner switches the cached imagery
on/off in both 2D and 3D without changing the active route or view. The cache now
covers -82.1620..-82.1280 longitude and 33.4030..33.4310 latitude, including all
three favorites, and uses 15,544,344 bytes in RGB565. Imagery is historical USDA /
USGS aerial photography, displayed as a satellite-style basemap. It uses no
network on the head unit. Outside the bounded cache the vector map remains.
The selection lasts for the current app session; it starts with vector mapping.

`tests/nav-layer-toggle-host.c` checks on/off transitions in both projections,
coverage at all three favorites, active-route preservation and vector fallback.
The USB is identified by serial 0169321297915182619 before staging. The existing
GMarketSetup installer is retained; its app and manifest are updated together,
with the enriched map pair, place index and aerial cache in the USB Maps folder.
All replaced files are backed up locally and all written bytes are read back and
SHA-256 verified. Run the existing Setup > Repair G Market on the car and retain
the USB for map data. Physical head-unit performance has not been verified.
