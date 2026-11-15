"""Fetch the pinned audio SETUP sources without changing prior reference proofs."""
from pathlib import Path
parent=Path(__file__).with_name('fetch_audio_reference.py')
source=parent.read_text().replace('tests/reference/audio-reference.json','tests/reference/audio-setup-reference.json')
exec(compile(source,str(parent),'exec'))
