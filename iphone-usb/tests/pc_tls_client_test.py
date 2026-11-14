"""Exercise the traced live-phone executable against the independent TLS peer."""
from pathlib import Path
source=(Path(__file__).with_name('tls_interop_test.py')).read_text(encoding='utf-8')
source=source.replace('tls_interop_client.exe','pc_tls_client.exe').replace('tls-interop-results.json','pc-tls-client-selftest.json')
source=source.replace("    elif kind==b'R':", "    elif kind==b'T':\n     exact(client.stdout,n)\n    elif kind==b'R':")
exec(compile(source,str(Path(__file__).with_name('tls_interop_test.py')),'exec'))
