import Foundation

// Serial owner of a bounded disk snapshot and stop-and-wait transfer state.
// A bridge write is not a file receipt. Only the receiver's final R/0 confirms it.
final class AzeraFileSender {
    var onSend: ((String) -> Void)?
    var onStatus: ((String, Bool) -> Void)?
    private let queue = DispatchQueue(label: "local.azera.file-sender")
    private var id: UInt32 = 0, size: UInt32 = 0, offset: UInt32 = 0, expected: UInt32 = 0
    private var phase = "idle", lastMessage: String?
    private var snapshot: URL?, input: FileHandle?, timer: DispatchSourceTimer?
    private func status(_ text: String) {
        let busy = id != 0
        DispatchQueue.main.async { [weak self] in self?.onStatus?(text, busy) }
    }
    private func send(_ text: String) {
        lastMessage = text; timer?.cancel()
        DispatchQueue.main.async { [weak self] in self?.onSend?(text) }
        let t = DispatchSource.makeTimerSource(queue: queue)
        t.schedule(deadline: .now() + 15)
        t.setEventHandler { [weak self] in self?.status("No file acknowledgement. Retry or cancel.") }
        t.resume(); timer = t
    }
    private func clean() {
        timer?.cancel(); timer = nil
        try? input?.close(); input = nil
        if let snapshot { try? FileManager.default.removeItem(at: snapshot) }
        snapshot = nil; id = 0; phase = "idle"; lastMessage = nil
    }
    private static func hex(_ value: UInt32) -> String { String(format: "%08X", value) }
    private static func crc(_ current: UInt32, _ data: Data) -> UInt32 {
        var c = current
        for b in data { c ^= UInt32(b); for _ in 0..<8 { c = (c >> 1) ^ ((c & 1) != 0 ? 0xedb88320 : 0) } }
        return c
    }
    static func validName(_ name: String) -> Bool {
        let b = Array(name.utf8)
        func letter(_ c: UInt8) -> Bool { (65...90).contains(c) || (97...122).contains(c) || (48...57).contains(c) }
        return !b.isEmpty && b.count <= 64 && letter(b[0]) && b.last != 32 && b.last != 46 &&
            b.allSatisfy { letter($0) || [46, 95, 45, 32].contains($0) }
    }
    func start(_ url: URL) {
        queue.async { [weak self] in
            guard let self else { return }
            guard self.id == 0 else { self.status("Finish or cancel the current transfer first."); return }
            guard Self.validName(url.lastPathComponent) else { self.status("Use a filename of up to 64 letters, numbers, spaces, dots, - or _."); return }
            self.id = UInt32.random(in: 1...UInt32.max); self.phase = "preparing"; self.status("Preparing file...")
            #if os(iOS)
            let scoped = url.startAccessingSecurityScopedResource()
            defer { if scoped { url.stopAccessingSecurityScopedResource() } }
            #endif
            do {
                let destination = FileManager.default.temporaryDirectory.appendingPathComponent(UUID().uuidString + ".azsend")
                guard !FileManager.default.fileExists(atPath: destination.path), FileManager.default.createFile(atPath: destination.path, contents: nil) else { throw CocoaError(.fileWriteUnknown) }
                self.snapshot = destination
                let source = try FileHandle(forReadingFrom: url)
                defer { try? source.close() }
                let out = try FileHandle(forWritingTo: destination)
                defer { try? out.close() }
                var total: UInt32 = 0, crc: UInt32 = 0xffffffff
                while let data = try source.read(upToCount: 65536), !data.isEmpty {
                    guard data.count <= 64 * 1024 * 1024 - Int(total) else { throw CocoaError(.fileReadTooLarge) }
                    try out.write(contentsOf: data); total += UInt32(data.count); crc = Self.crc(crc, data)
                }
                try out.synchronize(); try out.close()
                self.input = try FileHandle(forReadingFrom: destination)
                self.size = total; self.offset = 0; self.expected = 0; self.phase = "begin"
                self.send("AZF1 B \(Self.hex(self.id)) \(Self.hex(total)) \(Self.hex(~crc)) \(url.lastPathComponent)")
                self.status("Waiting for the headunit to accept the file.")
            } catch { self.clean(); self.status("Cannot prepare file: \(error.localizedDescription)") }
        }
    }
    private func next() throws {
        if offset == size { phase = "end"; send("AZF1 E \(Self.hex(id))"); status("Verifying and saving on the headunit..."); return }
        guard let input else { throw CocoaError(.fileReadUnknown) }
        try input.seek(toOffset: UInt64(offset))
        let count = min(64, Int(size - offset))
        guard let data = try input.read(upToCount: count), data.count == count else { throw CocoaError(.fileReadCorruptFile) }
        expected = offset + UInt32(count); phase = "data"
        let bytes = data.map { String(format: "%02X", $0) }.joined()
        send("AZF1 D \(Self.hex(id)) \(Self.hex(offset)) \(bytes)")
        status("Sending: \(offset) / \(size) bytes acknowledged")
    }
    func receive(_ text: String) {
        queue.async { [weak self] in
            guard let self, self.id != 0 else { return }
            let p = text.split(separator: " ", omittingEmptySubsequences: false)
            guard p.count == 4, p[0] == "AZF1", p[2].count == 8, p[3].count == 8,
                  let id = UInt32(p[2], radix: 16), id == self.id, let value = UInt32(p[3], radix: 16) else { return }
            if p[1] == "R" {
                let confirmed = value == 0 && self.phase == "end" && self.offset == self.size
                let message = confirmed ? "File verified and saved on the headunit." : "Transfer rejected or completion unverified (code \(value))."
                self.clean(); self.status(message); return
            }
            guard p[1] == "A", self.phase == "begin" || self.phase == "data" else { return }
            if value < self.offset { return }
            if self.phase == "data" && value == self.offset { return }
            guard value == self.expected else { self.send("AZF1 C \(Self.hex(self.id))"); self.clean(); self.status("Headunit offset mismatch; transfer stopped."); return }
            self.offset = value; self.timer?.cancel()
            do { try self.next() } catch { self.send("AZF1 C \(Self.hex(self.id))"); self.clean(); self.status("File read failed; transfer stopped.") }
        }
    }
    func retry() { queue.async { [weak self] in if let self, let text = self.lastMessage { self.send(text); self.status("Retrying the same file message.") } } }
    func cancel(sendCancel: Bool = true) {
        queue.async { [weak self] in
            guard let self, self.id != 0 else { return }
            let finishing = self.phase == "end"
            if sendCancel { self.send("AZF1 C \(Self.hex(self.id))") }
            self.clean(); self.status(finishing ? "Stopped; final save was not confirmed." : "Transfer stopped.")
        }
    }
}
