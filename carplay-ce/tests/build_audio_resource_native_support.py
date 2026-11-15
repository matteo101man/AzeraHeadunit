"""Build resource/event coordination into a separate private support archive."""
from pathlib import Path
parent=Path(__file__).with_name('build_audio_session_native_support.py');source=parent.read_text().replace('build/audio-session-native-support','build/audio-resource-native-support')
source=source.replace("'audio-offer','audio-session']","'audio-offer','audio-session','audio-jitter','audio-receiver','control-channel-ip6','event-message','event-service','screen-resource','audio-resource','media-resources','audio-resource-gate']")
source=source.replace("HERE/'audio-stream.h',Path(__file__)","HERE/'audio-stream.h',HERE/'audio-playback.h',Path(__file__),parent")
exec(compile(source,str(parent),'exec'))
