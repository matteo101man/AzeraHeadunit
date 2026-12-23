# HAF map format notes (Azera 2012 NA map, HMA2Navi)

Inputs are read-only: `D:\AzeraMap\MAPDATA` and `My Device\DiskA2\MAP\MAPDATA` (the second copy is larger and also has `NA_LE.hafr` and `NA_LE.haft`).
Derived side data is kept outside the repo in `D:\haf-work` (record index `recidx.pkl`, `dc_sample.json`).
The Ghidra corpus is in `ghidra\corpus\HMA2Navi.exe` and `ghidra\corpus\HafAuthCE.dll`; it was built with `export_ghidra.py`.

## Files
| file | content | status |
|---|---|---|
| `NA_LE.hafp` (no number) | Header plus parcel index. Path from NaviCfg `[MAP]`; opened by FUN_001de470, version check 3.1.2 in FUN_001e5000; index loaded by FUN_001e1248 | **missing from both copies** |
| `NA_LE.hafp01/02/03` | Parcel records, `[u32 inflated len][zlib]`, each padded to 4 bytes. Part count is header byte 0xa2 & 7; names are built as base path + `%02d` | 01: 399,245 records, 02: 344,054 records; 03 is 0 bytes / absent |
| `NA_xx_LE.hafs` | Per-state search DB: Search Name (POI names), Telephone, Street, City, and a `PoiInfo Common` pointer into DSAR | plain text, not compressed |
| `NA_DSAR_LE.hafs` | Nationwide POI "Search Around" index: Genre (FARG), Mesh (FMES) and POI info | |
| `NA_LE.hafr` | Region file, FORMAT 02.02.00; region bounding boxes in 1/100 arcsec (inferred) | only in the My Device copy |
| `NA_LE.haft` / `.haftlt` | XM traffic data and the traffic Location Table (strings `[XM] TLT Size Error`, `traffic info(.haftlt) file open error`) | haftlt is missing, which causes the NAV init error |

## Proven from code (HMA2Navi VA)
- Parcel lookup: FUN_001e2748 maps a key to (part, offset<<2, 24-bit size, compressed flag bits 24-25). FUN_001e2c1c reads the record and calls `uncompress`. No HafAuth call is on this path.
- Parcel key: level plus 4 nested grid cell indices (FUN_001ede78, FUN_001ee1dc). Level must be < 16 (FUN_001ec218).
- Parcel origin: bbox_min (header 0x80..0x8c, x10) + cell index * cell size (FUN_001ec218, FUN_001e77dc). Records do not store their own origin.
- Road record: header byte7*2 is the link section (FUN_001e85f8). The link section header is a u16 flag word; when bit 0x8000 is clear it is followed by a u32 word offset to the node table (FUN_001e8748). Optional fields are present depending on flags 0x8000, 0x4000 and 0x200 (FUN_001e8664). Link stride is `(u32>>14)&0xffff` words (FUN_001e8c70). Vertex words are masked with 0x3fff (FUN_001e8d70, FUN_001e9264).
- HafAuthCE: `HafAuthenticateW(10 digits, 16 chars)` checks an activation code with a MIRACL bignum routine and an embedded key tagged 'RSAK' (FUN_00101178). `HafCheckDataVersionW` checks that the year and quarter encoded in code chars 2-3 match the data version. The only caller chain is 0x3a5e8 <- 0x3a648 <- 0xc803c (user-auth screen).

## Inferred from bytes
- Record header: byte0 = header words; byte1 = section count (4/5/7); byte2 = 0 (display polygons) or 1 (road). In 5-section records the name pool is the u32 at 0x10; in 7-section records it is the u32 at 0x16. The u32 at 0x0c (`0x89LLxxxx`) is a coarse spatial code shared by several records. It is not unique and is not the index key. Then come a count and area codes (DC records carry 0x00a7d924 / 0x00a7d988; the same values appear in `NA_DC_LE.hafs`).
- Names: `[len][0x02][text, padded to even length]`. Each name is followed by an X-SAMPA-like phonetic form for TTS.
- Link fields: flags; u16; u16; attr/class (bit0 means one extra word); u32 link id; u16; name word offset. Vertices follow the last `ffffffff,u16[,0000,marker]`. Endpoints are shared between links, which is how connectivity is expressed.
- Local coordinates: x 0..11250, y 0..7500. Unit 1/100 arcsec, so a detail parcel is 1/32 deg by 1/48 deg. Cells are aligned to absolute multiples.
- Calibration record: hafp02 @0x156ef6dc is the Capitol Hill parcel, origin lon -2465/32 = -77.03125, lat 1866/48 = 38.875. Results: 1st St NW at -77.0122, D St NW at 38.8948, Constitution Ave NW at 38.8921..38.8924.

## Sizes
- Inflated total: 2.42 GB (display records 11.3 MB; road records 2.41 GB).
- Road-record sections (sample of 8,180): links+nodes 62.6%, names 13.7%, secB (guidance/sign points?) 13.1%, polygons 5.3%, secC 4.3%.
