import Foundation
import AVFoundation
import Speech
import Combine

// Supplied digital music PCM only. This class never creates an input node,
// installs an audio tap, records from the microphone or enables cloud fallback.
final class AzeraMusicTranscription: ObservableObject {
    @Published var status="Authorize offline lyrics transcription to use music audio from the headunit."
    @Published var available=false
    var onText: ((UInt32, UInt32, String, Bool) -> Void)?
    var onState: ((UInt32, UInt32, String) -> Void)?
    private let queue=DispatchQueue(label:"local.azera.music-recognition")
    private let credits=NSLock()
    private var queued=0
    private var recognizer:SFSpeechRecognizer?
    private var request:SFSpeechAudioBufferRecognitionRequest?
    private var task:SFSpeechRecognitionTask?
    private var epoch:UInt32=0
    private var next:UInt32=1
    private var startMS:UInt32=0
    private var samples:UInt64=0
    private var generation=UUID()
    private var lastText=""
    private func show(_ text:String,_ ready:Bool=false) {
        DispatchQueue.main.async { self.status=text;self.available=ready }
    }
    func authorize() {
        SFSpeechRecognizer.requestAuthorization { [weak self] result in
            guard let self else { return }
            guard result == .authorized else { self.show("Speech authorization is unavailable. Lyrics will use stored files.");return }
            guard let recognizer=SFSpeechRecognizer(locale:Locale(identifier:"en-US")),recognizer.supportsOnDeviceRecognition else {
                self.show("Offline English recognition is unavailable on this phone. No microphone or cloud fallback.");return
            }
            self.show("Offline recognition authorized. Waiting for digital music audio.",true)
        }
    }
    private func stopInternal() {
        generation=UUID();task?.cancel();task=nil;request=nil;recognizer=nil;epoch=0;samples=0;next=1;lastText=""
    }
    func cancel() { queue.async { self.stopInternal();self.show("Music transcription stopped.") } }
    func begin(epoch:UInt32,positionMS:UInt32) {
        queue.async {
            self.stopInternal()
            guard epoch != 0,positionMS<=86400000,SFSpeechRecognizer.authorizationStatus() == .authorized,
                  let recognizer=SFSpeechRecognizer(locale:Locale(identifier:"en-US")),
                  recognizer.supportsOnDeviceRecognition,recognizer.isAvailable else {
                self.show("Offline recognition is unavailable. Stored lyrics remain available.")
                self.onState?(epoch,2,"Offline recognition unavailable");return
            }
            self.epoch=epoch;self.startMS=positionMS;self.recognizer=recognizer
            let request=SFSpeechAudioBufferRecognitionRequest()
            request.requiresOnDeviceRecognition=true;request.shouldReportPartialResults=true;request.taskHint = .dictation
            self.request=request;let token=self.generation
            self.task=recognizer.recognitionTask(with:request) { [weak self] result,error in
                guard let self else { return }
                self.queue.async {
                    guard self.generation==token,self.epoch==epoch else { return }
                    if let result {
                        let text=result.bestTranscription.formattedString
                        if text != self.lastText && text.utf8.count<=2048 {
                            let end=result.bestTranscription.segments.last.map { $0.timestamp+$0.duration } ?? 0
                            let position=UInt32(min(Double(self.startMS)+max(0,end)*1000,86400000))
                            self.lastText=text;self.onText?(epoch,position,text,result.isFinal)
                        }
                        if result.isFinal { self.onState?(epoch,3,"Recognition segment finished");self.stopInternal();return }
                    }
                    if let error { self.onState?(epoch,2,error.localizedDescription);self.show("Music recognition stopped: \(error.localizedDescription)");self.stopInternal() }
                }
            }
            self.show("Transcribing supplied music audio offline.",true);self.onState?(epoch,1,"Ready for digital PCM")
        }
    }
    // False means backpressure: the authenticated owner must retire this source
    // epoch instead of dropping arbitrary samples and pretending continuity.
    func append(_ pcm:Data,epoch:UInt32,sequence:UInt32,positionMS:UInt32)->Bool {
        guard !pcm.isEmpty,pcm.count<=32000,pcm.count%2==0 else { return false }
        credits.lock();guard queued<4 else { credits.unlock();return false };queued+=1;credits.unlock()
        queue.async {
            defer { self.credits.lock();self.queued-=1;self.credits.unlock() }
            guard self.epoch==epoch,let request=self.request else { return }
            let expected=UInt64(self.startMS)+self.samples*1000/16000
            guard sequence==self.next,abs(Int64(positionMS)-Int64(expected))<=2,self.next<UInt32.max else {
                self.onState?(epoch,2,"Music stream discontinuity");self.stopInternal();return
            }
            let frames=pcm.count/2
            guard let format=AVAudioFormat(commonFormat:.pcmFormatFloat32,sampleRate:16000,channels:1,interleaved:false),
                  let buffer=AVAudioPCMBuffer(pcmFormat:format,frameCapacity:AVAudioFrameCount(frames)),
                  let channel=buffer.floatChannelData?[0] else {
                self.onState?(epoch,2,"Cannot allocate music audio buffer");self.stopInternal();return
            }
            buffer.frameLength=AVAudioFrameCount(frames)
            pcm.withUnsafeBytes { bytes in
                for i in 0..<frames { channel[i]=Float(Int16(littleEndian:bytes.loadUnaligned(fromByteOffset:i*2,as:Int16.self)))/32768 }
            }
            request.append(buffer);self.samples+=UInt64(frames);self.next+=1
        }
        return true
    }
    func end(epoch:UInt32) { queue.async { if self.epoch==epoch { self.request?.endAudio() } } }
}
