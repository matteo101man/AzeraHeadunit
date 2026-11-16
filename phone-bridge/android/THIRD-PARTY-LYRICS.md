# Offline digital-music transcription dependencies

Vosk Android 0.3.75 and its small English model 0.15 are from Alpha Cephei.
The Vosk API and the selected model are distributed under Apache License 2.0.
Project: https://github.com/alphacep/vosk-api
License: https://github.com/alphacep/vosk-api/blob/master/COPYING
Model catalogue: https://alphacephei.com/vosk/models

JNA 5.18.1 is used under its Apache License 2.0 option (JNA is dual licensed).
Project: https://github.com/java-native-access/jna
License: https://github.com/java-native-access/jna/blob/master/LICENSE

Apache License 2.0: https://www.apache.org/licenses/LICENSE-2.0

Pinned package URLs and SHA-256 values are in fetch-lyrics-deps.py. Dependency
binaries and extracted caches stay outside this repository on D:. The Android
APK includes the model so recognition does not upload music or download a model
at runtime. It uses Recognizer.acceptWaveForm with supplied PCM; it does not use
Vosk's microphone SpeechService or Android's generic SpeechRecognizer.

This is speech recognition used as an optional live-transcription fallback.
It is not a licensed lyric database and is not guaranteed to recognize singing
or mixed music accurately. Synchronized supplied LRC takes precedence.
