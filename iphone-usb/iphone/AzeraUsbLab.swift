import SwiftUI
import Network

// USB transport is supplied by the computer/CE host, not an iOS USB API.
enum PhoneWire {
    static let port = NWEndpoint.Port(rawValue: 32413)!
    static func u16(_ b: [UInt8], _ at: Int) -> Int { Int(b[at]) << 8 | Int(b[at + 1]) }
    static func pong(_ ping: [UInt8], text: String) -> Data? {
        guard ping.count == 12, Array(ping.prefix(4)) == Array("AZP1".utf8),
              ping[4] == 1, ping[5] == 0, u16(ping, 6) == 0 else { return nil }
        let body = Array(text.utf8)
        guard body.count <= 192 else { return nil }
        var header = ping
        header[4] = 2; header[6] = UInt8(body.count >> 8); header[7] = UInt8(body.count & 255)
        return Data(header + body)
    }
}

final class UsbLabServer: ObservableObject {
    @Published var status = "Stopped. Start the listener for a USB host test."
    @Published var listening = false
    @Published var text = "Hello from iPhone 13"
    @Published var requests = 0
    private var listener: NWListener?
    private var connection: NWConnection?
    private var buffered = [UInt8]()
    private var deadline: Timer?
    func start() {
        guard listener == nil else { return }
        let parameters = NWParameters.tcp
        parameters.requiredLocalEndpoint = .hostPort(host: "127.0.0.1", port: PhoneWire.port)
        do {
            let l = try NWListener(using: parameters, on: PhoneWire.port)
            listener = l
            l.stateUpdateHandler = { [weak self, weak l] state in
                guard let self, let l, self.listener === l else { return }
                switch state {
                case .ready: self.listening = true; self.status = "Listening on phone loopback port 32413. USB delivery is not yet confirmed."
                case .failed(let error): self.stop(); self.status = "Listener failed: \(error.localizedDescription)"
                default: break
                }
            }
            l.newConnectionHandler = { [weak self] c in self?.accept(c) }
            l.start(queue: .main)
        } catch { status = "Cannot listen: \(error.localizedDescription)" }
    }
    private func accept(_ c: NWConnection) {
        guard connection == nil else { c.cancel(); return }
        connection = c; buffered = []; status = "Host connection arrived; waiting for valid ping."
        c.stateUpdateHandler = { [weak self, weak c] state in
            guard let self, let c, self.connection === c else { return }
            switch state {
            case .ready: self.receive(c)
            case .failed(let error): self.close(c); self.status = "Connection failed: \(error.localizedDescription)"
            case .cancelled: self.close(c)
            default: break
            }
        }
        deadline = Timer.scheduledTimer(withTimeInterval: 15, repeats: false) { [weak self, weak c] _ in
            guard let self, let c, self.connection === c else { return }
            self.close(c); self.status = "Host request timed out."
        }
        c.start(queue: .main)
    }
    private func receive(_ c: NWConnection) {
        c.receive(minimumIncompleteLength: 1, maximumLength: 256) { [weak self, weak c] data, _, complete, error in
            guard let self, let c, self.connection === c else { return }
            if let error { self.close(c); self.status = "Receive failed: \(error.localizedDescription)"; return }
            if let data { self.buffered += data }
            guard self.buffered.count <= 12 else { self.close(c); self.status = "Rejected oversized request."; return }
            if self.buffered.count == 12 {
                guard let reply = PhoneWire.pong(self.buffered, text: self.text) else {
                    self.close(c); self.status = "Invalid ping or reply text exceeds 192 UTF-8 bytes."; return
                }
                self.buffered = []
                c.send(content: reply, completion: .contentProcessed { [weak self, weak c] error in
                    guard let self, let c, self.connection === c else { return }
                    if let error { self.status = "Reply failed: \(error.localizedDescription)"; self.close(c) }
                    else { self.requests += 1; self.status = "Matching reply sent. Confirm receipt on the host screen."; self.waitForHostClose(c) }
                })
            } else if complete { self.close(c); self.status = "Host closed before a complete ping." }
            else { self.receive(c) }
        }
    }
    private func waitForHostClose(_ c: NWConnection) {
        c.receive(minimumIncompleteLength: 1, maximumLength: 1) { [weak self, weak c] _, _, _, _ in
            guard let self, let c, self.connection === c else { return }
            self.close(c)
        }
    }
    private func close(_ c: NWConnection) {
        guard connection === c else { return }
        connection = nil; deadline?.invalidate(); deadline = nil; buffered = []; c.cancel()
    }
    func stop() {
        if let c = connection { close(c) }
        listener?.cancel(); listener = nil; listening = false; status = "Stopped."
    }
}

@main struct AzeraUsbLabApp: App {
    @StateObject private var server = UsbLabServer()
    @Environment(\.scenePhase) private var scenePhase
    var body: some Scene {
        WindowGroup {
            NavigationStack {
                Form {
                    Section("Direct USB transport test") {
                        Text(server.status)
                        Button("Start listener") { server.start() }.disabled(server.listening)
                        Button("Stop listener") { server.stop() }
                    }
                    Section("Reply text for Azera screen") {
                        TextField("Text", text: $server.text)
                        Text("\(server.text.utf8.count)/192 UTF-8 bytes")
                        Text("Replies sent: \(server.requests)")
                    }
                    Section { Text("Keep this app open and the phone unlocked. A host usbmux implementation is required. The listener binds only to phone loopback; reachability through USB must be tested on your iOS version.") }
                }.navigationTitle("Azera USB Lab")
            }.onChange(of: scenePhase) { phase in if phase != .active { server.stop() } }
        }
    }
}
