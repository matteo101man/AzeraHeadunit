import AVFAudio
import Combine
import Foundation

// Explicit foreground capture. Packet sink must be an authenticated transport's
// bounded nonblocking queue. No network listener or audio file is created here.
final class AzeraMicrophoneCapture: ObservableObject {
    @Published private(set) var status = "Local input preview. Headunit audio transport is not connected."
    @Published private(set) var level: Double = 0
    @Published private(set) var busy = false
    private let control = DispatchQueue(label: "Azera microphone control")
    private let lock = NSLock()
    private var engine: AVAudioEngine?
    private var generation: UInt64 = 0, epoch: UInt32 = 0, lastTicket: UInt32 = 0, sequence: UInt32 = 0
    private struct Credit { let request: AzeraMicrophoneWire.Request; let at: UInt64 }
    private var credits: [Credit] = []
    private var pcm = [Int16](repeating: 0, count: 320), used = 0
    private var inputSamples: UInt64 = 0, outputSamples: UInt64 = 0
    private var anchor: Double?, frameTime: Double = 0, lastLevel: UInt64 = 0
    private var freshness: Timer?, interruption: NSObjectProtocol?
    init() {
        freshness = Timer.scheduledTimer(withTimeInterval: 0.1, repeats: true) { [weak self] _ in
            guard let self, self.busy else { return }; self.lock.lock(); let last = self.lastLevel; self.lock.unlock()
            if DispatchTime.now().uptimeNanoseconds - last > 250_000_000 { self.level = 0 }
        }
        interruption = NotificationCenter.default.addObserver(forName: AVAudioSession.interruptionNotification, object: nil, queue: .main) { [weak self] note in
            if let type = note.userInfo?[AVAudioSessionInterruptionTypeKey] as? UInt, type == AVAudioSession.InterruptionType.began.rawValue { self?.stop() }
        }
    }
    deinit { freshness?.invalidate(); if let interruption { NotificationCenter.default.removeObserver(interruption) } }
    func startPreview() { start(epoch: 0, packet: { _ in false }) }
    func start(epoch: UInt32, packet: @escaping ([UInt8]) -> Bool) {
        guard !busy else { return }
        lock.lock(); generation &+= 1; let token = generation; lock.unlock()
        busy = true; status = "Requesting microphone access..."
        AVAudioSession.sharedInstance().requestRecordPermission { [weak self] granted in
            guard let self else { return }
            self.control.async { [self] in
                self.lock.lock(); let valid = self.generation == token; self.lock.unlock()
                guard valid else { return }
                guard granted else { self.publish(token, "Microphone permission was not granted.", false); return }
                do {
                    let session = AVAudioSession.sharedInstance()
                    try session.setCategory(.record, mode: .measurement)
                    guard session.isInputAvailable else {
                        throw NSError(domain: "AzeraMicrophone", code: 1, userInfo: [NSLocalizedDescriptionKey: "This device exposes no microphone input."])
                    }
                    try session.setPreferredSampleRate(16000)
                    try session.setActive(true)
                    let engine = AVAudioEngine(), input = engine.inputNode
                    let native = input.outputFormat(forBus: 0)
                    guard native.sampleRate > 0, native.channelCount > 0,
                          let format = AVAudioFormat(commonFormat: .pcmFormatInt16, sampleRate: 16000, channels: 1, interleaved: false),
                          let converter = AVAudioConverter(from: native, to: format),
                          let output = AVAudioPCMBuffer(pcmFormat: format, frameCapacity: 2048) else {
                        throw NSError(domain: "AzeraMicrophone", code: 1, userInfo: [NSLocalizedDescriptionKey: "This device exposes no usable microphone input."])
                    }
                    converter.primeMethod = .none
                    self.lock.lock(); self.epoch = epoch; self.lastTicket = 0; self.sequence = 0; self.credits = []; self.used = 0; self.inputSamples = 0; self.outputSamples = 0; self.anchor = nil; self.lastLevel = 0; self.lock.unlock()
                    input.installTap(onBus: 0, bufferSize: 1024, format: native) { [weak self] buffer, when in
                        self?.consume(buffer, when, converter, output, token, packet)
                    }
                    self.engine = engine; engine.prepare(); try engine.start()
                    self.publish(token, epoch == 0 ? "Local microphone preview; headunit audio transport is not connected." : "Capturing; waiting for headunit audio credits.", true)
                } catch {
                    self.releaseEngine(); self.publish(token, "Microphone unavailable: \(error.localizedDescription)", false)
                }
            }
        }
    }
    func request(_ bytes: [UInt8]) -> Bool {
        guard let request = try? AzeraMicrophoneWire.request(bytes), lock.try() else { return false }
        defer { lock.unlock() }
        guard epoch != 0, request.source == 3, request.epoch == epoch, request.ticket > lastTicket, credits.count < 4 else { return false }
        credits.append(Credit(request: request, at: DispatchTime.now().uptimeNanoseconds)); lastTicket = request.ticket; return true
    }
    func stop() {
        lock.lock(); generation &+= 1; let token = generation; epoch = 0; credits = []; lock.unlock()
        control.async { [weak self] in guard let self else { return }; self.releaseEngine(); self.publish(token, "Microphone stopped.", false) }
    }
    private func releaseEngine() {
        if let engine { engine.stop(); engine.inputNode.removeTap(onBus: 0) }; engine = nil
        lock.lock(); epoch = 0; credits = []; lock.unlock()
        try? AVAudioSession.sharedInstance().setActive(false, options: .notifyOthersOnDeactivation)
    }
    private func publish(_ token: UInt64, _ text: String, _ running: Bool) {
        DispatchQueue.main.async { [weak self] in
            guard let self else { return }; self.lock.lock(); let valid = self.generation == token; self.lock.unlock()
            guard valid else { return }; self.status = text; self.busy = running; if !running { self.level = 0 }
        }
    }
    private func consume(_ buffer: AVAudioPCMBuffer, _ when: AVAudioTime, _ converter: AVAudioConverter, _ output: AVAudioPCMBuffer, _ token: UInt64, _ packet: ([UInt8]) -> Bool) {
        guard when.isHostTimeValid, lock.try() else { return }; defer { lock.unlock() }
        guard generation == token else { return }
        let rate = buffer.format.sampleRate
        let base = AVAudioTime.seconds(forHostTime: when.hostTime) - Double(inputSamples) / rate
        if let anchor, abs(base - anchor) > 0.005 {
            converter.reset(); used = 0; inputSamples = 0; outputSamples = 0
            self.anchor = AVAudioTime.seconds(forHostTime: when.hostTime)
        } else if anchor == nil { anchor = base }
        guard Double(buffer.frameLength) * 16000 / rate + 32 <= Double(output.frameCapacity) else { return }
        var supplied = false, error: NSError?
        output.frameLength = 0
        let converted = converter.convert(to: output, error: &error) { _, state in
            if supplied { state.pointee = .noDataNow; return nil }; supplied = true; state.pointee = .haveData; return buffer
        }
        guard converted != .error, error == nil, let samples = output.int16ChannelData?[0] else { return }
        inputSamples += UInt64(buffer.frameLength)
        for i in 0..<Int(output.frameLength) {
            if used == 0 { frameTime = (anchor ?? base) + Double(outputSamples) / 16000 }
            pcm[used] = samples[i]; used += 1; outputSamples += 1
            if used != 320 { continue }; used = 0
            let now = DispatchTime.now().uptimeNanoseconds
            if now - lastLevel >= 100_000_000 {
                lastLevel = now; let peak = Double(now) / 1e9 - frameTime <= 0.2 ? pcm.reduce(0) { max($0, abs(Int($1))) } : 0
                DispatchQueue.main.async { [weak self] in
                    guard let self else { return }; self.lock.lock(); let valid = self.generation == token; self.lock.unlock(); if valid { self.level = DispatchTime.now().uptimeNanoseconds - now <= 250_000_000 ? Double(peak) : 0 }
                }
            }
            while let credit = credits.first, now - credit.at > 200_000_000 { credits.removeFirst() }
            if let credit = credits.first, frameTime >= Double(credit.at) / 1e9,
               frameTime <= Double(now) / 1e9, Double(now) / 1e9 - frameTime <= 0.2, sequence < UInt32.max {
                credits.removeFirst(); sequence += 1
                if let frame = try? AzeraMicrophoneWire.frame(credit.request, sequence: sequence, pcm: pcm) { _ = packet(frame) }
            }
        }
    }
}
