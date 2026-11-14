"""Verify immutable inputs, corpus coverage and repeated Bluetooth export inventory."""
from pathlib import Path
import hashlib, json, re

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
manifest = json.loads((HERE / 'manifest.json').read_text())
rows = []
for item in manifest['inputs']:
    source = ROOT / item['path']
    assert hashlib.sha256(source.read_bytes()).hexdigest() == item['sha256'], source
    folder = HERE / 'corpus' / item['name']
    coverage = json.loads((folder / 'coverage.json').read_text())
    index = json.loads((folder / 'index.json').read_text())
    assert len(index) == coverage['functions']
    for function in index:
        for suffix in ('.c', '.asm', '.json'):
            assert (folder / 'functions' / (function['address'] + suffix)).exists()
    warnings = json.loads((folder / 'semantic-warnings.json').read_text())
    rows.append({'binary': item['name'], 'sha256': item['sha256'],
                 'functions': len(index), 'unwind_seeds': coverage['unwind_seeds'],
                 'missing_unwind_seeds': len(coverage['missing_unwind_seeds']),
                 'failed_decompilations': coverage['decompile_failures'],
                 'semantic_warnings': len(warnings),
                 'executable_bytes': coverage['executable_section_bytes'],
                 'instruction_bytes_in_functions': coverage['function_instruction_bytes'],
                 'uncovered_range_count': len(coverage['uncovered_executable_ranges'])})
before = json.loads((HERE / 'btNeoP-inventory-before-repeat.json').read_text())
after = json.loads((HERE / 'corpus/btNeoP.exe/index.json').read_text())
identity = lambda functions: [(f['address'], f['name'], f['body_bytes']) for f in functions]
assert identity(before) == identity(after), 'Repeated export inventory changed'
constructor = (HERE / 'corpus/btNeoP.exe/functions/00089280.c').read_text()
callbacks = [{'id': hex(int(i, 0)), 'callback': hex(int(address, 0))}
             for i, address in re.findall(r'FUN_00088cb8\(\(int\)param_1,([^,]+),([^,]+),0\)', constructor)]
tables = json.loads((HERE / 'module-tables.json').read_text())['tables']['responses']
for callback in callbacks:
    callback['response_prefixes'] = sorted({row['prefix'] for row in tables if row['id'] == callback['id']})
(HERE / 'module-response-callbacks.json').write_text(json.dumps(callbacks, indent=2))
report = {'original_inputs_unchanged': True, 'binaries': rows,
          'total_functions': sum(row['functions'] for row in rows),
          'total_failed_decompilations': sum(row['failed_decompilations'] for row in rows),
          'total_missing_unwind_seeds': sum(row['missing_unwind_seeds'] for row in rows),
          'btNeoP_repeat_export_same_addresses_names_body_sizes': True,
          'limits': ['Repeated export reuses the saved analysis project; this is not a clean-import reproducibility test.',
                    'Zero failures means pseudocode was emitted, not that it is correct or recompilable.',
                    'Executable gaps include literal pools and padding; remaining gaps are not all classified.',
                    'Module and MICOM firmware are outside this native application corpus.']}
(HERE / 'coverage-summary.json').write_text(json.dumps(report, indent=2))
print(f"{len(rows)} unchanged binaries; {report['total_functions']} functions; "
      f"{report['total_failed_decompilations']} failed exports; {report['total_missing_unwind_seeds']} missing unwind entries")
print('Repeated btNeoP export inventory matches')
