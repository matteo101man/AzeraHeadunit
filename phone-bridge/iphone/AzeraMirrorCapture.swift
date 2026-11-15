import Foundation
import ReplayKit
import VideoToolbox
import CoreImage
import CryptoKit
import Network
import Combine

private final class MirrorEncoderToken {
    weak var owner: AzeraMirrorCapture?
    let generation: UUID
    init(_ owner: AzeraMirrorCapture, _ generation: UUID) { self.owner=owner; self.generation=generation }
}

// App-content mirroring. Whole-device broadcasting requires a separately
// provisioned ReplayKit broadcast extension; this class does not claim that.
final class AzeraMirrorCapture: ObservableObject {
    @Published var status = "App mirroring is stopped."
    @Published var pairingKey = ""
    @Published var running = false
    private let queue = DispatchQueue(label: "local.azera.mirror")
    private let context = CIContext(options: [.useSoftwareRenderer: true])
    private var listener: NWListener?
    private var connection: NWConnection?
    private var encoder: VTCompressionSession?
    private var txKey: SymmetricKey?
    private var rxKey: SymmetricKey?
    private var sequence: UInt64 = 0
    private var incomingSequence: UInt64 = 0
    private var busy = false
    private var forceKeyframe = true
    private var needsSync = true
    private var encoderGeneration = UUID()
    private var encoderToken: MirrorEncoderToken?
    private var frameIndex: Int64 = 0
    private var lastTime = -Double.infinity
    private var size = CGSize.zero
    private var active = false
    private var diagnosticFrames = 0
    private var diagnosticDirectory: URL?
    private var generation = UUID()
    private var key = Data()
    private var capturedFrames = 0
    private var submittedFrames = 0
    private var encodedFrames = 0
    private var rawFrames = 0
    private var useRGB565 = true
    private var pendingVideo: CMSampleBuffer?

    private func show(_ message: String) { DispatchQueue.main.async { self.status = message } }
    private func record(_ value: [String: Any]) {
        guard let directory = diagnosticDirectory,
              let data = try? JSONSerialization.data(withJSONObject: value.merging(["capturedFrames":capturedFrames,"submittedFrames":submittedFrames,"encodedFrames":encodedFrames,"rawFrames":rawFrames,"width":Int(size.width),"height":Int(size.height),"format":useRGB565 ? "RGB565LE" : "H264","appOnly":true],uniquingKeysWith: { first,_ in first }), options: [.sortedKeys]) else { return }
        try? data.write(to: directory.appendingPathComponent("status.json"), options: .atomic)
    }
    func start(rgb565: Bool = true) {
        guard !running else { return }
        running = true
        queue.async {
            self.generation = UUID(); self.frameIndex = 0; self.diagnosticFrames = 0
            self.capturedFrames=0; self.submittedFrames=0; self.encodedFrames=0
            self.rawFrames=0;self.useRGB565=rgb565
            self.lastTime = -Double.infinity; self.forceKeyframe = true; self.active = true
            let directory = FileManager.default.urls(for: .documentDirectory, in: .userDomainMask)[0].appendingPathComponent("Mirror-" + self.generation.uuidString)
            do { try FileManager.default.createDirectory(at: directory, withIntermediateDirectories: true) }
            catch { self.show("Cannot create mirror diagnostics: \(error.localizedDescription)"); self.finish(); return }
            self.diagnosticDirectory = directory
            self.key = SymmetricKey(size: .bits256).withUnsafeBytes { Data($0) }
            DispatchQueue.main.async { self.pairingKey = self.key.map { String(format: "%02x", $0) }.joined() }
            do {
                let listener = try NWListener(using: .tcp, on: 32414)
                self.listener = listener
                listener.newConnectionHandler = { [weak self] connection in self?.accept(connection) }
                listener.stateUpdateHandler = { [weak self] state in
                    if case .failed(let error) = state { self?.show("Mirror listener failed: \(error.localizedDescription)"); self?.stop() }
                }
                listener.start(queue: self.queue)
            } catch { self.show("Cannot open mirror listener: \(error.localizedDescription)"); self.finish(); return }
            self.record(["state": "requesting-capture", "appOnly": true, "directory": directory.lastPathComponent])
            let started = self.generation
            DispatchQueue.main.async {
                let recorder = RPScreenRecorder.shared()
                guard recorder.isAvailable else {
                    self.queue.async { self.record(["state": "unavailable", "replayKitAvailable": false, "appOnly": true]); self.show("ReplayKit capture is unavailable on this device."); self.finish() }; return
                }
                recorder.isMicrophoneEnabled = false
                recorder.startCapture(handler: { [weak self] sample, type, error in
                    guard let self else { return }
                    self.queue.async {
                        guard self.active,self.generation==started else { return }
                        if let error { self.record(["state":"capture-error", "error":error.localizedDescription]); self.show("Capture failed: \(error.localizedDescription)"); self.stop(); return }
                        if type == .video {
                            self.capturedFrames += 1
                            if self.capturedFrames == 1 || self.capturedFrames % 8 == 0 { self.record(["state":"video-callback"]) }
                            self.video(sample)
                        }
                    }
                }, completionHandler: { [weak self] error in
                    guard let self else { return }
                    self.queue.async {
                        guard self.active,self.generation==started else {
                            DispatchQueue.main.async { if recorder.isRecording { recorder.stopCapture { _ in } } }
                            return
                        }
                        if let error { self.record(["state":"start-error", "error":error.localizedDescription]); self.show("ReplayKit did not start: \(error.localizedDescription)"); self.finish() }
                        else {
                            self.record(["state":"capturing", "appOnly":true]); self.show("Capturing this app. Waiting for authenticated receiver on port 32414.")
                            // Consent can remain open indefinitely. Measure lack of video
                            // only after ReplayKit has actually completed starting.
                            self.queue.asyncAfter(deadline: .now()+30) { [weak self] in
                                guard let self,self.active,self.generation==started,self.encodedFrames+self.rawFrames==0 else { return }
                                let message=self.capturedFrames==0 ? "Capture started but iOS supplied no video frames." : "iOS supplied video, but its encoder produced no frames."
                                self.record(["state":"no-video-output","error":message]);self.show(message);self.stop()
                            }
                        }
                    }
                })
            }
        }
    }
    func stop() {
        DispatchQueue.main.async {
            if RPScreenRecorder.shared().isRecording {
                RPScreenRecorder.shared().stopCapture { _ in self.queue.async { self.finish(); self.show("App mirroring stopped.") } }
            } else { self.queue.async { self.finish() } }
        }
    }
    private func finish() {
        active = false; encoderGeneration = UUID(); listener?.cancel(); listener = nil; disconnect()
        if let encoder { VTCompressionSessionCompleteFrames(encoder, untilPresentationTimeStamp: .invalid); VTCompressionSessionInvalidate(encoder) }
        encoder = nil; encoderToken=nil; size = .zero; key = Data()
        DispatchQueue.main.async { self.running = false; self.pairingKey = "" }
    }
    private func disconnect() {
        connection?.cancel(); connection = nil; txKey = nil; rxKey = nil; busy = false
        pendingVideo=nil
        sequence = 0; incomingSequence = 0; forceKeyframe = true; needsSync = true
    }
    private func accept(_ peer: NWConnection) {
        guard active, connection == nil else { peer.cancel(); return }
        connection = peer
        let current = generation
        peer.stateUpdateHandler = { [weak self, weak peer] state in
            guard let self, let peer, self.connection === peer else { return }
            if case .ready = state { self.handshake(peer) }
            if case .failed = state { self.disconnect() }
            if case .cancelled = state { self.disconnect() }
        }
        peer.start(queue: queue)
        queue.asyncAfter(deadline: .now()+10) { [weak self, weak peer] in
            guard let self, let peer, self.generation == current, self.connection === peer, self.txKey == nil else { return }; self.disconnect()
        }
    }
    private func read(_ peer: NWConnection, _ count: Int, _ done: @escaping (Data) -> Void) {
        peer.receive(minimumIncompleteLength: count, maximumLength: count) { [weak self] data, _, complete, error in
            guard let self, self.connection === peer else { return }
            guard error == nil, !complete, let data, data.count == count else { self.disconnect(); return }
            done(data)
        }
    }
    private func handshake(_ peer: NWConnection) {
        read(peer, 40) { [weak self] hello in
            guard let self, hello.prefix(8) == Data("AZPC0001".utf8) else { self?.disconnect(); return }
            let nonce = SymmetricKey(size: .bits256).withUnsafeBytes { Data($0) }
            let transcript = hello + nonce
            let secret = SymmetricKey(data: self.key)
            let proof = Data(HMAC<SHA512>.authenticationCode(for: transcript + Data([80]), using: secret))
            peer.send(content: nonce + proof, completion: .contentProcessed { [weak self] error in
                guard let self, self.connection === peer, error == nil else { self?.disconnect(); return }
                self.read(peer, 64) { received in
                    guard HMAC<SHA512>.isValidAuthenticationCode(received, authenticating: transcript + Data([67]), using: secret) else { self.disconnect(); return }
                    self.txKey = HKDF<SHA512>.deriveKey(inputKeyMaterial: secret, salt: transcript, info: Data("AZPC PC to CE v1".utf8), outputByteCount: 32)
                    self.rxKey = HKDF<SHA512>.deriveKey(inputKeyMaterial: secret, salt: transcript, info: Data("AZPC CE to PC v1".utf8), outputByteCount: 32)
                    self.forceKeyframe = true; self.sequence = 0; self.incomingSequence = 0
                    self.show("Authenticated receiver connected. Streaming app video.")
                    self.watchClose(peer)
                    self.heartbeat(peer)
                }
            })
        }
    }
    private func heartbeat(_ peer: NWConnection) {
        queue.asyncAfter(deadline:.now()+1) { [weak self,weak peer] in
            guard let self,let peer,self.active,self.connection === peer,self.txKey != nil else { return }
            if !self.busy {
                do {
                    let wire=try self.envelope(Data());self.busy=true
                    peer.send(content:wire,completion:.contentProcessed { [weak self] error in
                        guard let self,self.connection === peer else { return };self.busy=false
                        if error != nil { self.disconnect() } else { self.drainVideo() }
                    })
                } catch { self.disconnect();return }
            }
            self.heartbeat(peer)
        }
    }
    private func drainVideo() {
        guard active,!busy,let sample=pendingVideo else { return }
        pendingVideo=nil;lastTime = -Double.infinity;video(sample)
    }
    // Receiver can send an encrypted empty record as a stop request. Every other
    // inbound body is refused; mirroring never injects input into the iPhone.
    private func watchClose(_ peer: NWConnection) {
        read(peer, 12) { [weak self] header in
            guard let self else { return }
            let b = Array(header); let n = Int(UInt32(littleEndian: b.withUnsafeBytes { $0.loadUnaligned(as: UInt32.self) }))
            let sequence = UInt64(littleEndian: b.withUnsafeBytes { $0.loadUnaligned(fromByteOffset: 4, as: UInt64.self) })
            guard n == 0, sequence == self.incomingSequence, let key = self.rxKey else { self.disconnect(); return }
            self.read(peer, 16) { tag in
                do {
                    let nonce = try ChaChaPoly.Nonce(data: Data(repeating:0,count:4)+header.suffix(8))
                    let box = try ChaChaPoly.SealedBox(nonce: nonce, ciphertext: Data(), tag: tag)
                    _ = try ChaChaPoly.open(box, using:key, authenticating:header)
                    self.stop()
                } catch { self.disconnect() }
            }
        }
    }
    private func le<T: FixedWidthInteger>(_ value: T) -> Data { var v=value.littleEndian; return withUnsafeBytes(of:&v) { Data($0) } }
    private func envelope(_ body: Data) throws -> Data {
        guard body.count <= 32768, sequence < UInt64.max, let key = txKey else { throw NSError(domain:"AzeraMirror",code:1) }
        let header = le(UInt32(body.count)) + le(sequence)
        let nonce = try ChaChaPoly.Nonce(data: Data(repeating:0,count:4)+le(sequence))
        let box = try ChaChaPoly.seal(body, using:key, nonce:nonce, authenticating:header)
        sequence += 1; return header + box.ciphertext + box.tag
    }
    private func video(_ sample: CMSampleBuffer) {
        let now = ProcessInfo.processInfo.systemUptime
        guard now.isFinite, now-lastTime >= 0.12, let source=CMSampleBufferGetImageBuffer(sample) else { return }
        if connection == nil && diagnosticFrames>=6 { return }
        if busy { pendingVideo=sample;forceKeyframe=true; needsSync=true; return }
        lastTime=now
        let sw=CVPixelBufferGetWidth(source), sh=CVPixelBufferGetHeight(source)
        guard sw>0,sh>0 else { record(["state":"invalid-video-size"]);return }
        let scale=min(800.0/Double(sw),480.0/Double(sh),1.0)
        // The CE decoder rejects SPS cropping: encode complete 16-pixel blocks.
        let w=max(16,Int(Double(sw)*scale)/16*16), h=max(16,Int(Double(sh)*scale)/16*16)
        if useRGB565 { rawVideo(source,width:w,height:h);return }
        if encoder != nil && size != CGSize(width:w,height:h) { VTCompressionSessionInvalidate(encoder!); encoder=nil; encoderGeneration=UUID(); forceKeyframe=true; needsSync=true }
        if encoder == nil {
            size=CGSize(width:w,height:h)
            let token=MirrorEncoderToken(self,encoderGeneration); encoderToken=token
            let callback: VTCompressionOutputCallback = { ref,_,status,_,sample in
                guard let ref else { return }
                let token=Unmanaged<MirrorEncoderToken>.fromOpaque(ref).takeUnretainedValue()
                guard let owner=token.owner else { return }
                owner.queue.async {
                    guard owner.active && owner.encoderGeneration == token.generation else { return }
                    if let sample { owner.encoded(sample,status:status) }
                    else { owner.record(["state":"encoder-callback-error","status":status]) }
                }
            }
            let result=VTCompressionSessionCreate(allocator:nil,width:Int32(w),height:Int32(h),codecType:kCMVideoCodecType_H264,encoderSpecification:nil,imageBufferAttributes:nil,compressedDataAllocator:nil,outputCallback:callback,refcon:Unmanaged.passUnretained(token).toOpaque(),compressionSessionOut:&encoder)
            guard result == noErr, let encoder else { record(["state":"encoder-unavailable","status":result]);show("H.264 encoder unavailable (\(result)).");stop();return }
            VTSessionSetProperty(encoder,key:kVTCompressionPropertyKey_RealTime,value:kCFBooleanTrue)
            VTSessionSetProperty(encoder,key:kVTCompressionPropertyKey_AllowFrameReordering,value:kCFBooleanFalse)
            VTSessionSetProperty(encoder,key:kVTCompressionPropertyKey_ProfileLevel,value:kVTProfileLevel_H264_Baseline_3_1)
            VTSessionSetProperty(encoder,key:kVTCompressionPropertyKey_AverageBitRate,value:500000 as CFNumber)
            VTSessionSetProperty(encoder,key:kVTCompressionPropertyKey_ExpectedFrameRate,value:8 as CFNumber)
            VTSessionSetProperty(encoder,key:kVTCompressionPropertyKey_MaxKeyFrameInterval,value:16 as CFNumber)
            VTCompressionSessionPrepareToEncodeFrames(encoder)
        }
        guard let encoder else { return }
        var buffer: CVPixelBuffer?
        let attrs=[kCVPixelBufferIOSurfacePropertiesKey:[:]] as CFDictionary
        guard CVPixelBufferCreate(kCFAllocatorDefault,w,h,kCVPixelFormatType_32BGRA,attrs,&buffer)==kCVReturnSuccess, let buffer else { return }
        let image=CIImage(cvPixelBuffer:source).transformed(by:CGAffineTransform(scaleX:Double(w)/Double(sw),y:Double(h)/Double(sh)))
        context.render(image,to:buffer)
        let properties=forceKeyframe ? [kVTEncodeFrameOptionKey_ForceKeyFrame:true] as CFDictionary : nil
        forceKeyframe=false;frameIndex += 1
        let result=VTCompressionSessionEncodeFrame(encoder,imageBuffer:buffer,presentationTimeStamp:CMTime(value:frameIndex,timescale:8),duration:CMTime(value:1,timescale:8),frameProperties:properties,sourceFrameRefcon:nil,infoFlagsOut:nil)
        submittedFrames += 1
        if result != noErr { forceKeyframe=true;record(["state":"encode-error","status":result]) }
    }
    private func rawVideo(_ source: CVPixelBuffer, width: Int, height: Int) {
        size=CGSize(width:width,height:height)
        let sw=CVPixelBufferGetWidth(source),sh=CVPixelBufferGetHeight(source)
        let image=CIImage(cvPixelBuffer:source).transformed(by:CGAffineTransform(scaleX:Double(width)/Double(sw),y:Double(height)/Double(sh)))
        var rgba=[UInt8](repeating:0,count:width*height*4)
        rgba.withUnsafeMutableBytes { bytes in
            context.render(image,toBitmap:bytes.baseAddress!,rowBytes:width*4,bounds:CGRect(x:0,y:0,width:width,height:height),format:.BGRA8,colorSpace:CGColorSpaceCreateDeviceRGB())
        }
        var pixels=Data(count:width*height*2)
        pixels.withUnsafeMutableBytes { raw in
            let out=raw.bindMemory(to:UInt8.self)
            // render(toBitmap:) returns top-down rows for this capture buffer.
            for y in 0..<height { for x in 0..<width {
                let at=(y*width+x)*4
                let value=(UInt16(rgba[at+2]>>3)<<11)|(UInt16(rgba[at+1]>>2)<<5)|UInt16(rgba[at]>>3)
                let dest=(y*width+x)*2;out[dest]=UInt8(value&255);out[dest+1]=UInt8(value>>8)
            } }
        }
        rawFrames += 1
        if diagnosticFrames<6,let directory=diagnosticDirectory {
            diagnosticFrames += 1
            try? pixels.write(to:directory.appendingPathComponent("rgb565-\(diagnosticFrames).bin"),options:.atomic)
            record(["state":"raw-frame","frames":diagnosticFrames,"width":width,"height":height,"format":"RGB565LE","syntheticFrames":false])
        }
        guard let peer=connection,txKey != nil,!busy else { return }
        do {
            let stamp=le(UInt64(ProcessInfo.processInfo.systemUptime*1000000));var wire=Data()
            for offset in stride(from:0,to:pixels.count,by:32700) {
                let body=le(UInt32(3))+le(UInt32(width))+le(UInt32(height))+stamp+le(UInt32(offset))+pixels.subdata(in:offset..<min(offset+32700,pixels.count))
                wire += try envelope(body)
            }
            busy=true
            peer.send(content:wire,completion:.contentProcessed { [weak self] error in
                guard let self,self.connection === peer else { return };self.busy=false
                if error != nil { self.disconnect() } else { self.drainVideo() }
            })
        } catch { disconnect() }
    }
    private func encoded(_ sample: CMSampleBuffer, status: OSStatus) {
        guard status==noErr,let block=CMSampleBufferGetDataBuffer(sample),let format=CMSampleBufferGetFormatDescription(sample) else { return }
        encodedFrames += 1
        let attachments=CMSampleBufferGetSampleAttachmentsArray(sample,createIfNecessary:false) as? [[CFString:Any]]
        let sync=(attachments?.first?[kCMSampleAttachmentKey_NotSync] as? Bool) != true
        var sps:UnsafePointer<UInt8>?,pps:UnsafePointer<UInt8>?,sn=0,pn=0,count=0,nal:Int32=0
        guard CMVideoFormatDescriptionGetH264ParameterSetAtIndex(format,parameterSetIndex:0,parameterSetPointerOut:&sps,parameterSetSizeOut:&sn,parameterSetCountOut:&count,nalUnitHeaderLengthOut:&nal)==noErr,
              CMVideoFormatDescriptionGetH264ParameterSetAtIndex(format,parameterSetIndex:1,parameterSetPointerOut:&pps,parameterSetSizeOut:&pn,parameterSetCountOut:nil,nalUnitHeaderLengthOut:nil)==noErr,
              let sps,let pps,sn>=4,sn<65536,pn>0,pn<65536,nal==4 else { return }
        let s=Data(bytes:sps,count:sn),p=Data(bytes:pps,count:pn)
        var config=Data([1,s[1],s[2],s[3],255,225,UInt8(sn>>8),UInt8(sn&255)])
        config += s;config += Data([1,UInt8(pn>>8),UInt8(pn&255)]);config += p
        let length=CMBlockBufferGetDataLength(block)
        guard length>0,length<=32740 else { forceKeyframe=true;needsSync=true;return }
        var frame=Data(count:length)
        let copied=frame.withUnsafeMutableBytes { CMBlockBufferCopyDataBytes(block,atOffset:0,dataLength:length,destination:$0.baseAddress!) }
        guard copied==noErr else { return }
        if diagnosticFrames<6, let directory=diagnosticDirectory {
            if diagnosticFrames==0 { try? config.write(to:directory.appendingPathComponent("config.bin"),options:.atomic) }
            diagnosticFrames += 1;try? frame.write(to:directory.appendingPathComponent("frame-\(diagnosticFrames).bin"),options:.atomic)
            record(["state":"encoded","frames":diagnosticFrames,"width":Int(size.width),"height":Int(size.height),"profile":"H264 Baseline","appOnly":true,"syntheticFrames":false])
        }
        guard let peer=connection,txKey != nil else { forceKeyframe=true;needsSync=true;return }
        guard !busy else { forceKeyframe=true;needsSync=true;return }
        guard sync || !needsSync else { forceKeyframe=true;return }
        do {
            let stamp=le(UInt64(ProcessInfo.processInfo.systemUptime*1000000))
            func body(_ type:UInt32,_ payload:Data)->Data { self.le(type)+self.le(UInt32(self.size.width))+self.le(UInt32(self.size.height))+stamp+payload }
            var wire=Data()
            if sync { wire += try envelope(body(1,config)) }
            wire += try envelope(body(2,frame));busy=true;needsSync=false
            peer.send(content:wire,completion:.contentProcessed { [weak self] error in
                guard let self,self.connection === peer else { return };self.busy=false
                if error != nil { self.disconnect() } else { self.drainVideo() }
            })
        } catch { disconnect() }
    }
}
