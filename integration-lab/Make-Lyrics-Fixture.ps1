$ErrorActionPreference='Stop'
$taskLyricsRoot='D:\AzeraEmulators\lyrics-phone-deps'
New-Item -ItemType Directory -Force -Path $taskLyricsRoot | Out-Null
Add-Type -AssemblyName System.Speech
$taskLyricsSpeaker=New-Object System.Speech.Synthesis.SpeechSynthesizer
try {
    $taskLyricsSpeaker.SetOutputToWaveFile((Join-Path $taskLyricsRoot 'source-speech.wav'))
    $taskLyricsSpeaker.Speak('The music is playing. We are driving down the road. The sun is shining and the sky is blue.')
} finally {$taskLyricsSpeaker.Dispose()}
& ffmpeg -hide_banner -loglevel error -i (Join-Path $taskLyricsRoot 'source-speech.wav') -ar 16000 -ac 1 -f s16le -y (Join-Path $taskLyricsRoot 'source-speech.pcm')
if($LASTEXITCODE -ne 0){throw 'Could not convert synthesized fixture to 16 kHz mono PCM'}
Get-FileHash -Algorithm SHA256 -LiteralPath (Join-Path $taskLyricsRoot 'source-speech.pcm') | Select-Object Hash
