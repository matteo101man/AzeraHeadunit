"""Build offline named places from the local OSM extract plus verified Fort Gordon spots."""
from pathlib import Path
import struct

# Verified Fort Gordon spots (OSM + ArcGIS point-address + visual satellite overlay verification)
FORT_GORDON_SPOTS = [
    (33.409953, -82.133808, "Candlewood Suites"),
    (33.408302, -82.135446, "Post Exchange (PX)"),
    (33.409825, -82.137247, "Commissary"),
    (33.407835, -82.135295, "Starbucks (PX)"),
    (33.407659, -82.134859, "Popeyes"),
    (33.407924, -82.135301, "Subway (PX)"),
    (33.413532, -82.136507, "Huddle House"),
    (33.414179, -82.135986, "Burger King"),
    (33.413094, -82.138426, "Command Support Ctr"),
    (33.413753, -82.139419, "Gordon Lanes Bowling"),
    (33.416576, -82.131208, "Outdoor Pool"),
    (33.417622, -82.131790, "IHG Ring Hall"),
    (33.406033, -82.132574, "Half-Mile Track"),
    (33.405695, -82.127095, "Freedom Park School"),
    (33.405873, -82.123273, "Community Gardens"),
    (33.398442, -82.123110, "Gate 5 Express"),
    (33.395921, -82.119897, "Gate 5"),
    (33.420450, -82.144500, "Barton Field"),
    (33.420720, -82.153988, "Barton Softball"),
    (33.420700, -82.158300, "Barton Field Track"),
    (33.419750, -82.140800, "Barton East Track"),
    (33.420646, -82.136476, "Freedom Park"),
    (33.419167, -82.137467, "Woodworth Library"),
    (33.418191, -82.154324, "DFAC 13"),
    (33.419031, -82.149893, "Victory Gym (Gym 3)"),
    (33.419140, -82.152015, "Snyder Dental Clinic"),
    (33.418331, -82.146545, "Bicentennial Chapel"),
    (33.418151, -82.161572, "The Gordon Club"),
    (33.418138, -82.158902, "Vincent Hall"),
    (33.418295, -82.160171, "Luketina Hall"),
    (33.419394, -82.162833, "Child Dev Center"),
    (33.415705, -82.144663, "Qdoba"),
    (33.422415, -82.152927, "Signal Theater"),
    (33.422375, -82.140743, "Gordon Gym (Gym 4)"),
    (33.422343, -82.139907, "Good Shepherd Chapel"),
    (33.422820, -82.147414, "15th Signal Bde HQ"),
    (33.422951, -82.143945, "551st Signal Bn"),
    (33.422924, -82.141861, "DFAC 6"),
    (33.422965, -82.148913, "Cyber Hall"),
    (33.424325, -82.140529, "Cyber Ctr Excellence"),
    (33.424335, -82.141743, "Connelly Clinic"),
    (33.424313, -82.136377, "Darling Hall"),
    (33.424266, -82.138319, "Subway"),
    (33.425161, -82.151137, "Starbucks (Signal)"),
    (33.423513, -82.158051, "30th AG / TMC 4"),
    (33.424042, -82.155168, "Gasiewicz Annex"),
    (33.424958, -82.153398, "Back Hall"),
    (33.425993, -82.151592, "Cobb Hall"),
    (33.426001, -82.153221, "Dixon Hall"),
    (33.426111, -82.148885, "Brant Hall"),
    (33.426162, -82.139270, "Fisher Hall"),
    (33.426989, -82.142406, "Saltzman Hall"),
    (33.427318, -82.141101, "Allen Hall"),
    (33.422472, -82.144037, "Fire Station"),
    (33.430338, -82.125856, "Eisenhower Med Ctr"),
    (33.427286, -82.128122, "Tingay Dental Clinic"),
    (33.426139, -82.122135, "IHG Army Hotel"),
    (33.430646, -82.117316, "Gate 1 Express"),
    (33.432864, -82.118557, "Visitor Center"),
    (33.433892, -82.117859, "Gate 1 (Main Gate)"),
    (33.419350, -82.123500, "Olive Terrace Housing"),
    (33.422200, -82.122000, "Olive Terrace Pond"),
    (33.426300, -82.134200, "Hospital Track"),
    (33.428500, -82.134200, "Medical Barracks"),
    (33.413431, -82.168630, "ARCYBER HQ"),
    (33.409000, -82.170000, "ARCYBER Solar Lot"),
    (33.417325, -82.171630, "Bingo Palace"),
    (33.415821, -82.163202, "Wilkerson Playground"),
    (33.416300, -82.165200, "Wilkerson Pond"),
    (33.404600, -82.137500, "PX Logistics Yard"),
    (33.397500, -82.118000, "Gate 5 Housing"),
    (33.383209, -82.139920, "Eisenhower Golf Club"),
]

def load_existing(path: Path):
    rows = []
    if not path.is_file():
        return rows
    data = path.read_bytes()
    magic, ver, cnt, slen = struct.unpack_from("<4sIII", data, 0)
    assert magic == b"AZPO" and ver == 1
    idx_off = 16
    str_off = 16 + cnt * 12
    for i in range(cnt):
        lat, lon, off = struct.unpack_from("<iiI", data, idx_off + i * 12)
        end = data.find(b"\0\0", str_off + off)
        while end != -1 and (end - (str_off + off)) % 2:
            end = data.find(b"\0\0", end + 1)
        name = data[str_off + off : end].decode("utf-16le")
        rows.append((lat, lon, name))
    return rows

def main():
    out = Path("D:/AzeraMapBuild/out/surfaces/places.azpoi")
    existing = load_existing(out)
    curated = [(round(lat * 1e6), round(lon * 1e6), name) for lat, lon, name in FORT_GORDON_SPOTS]
    # Keep all existing places outside Fort Gordon, plus existing FG places not duplicated within ~40m of curated
    merged = list(curated)
    for lat, lon, name in existing:
        if any(abs(lat - clat) < 400 and abs(lon - clon) < 450 for clat, clon, _ in curated):
            continue
        merged.append((lat, lon, name))
    rows = sorted(set(merged))
    strings = bytearray()
    index = bytearray()
    for lat, lon, name in rows:
        index += struct.pack("<iiI", lat, lon, len(strings))
        strings += name[:95].encode("utf-16le") + b"\0\0"
    out.write_bytes(b"AZPO" + struct.pack("<III", 1, len(rows), len(strings)) + index + strings)
    print(f"Named places: {len(rows)} (curated Fort Gordon: {len(curated)}), bytes: {out.stat().st_size}", flush=True)

if __name__ == "__main__":
    main()
