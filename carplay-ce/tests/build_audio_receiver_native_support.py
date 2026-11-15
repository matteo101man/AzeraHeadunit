"""Build the receiver coordinator without overwriting the prior session proof."""
from pathlib import Path
parent=Path(__file__).with_name('build_audio_session_native_support.py');source=parent.read_text()
source=source.replace('build/audio-session-native-support','build/audio-receiver-native-support')
source=source.replace("'audio-offer','audio-session']","'audio-offer','audio-session','audio-jitter','audio-receiver','control-channel-ip6']")
source=source.replace("HERE/'audio-stream.h',Path(__file__)","HERE/'audio-stream.h',HERE/'audio-playback.h',Path(__file__),parent")
exec(compile(source,str(parent),'exec'))
