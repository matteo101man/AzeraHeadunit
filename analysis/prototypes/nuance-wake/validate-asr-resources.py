"""Mapping/restoration fixture only; dummy bytes never enter a native engine."""
from pathlib import Path
from tempfile import TemporaryDirectory
import json
from asr_resources import mounted_headers, REQUIRED, HEADER_FOLDER, OLD, NEW

with TemporaryDirectory() as folder:
    root=Path(folder)
    original=root/'original'; share=root/'share'; backup=root/'backup'
    original.mkdir(); share.mkdir(); backup.mkdir()
    src=original/HEADER_FOLDER/'voice.hdr'; src.parent.mkdir(parents=True)
    payload=b'<FULLPATHCOMPONENT>'+OLD+b'font.dat</FULLPATHCOMPONENT>'
    src.write_bytes(payload)
    dst=share/HEADER_FOLDER/'voice.hdr'; dst.parent.mkdir(parents=True)
    dst.write_bytes(b'previous disposable header')
    def refused(a,b,c,kind):
        try:
            with mounted_headers(a,b,c):
                raise AssertionError('Unexpected acceptance')
        except kind:
            pass
        assert src.read_bytes()==payload
        assert dst.read_bytes()==b'previous disposable header'
    refused(original,share,backup,FileNotFoundError)
    font=backup/REQUIRED; font.parent.mkdir(parents=True); font.write_bytes(b'')
    refused(original,share,backup,ValueError)
    font.write_bytes(b'fixture only')
    collector_report=backup/'report.txt'
    collector_report.write_text('Azera ASR backup v2\nREQUIRED VOICE FONT NOT COPIED\n',encoding='utf-16')
    refused(original,share,backup,ValueError)
    collector_report.unlink()
    refused(original,original,backup,ValueError)
    refused(original,original/'nested',backup,ValueError)
    refused(original,root,backup,ValueError)
    refused(original,root/'missing-share',backup,FileNotFoundError)
    with mounted_headers(original,share,backup) as report:
        assert dst.read_bytes()==payload.replace(OLD,NEW)
        assert src.read_bytes()==payload
        assert report['read_only'] and not report['headers_restored']
    assert report['headers_restored'] and dst.read_bytes()==b'previous disposable header'
    try:
        with mounted_headers(original,share,backup):
            raise RuntimeError('simulated boot failure')
    except RuntimeError:
        pass
    assert dst.read_bytes()==b'previous disposable header'
    # A previously absent disposable header is removed during restoration.
    dst.unlink()
    with mounted_headers(original,share,backup):
        assert dst.is_file()
    assert not dst.exists() and src.read_bytes()==payload and font.read_bytes()==b'fixture only'

result={'passed':True,'scope':'Synthetic header adaptation and exception restoration only; no native engine initialization.',
        'cases':10,'checks':['missing resource rejection','empty resource rejection','incomplete collector report rejection','disjoint roots','missing share rejection',
                 'exact alias mapping','original and backup unchanged','normal restoration',
                 'exception restoration','previously absent header cleanup']}
Path(__file__).with_name('asr-resources-validation.json').write_text(json.dumps(result,indent=2)+'\n',encoding='utf-8')
print(json.dumps(result,indent=2))
