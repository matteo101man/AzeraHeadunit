"""Decode the owner's GCF/LCS files; never modify original samples.

The GCF record layout was traced in the original gfile.dll and validated
against complete consumption of every shot and bitmap in all three files.
"""
from pathlib import Path
from io import BytesIO
import hashlib, json, struct, uuid, shutil
from PIL import Image

ROOT = Path(__file__).resolve().parents[2]
OUT = ROOT / 'desktop-emulator' / 'web' / 'data'

def guid(b):
    return str(uuid.UUID(bytes_le=bytes(b)))

def lcs(path):
    b = path.read_bytes()
    assert b[:2] == b'LC'
    base, = struct.unpack_from('<I', b, 4)
    count, = struct.unpack_from('<I', b, 16)
    assert 20 + count * 6 == base
    result = {}
    for n in range(count):
        ident, offset, length = struct.unpack_from('<HHH', b, 20 + n * 6)
        assert base + offset + length <= len(b) and length % 2 == 0
        result[str(ident)] = b[base+offset:base+offset+length].decode('utf-16le').rstrip('\0')
    return result

def parse(path, group, labels):
    b = path.read_bytes()
    magic, = struct.unpack_from('<H', b)
    st, sc, rt, rc = struct.unpack_from('<4H', b, 12)
    sb, rb = struct.unpack_from('<2I', b, 20)
    assert magic == 0x2001 and st == 44 and rt == st + sc * 20
    assert rt + rc * 20 <= sb <= rb <= len(b)
    images = {}
    folder = OUT / group
    folder.mkdir(parents=True, exist_ok=True)
    for n in range(rc):
        p = rt + n * 20
        ident = guid(b[p:p+16])
        offset, = struct.unpack_from('<I', b, p+16)
        p = rb + offset
        assert b[p:p+3] == b'RC\x01'
        size, = struct.unpack_from('<I', b, p+3)
        w, h = struct.unpack_from('<HH', b, p+7)
        end = p + 7 + size
        assert end <= len(b) and b[p+11:p+13] == b'BM'
        with Image.open(BytesIO(b[p+11:end])) as image:
            actual_w, actual_h = image.size
            image.convert('RGB').save(folder / f'{ident}.png')
        images[ident] = {'id': ident, 'width': actual_w, 'height': actual_h,
                        'nominalWidth': w, 'nominalHeight': h,
                        'url': f'data/{group}/{ident}.png', 'index': n}
    shots = []
    for n in range(sc):
        p = st + n * 20
        ident = guid(b[p:p+16])
        offset, = struct.unpack_from('<I', b, p+16)
        p = sb + offset
        assert b[p:p+2] == b'ST'
        count, size = struct.unpack_from('<HI', b, p+2)
        p += 8
        end = p + size
        assert end <= rb
        records = []
        for i in range(count):
            assert p+76 <= end
            kind, style, tag = struct.unpack_from('<3I', b, p)
            rect = list(struct.unpack_from('<4h', b, p+12))
            refs_count, fields_count = b[p+73], b[p+74]
            record = {'kind': kind, 'style': style, 'tag': tag, 'rect': rect,
                      'id': guid(b[p+24:p+40]), 'parent': guid(b[p+56:p+72]),
                      'name': '', 'refs': [], 'fields': [], 'label': ''}
            p += 76
            for j in range(fields_count):
                typ, length = struct.unpack_from('<BH', b, p)
                p += 3
                assert p+length <= end
                value = b[p:p+length]
                p += length
                record['fields'].append({'type': typ, 'hex': value.hex()})
                if typ == 4:
                    record['name'] = value.decode('utf-16le').rstrip('\0')
                # Appearance text is often a language-table ID, not literal text.
                if typ == 9 and length >= 51:
                    tail = value[49:]
                    text = tail[:len(tail)//2*2].decode('utf-16le', errors='replace').rstrip('\0')
                    record['labelId'] = text
                    record['label'] = labels.get(text, text)
                    record['fontSize'] = min(42, max(12, struct.unpack_from('<H', value, 2)[0]))
                    record['textRect'] = list(struct.unpack_from('<4i', value, 4))
            assert p + refs_count*16 <= end
            for j in range(refs_count):
                record['refs'].append(guid(b[p:p+16]))
                p += 16
            records.append(record)
        assert p == end, (path.name, n, p, end)
        assert records
        root = records[0]
        shots.append({'id': f'{group}:{n}', 'guid': ident, 'index': n,
                      'group': group, 'name': root['name'], 'records': records,
                      'layout': 'resource' if len(records)>1 else 'runtime',
                      'background': next((x for x in root['refs'] if x in images), None)})
    return {'group': group, 'file': str(path.relative_to(ROOT)),
            'sha256': hashlib.sha256(b).hexdigest(), 'shots': shots,
            'images': images, 'labels': labels}

def build():
    OUT.mkdir(parents=True, exist_ok=True)
    application = ROOT / 'My Device' / 'DiskA' / 'application'
    english = lcs(application / 'NAVI' / 'lcCode_English_lit.lcs')
    avlabels = {}
    for line in (application / 'AV' / '0x0409.txt').read_text(encoding='utf-16').splitlines():
        key, separator, text = line.partition('.')
        if separator and key.isdigit():
            avlabels[str(int(key))] = text
    sources = [('AV', application/'AV'/'HGAMedia_lit.gcf', avlabels),
               ('BT', application/'BT'/'btGUI_lit.gcf', {}),
               ('NAVI', application/'NAVI'/'HMa2Navi_lit.gcf', english)]
    groups = [parse(path, group, labels) for group, path, labels in sources]
    font = ROOT/'Azera-platform-backup'/'Run00000001'/'Windows'/'HDR.ttf'
    if font.exists():
        shutil.copyfile(font, OUT/'Hyundai.ttf')
    result = {'width': 800, 'height': 480, 'groups': groups,
              'screenCount': sum(len(g['shots']) for g in groups),
              'imageCount': sum(len(g['images']) for g in groups),
              'limitations': 'AV and Bluetooth controls are created by executable code. '
              'Their root templates alone do not reproduce complete menus. '
              'Navigation control appearance and text placement are approximated. '
              'Resource files contain no proven screen-transition graph.'}
    (OUT/'catalog.json').write_text(json.dumps(result, ensure_ascii=True), encoding='utf-8')
    return result

if __name__ == '__main__':
    result = build()
    print(json.dumps({'screens': result['screenCount'], 'images': result['imageCount'],
                      'resource_layouts': sum(s['layout']=='resource' for g in result['groups'] for s in g['shots']),
                      'labels': len(result['groups'][2]['labels'])}, indent=2))
