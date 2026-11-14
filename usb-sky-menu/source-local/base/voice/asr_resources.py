"""Temporarily adapt disposable CE headers to the read-only DiskA2 alias.

Original firmware and external ASR data are never written. The boot harness
enforces read-only access to this alias on the host.
"""
from contextlib import contextmanager
from pathlib import Path
import hashlib

REQUIRED = Path('ASR_DB/RealSpeakSolov4/speech/components/ps_vf_samanthaslow_dri40s_vssq5_f22.dat')
HEADER_FOLDER = Path('application/ASR/Nuance/SpeechPAK/RealSpeakSolov4/speech/rssolov4')
OLD = b'DATA.FILE:\\DiskA2\\ASR_DB\\'
NEW = b'DATA.FILE:\\DiskA\\__maps_DiskA2\\ASR_DB\\'

@contextmanager
def mounted_headers(original_disk_a, disposable_disk_a, backup_root):
    backup_root = Path(backup_root).resolve()
    if not (backup_root / REQUIRED).is_file():
        raise FileNotFoundError(f'Required factory voice font not found: {backup_root / REQUIRED}')
    if (backup_root / REQUIRED).stat().st_size == 0:
        raise ValueError(f'Required factory voice font is empty; backup is incomplete: {backup_root / REQUIRED}')
    collector_report = backup_root / 'report.txt'
    if collector_report.is_file():
        report_text = collector_report.read_text(encoding='utf-16', errors='replace')
        if report_text.startswith('Azera ASR backup') and 'REQUIRED VOICE FONT COPIED' not in report_text.splitlines():
            raise ValueError(f'Collector did not verify a complete voice font: {collector_report}')
    original_disk_a = Path(original_disk_a).resolve()
    disposable_disk_a = Path(disposable_disk_a).resolve()
    if (original_disk_a == disposable_disk_a or
            original_disk_a.is_relative_to(disposable_disk_a) or
            disposable_disk_a.is_relative_to(original_disk_a)):
        raise ValueError('Header adaptation requires a distinct disposable share')
    if not disposable_disk_a.is_dir():
        raise FileNotFoundError('Prepare the disposable DiskA share before header adaptation')
    changed = []
    report = {'backup_root': str(backup_root), 'required_file': str(backup_root / REQUIRED),
              'read_only': True, 'headers': [], 'headers_restored': False}
    try:
        for source in (original_disk_a / HEADER_FOLDER).glob('*.hdr'):
            data = source.read_bytes()
            if OLD not in data:
                continue
            destination = disposable_disk_a / source.relative_to(original_disk_a)
            destination.parent.mkdir(parents=True, exist_ok=True)
            # Preserve the existing disposable file as well as the original.
            previous = destination.read_bytes() if destination.exists() else None
            changed.append((destination, previous))
            mapped = data.replace(OLD, NEW)
            destination.write_bytes(mapped)
            report['headers'].append({'relative_path': str(source.relative_to(original_disk_a)),
                'original_sha256': hashlib.sha256(data).hexdigest(),
                'mapped_sha256': hashlib.sha256(mapped).hexdigest()})
        if not changed:
            raise ValueError('No original DiskA2 voice-font header references found')
        yield report
    finally:
        for destination, previous in reversed(changed):
            if previous is None:
                destination.unlink()
            else:
                destination.write_bytes(previous)
        report['headers_restored'] = True
