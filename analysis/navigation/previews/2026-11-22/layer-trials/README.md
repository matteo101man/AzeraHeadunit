# Navigation layer trials

Left to right in layer-comparison.png: preserved illustrated baseline, clean daylight (default), night, and cached aerial hybrid. Both rows use matched route/camera positions; the second row demonstrates vector fallback outside the aerial cache.

The three videos each show a complete simulated drive from Building 38300 to the Commissary, using the actual offline route and production C rendering. Each is 91.9 seconds at 12 fps, with synthetic GPS, working turn progression and arrival. Captions outside the map identify the simulation. On-device timing and native CE rasterization are unverified.

All 168 route views passed. Additional fixtures check camera-plane clipping, an independently projected corner, and route-end clearing. Layer checks cover eight matched views and aerial fallback.

Daylight is the compiled default. Night and aerial are experimental profiles selected by the host command argument; there is no live head-unit profile picker. The bounded, historical Fort Gordon imagery cache is optional, about 6.8 MB, and requires no runtime network access. Source: https://imagery.nationalmap.gov/arcgis/rest/services/USGSNAIPImagery/ImageServer .

Native candidate: D:/AzeraHeadunit/usb-sky-menu/GMarket-replacement-v1-candidate/GMarket.exe . The ARM build passed and all 126 imports were verified against the original ROM.
