# Polikos mapping review and navigation drive recording

Inspected the user-owned project at
`C:/Users/Matteo/Desktop/Icebreaker App/Polikos` on November 22, 2026.
Polikos was read only; its settings, credentials and services were not used.

## Useful code

- `lib/land-nav/routeSteering.ts`: closest-point projection onto road segments,
  remaining distance including the rejoin connector, and forward look-ahead.
  Adapted the segment projection and distance accounting into the CE app's
  `ui/nav-route.c`. Guidance now advances at the junction rather than halfway
  toward the next vertex. Added an explicit arrival state.
- `lib/geo/locationStabilizer.ts`: time-aware GPS filtering, stationary-jitter
  handling and heading smoothing. Useful for a later vehicle-specific filter;
  pedestrian tuning was not copied into the vehicle GPS reader.
- `components/land-nav/navMinimapShared.ts`: bounded camera altitude and a
  consistent zoom model across renderers. Useful for an eventual route overview.
- `public/terrain-viewer/render-budget.mjs` and `viewer.js`: view-frustum rejection,
  distance-dependent tree detail and spatial forest chunks. These are useful
  patterns for extending the current bounded CE scenery renderer.
- `public/terrain-viewer/physical-models.mjs`: procedural rounded components,
  grounded objects, tyres and tapered rods. Useful reference for future mesh work.
- `scripts/build-jftx-terrain.mjs`: offline elevation/imagery packaging and explicit
  data provenance. Real hills would require elevation data and a CE map-format
  extension; the current AZMAP still has flat ground and estimated building heights.

## Design inspiration

`components/map/MapShell.tsx`, `MapTopChrome.tsx` and `constants/homeTheme.ts`
provide consistent controls and separate the map from actions/readouts. Keep that
layout discipline with G Market's aqua illustrations, rounded controls and K.K.
styling. Polikos's monochrome tactical skin and detailed coordinate panels serve
a different task and were not substituted for the head-unit interface.

Polikos uses React Native/MapKit/Leaflet/WebGL; algorithms and asset-design patterns
can be adapted to the native CE C renderer. Its walking OSRM service is not part of
the vehicle's offline road router.

## Recorded example

`previews/2026-11-22/Building-38300-to-Commissary.mp4`

- 91.917 seconds, H.264, 800x536, 12 recorded frames/second, 1,103 frames.
- The actual 800x480 application viewport occupies the top of the video; a
  separate strip identifies this as a simulated GPS drive.
- Real offline AZMAP/AZROUTE data, a computed 603.7 m route, six guidance steps,
  continuous movement, heading/camera updates, remaining distance and arrival.
- Commissary destination: local OSM way 678021287, centroid approximately
  33.40982453, -82.13724694. The router chooses the corresponding reachable road node.
- The simulator executes the production map, route, car, scenery and guidance C.
  Host GDI/font rasterization and the footer adapter approximate native CE drawing.
- The 12 fps recording setting is not a measurement of physical head-unit speed.
  The recording is silent and does not simulate voice prompts.

`previews/2026-11-22/recording.json` retains source/data/video hashes and limitations.

## Verification

- Independent segment-progress fixtures: decreasing partial-leg distance, no early
  turn advancement, off-route rejoin distance and arrival.
- All 42 route-image regressions passed after the change.
- Production ARM tab dispatch and illustrated icon/cache checks passed.
- ARM Windows CE executable built with all imports verified against the original ROM.
- Encoded video fully decoded without errors; duration, size, codec and frame count
  checked with ffprobe. Final replay position reports arrival and zero metres left.
