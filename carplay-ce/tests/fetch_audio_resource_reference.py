"""Fetch pinned public main-audio ownership schema, without old cache changes."""
from pathlib import Path
parent=Path(__file__).with_name('fetch_audio_reference.py');source=parent.read_text().replace('tests/reference/audio-reference.json','tests/reference/audio-resource-reference.json').replace("analysis/carplay-research/audio-reference","analysis/carplay-research/audio-resource-reference")
exec(compile(source,str(parent),'exec'))
