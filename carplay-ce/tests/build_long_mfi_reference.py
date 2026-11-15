"""Give the full USB/UI integration fixture a bounded eight-minute peer.

Only the original fixture wrapper's wall-clock lifetime changes. The pinned
upstream authentication handler, synthetic coprocessor and protocol stay intact.
Keep the existing short peer and its evidence unchanged for component tests.
"""
from pathlib import Path
HERE=Path(__file__).resolve().parents[1]
base=HERE/'tests/build_mfi_reference.py'
code=base.read_text().replace("OUT=HERE/'build/mfi-tests'", "OUT=HERE/'build/mfi-long-tests'")
anchor="source=HERE/'tests/mfi-reference.rs';net="
assert code.count(anchor)==1
code=code.replace(anchor,"original=HERE/'tests/mfi-reference.rs';source=OUT/'mfi-reference-long.rs';wrapper=original.read_text();assert wrapper.count('Duration::from_secs(180)')==1;source.write_text(wrapper.replace('Duration::from_secs(180)','Duration::from_secs(480)'));net=")
code=code.replace('files += [manifest_path,shim,source,Path(__file__)]', 'files += [manifest_path,shim,original,source,Path(__file__),base]')
code=code.replace('report=dict(passed=True,', 'report=dict(passed=True,lifetimeSeconds=480,onlyFixtureLifetimeExtended=True,')
exec(compile(code,str(base),'exec'))
