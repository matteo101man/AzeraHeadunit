import SwiftUI
import UIKit
import CoreBluetooth
import UniformTypeIdentifiers

extension BridgeWire {
    static let service = CBUUID(string: "83F6A100-97A8-4ED7-9DE9-47C8EF236A10")
    static let tx = CBUUID(string: "83F6A100-97A8-4ED7-9DE9-47C8EF236A11")
    static let rx = CBUUID(string: "83F6A100-97A8-4ED7-9DE9-47C8EF236A12")
    static let ack = CBUUID(string: "83F6A100-97A8-4ED7-9DE9-47C8EF236A13")
}

final class BridgeLink: NSObject, ObservableObject, CBCentralManagerDelegate, CBPeripheralDelegate {
    @Published var status = "Press Scan while the bridge pairing window is open."
    @Published var received = "No complete message received"
    @Published var ready = false
    @Published var fileStatus = "Enable receiving on the headunit, then choose a file."
    @Published var fileBusy = false
    let files = AzeraFileSender()
    private var central: CBCentralManager!
    private var peripheral: CBPeripheral?
    private var tx: CBCharacteristic?, rx: CBCharacteristic?, ack: CBCharacteristic?
    private var timer: Timer?
    private var pending: [Data] = []
    private var inFlight = false
    private var operationStarted = Date()
    private var pendingPing: String?
    private var next: UInt16 = 1
    private var inbox = BridgeInbox()
    override init() {
        super.init(); central = CBCentralManager(delegate: self, queue: .main)
        files.onSend = { [weak self] text in self?.send(text: text) }
        files.onStatus = { [weak self] text, busy in self?.fileStatus = text; self?.fileBusy = busy }
    }
    func centralManagerDidUpdateState(_ central: CBCentralManager) {
        if central.state != .poweredOn { clear(); status = bluetoothMessage(central.state) }
        else if peripheral == nil { status = "Bluetooth ready. Press Scan while the bridge pairing window is open." }
    }
    private func bluetoothMessage(_ state: CBManagerState) -> String {
        switch state {
        case .unknown: return "Bluetooth is initializing. Try Scan again when it is ready."
        case .resetting: return "Bluetooth is restarting. Wait, then scan again."
        case .unsupported: return "This device does not expose Bluetooth support."
        case .unauthorized: return "Bluetooth access is denied. Allow it for Azera Bridge Lab in Settings."
        case .poweredOff: return "Bluetooth is off. Turn it on, then scan again."
        case .poweredOn: return "Bluetooth ready."
        @unknown default: return "Bluetooth reported an unknown state."
        }
    }
    func scan() {
        guard central.state == .poweredOn else { status = bluetoothMessage(central.state); return }
        guard peripheral == nil else { status = "Disconnect before scanning again."; return }
        status = "Scanning for Azera Bridge Lab…"
        central.scanForPeripherals(withServices: [BridgeWire.service])
        DispatchQueue.main.asyncAfter(deadline: .now() + 15) { [weak self] in
            guard let self, self.peripheral == nil else { return }
            self.central.stopScan(); self.status = "No bridge found. Press its BOOT button and scan again."
        }
    }
    func centralManager(_ central: CBCentralManager, didDiscover p: CBPeripheral, advertisementData: [String: Any], rssi RSSI: NSNumber) {
        guard peripheral == nil else { return }; central.stopScan(); peripheral = p; p.delegate = self
        status = "Connecting. Pair using the PIN printed by the bridge."; central.connect(p)
    }
    func centralManager(_ central: CBCentralManager, didConnect p: CBPeripheral) { p.discoverServices([BridgeWire.service]) }
    func centralManager(_ central: CBCentralManager, didFailToConnect p: CBPeripheral, error: Error?) { clear(); status = "Connection failed: \(error?.localizedDescription ?? "unknown error")" }
    func centralManager(_ central: CBCentralManager, didDisconnectPeripheral p: CBPeripheral, error: Error?) { clear(); status = "Disconnected. Pending messages were discarded." }
    func peripheral(_ p: CBPeripheral, didDiscoverServices error: Error?) {
        guard error == nil, let s = p.services?.first(where: { $0.uuid == BridgeWire.service }) else { fail("Bridge service missing"); return }
        p.discoverCharacteristics([BridgeWire.tx, BridgeWire.rx, BridgeWire.ack], for: s)
    }
    func peripheral(_ p: CBPeripheral, didDiscoverCharacteristicsFor service: CBService, error: Error?) {
        guard error == nil else { fail("Characteristic discovery failed"); return }
        for c in service.characteristics ?? [] {
            if c.uuid == BridgeWire.tx { tx = c }; if c.uuid == BridgeWire.rx { rx = c }; if c.uuid == BridgeWire.ack { ack = c }
        }
        guard let tx, tx.properties.contains(.write), let rx, rx.properties.contains(.read),
              let ack, ack.properties.contains(.write), p.maximumWriteValueLength(for: .withResponse) >= 20 else { fail("Incompatible bridge characteristics"); return }
        status = "Authenticating; accept the pairing prompt."
        // First protected read proves encrypted/authenticated characteristic access.
        inFlight = true; operationStarted = Date(); p.readValue(for: rx)
        timer = Timer.scheduledTimer(withTimeInterval: 0.2, repeats: true) { [weak self] _ in self?.pump() }
    }
    private func pump() {
        if inFlight && Date().timeIntervalSince(operationStarted) > 45 { fail("Bluetooth operation timed out; reconnect to retry."); return }
        guard ready, !inFlight, let p = peripheral, let tx, let rx else { return }
        inFlight = true; operationStarted = Date()
        if let f = pending.first { p.writeValue(f, for: tx, type: .withResponse) } else { p.readValue(for: rx) }
    }
    func send(kind: UInt8 = 3, text: String) {
        let b = Array(text.utf8)
        guard ready, b.count <= 192, pending.count + max(1, (b.count + 7) / 8) <= 32 else { status = "Not ready, queue full, or text exceeds 192 UTF-8 bytes."; return }
        pending += BridgeWire.frames(kind: kind, bytes: b, sequence: &next)
        if kind == 1 { pendingPing = text }
        status = "Queued for bridge; waiting for delivery."; pump()
    }
    func peripheral(_ p: CBPeripheral, didWriteValueFor c: CBCharacteristic, error: Error?) {
        guard error == nil else { fail("Write rejected: \(error!.localizedDescription)"); return }
        if c.uuid == BridgeWire.tx, !pending.isEmpty { pending.removeFirst(); if pending.isEmpty { status = "Bridge accepted message; CE receipt not yet confirmed." } }
        inFlight = false
        pump()
    }
    func peripheral(_ p: CBPeripheral, didUpdateValueFor c: CBCharacteristic, error: Error?) {
        guard c.uuid == BridgeWire.rx else { return }
        guard error == nil, let value = c.value, value.count == 20 else { fail("Read/authentication failed: \(error?.localizedDescription ?? "wrong frame length")"); return }
        if !ready { ready = true; status = "Secure BLE transport ready. CE connection is tested separately." }
        let f = Array(value)
        if f.allSatisfy({ $0 == 0 }) { inFlight = false; return }
        guard BridgeWire.valid(f), let ack else { fail("Invalid frame from bridge"); return }
        do {
            if let message = try inbox.push(f) {
                received = message.text
                if message.kind == 3 && message.text.hasPrefix("AZF1 ") { files.receive(message.text) }
                if message.kind == 2 && message.text == pendingPing { status = "Round trip confirmed: matching PONG received from CE."; pendingPing = nil }
                else { status = "Complete message received from CE." }
                if message.kind == 1 { send(kind: 2, text: message.text) }
            }
        } catch { fail("Invalid message framing, sequence or UTF-8"); return }
        p.writeValue(Data([f[4], f[5]]), for: ack, type: .withResponse)
    }
    func disconnect() { central.stopScan(); if let p = peripheral { central.cancelPeripheralConnection(p) } else { clear() } }
    private func fail(_ text: String) { status = text; ready = false; timer?.invalidate(); if let p = peripheral { central.cancelPeripheralConnection(p) } }
    private func clear() {
        files.cancel(sendCancel: false)
        timer?.invalidate(); timer = nil; ready = false; peripheral = nil; tx = nil; rx = nil; ack = nil
        pending = []; pendingPing = nil; inFlight = false; next = 1; inbox = BridgeInbox()
    }
}

@main struct AzeraBridgeLabApp: App {
    @StateObject private var bridge = BridgeLink()
    @StateObject private var microphone = AzeraMicrophoneCapture()
    @StateObject private var mirror = AzeraMirrorCapture()
    @Environment(\.scenePhase) private var scenePhase
    @State private var text = "Hello from iPhone 13"
    @State private var choosingFile = false
    var body: some Scene {
        WindowGroup {
            NavigationStack {
                Form {
                    Section("App screen mirroring") {
                        Text(mirror.status)
                        Button("Start app mirroring") { mirror.start() }.disabled(mirror.running)
                        Button("Stop app mirroring") { mirror.stop() }.disabled(!mirror.running)
                        if !mirror.pairingKey.isEmpty {
                            SecureField("Receiver pairing key", text: .constant(mirror.pairingKey)).disabled(true)
                            Button("Copy receiver key") { UIPasteboard.general.string=mirror.pairingKey }
                        }
                        Text("Shares this app's video after iOS capture consent. Whole-screen broadcast and audio are separate features.")
                    }
                    Section("Connection") { Text(bridge.status); Button("Scan for bridge") { bridge.scan() }; Button("Disconnect") { bridge.disconnect() } }
                    Section("Transport test") {
                        Button("Send round-trip ping") { bridge.send(kind: 1, text: UUID().uuidString) }.disabled(!bridge.ready)
                        TextField("Text for Azera screen", text: $text)
                        Button("Send text card") { bridge.send(text: text) }.disabled(!bridge.ready || bridge.fileBusy)
                    }
                    Section("File transfer") {
                        Text(bridge.fileStatus)
                        Button("Choose file to send") { choosingFile = true }.disabled(!bridge.ready || bridge.fileBusy)
                        Button("Retry file message") { bridge.files.retry() }.disabled(!bridge.ready || !bridge.fileBusy)
                        Button("Cancel transfer") { bridge.files.cancel() }.disabled(!bridge.fileBusy)
                    }
                    Section("Microphone preview") {
                        Text(microphone.status)
                        ProgressView(value: microphone.level, total: 32768)
                        Button("Start microphone preview") { microphone.startPreview() }.disabled(microphone.busy)
                        Button("Stop microphone") { microphone.stop() }.disabled(!microphone.busy)
                    }
                    Section("Received from head unit") { Text(bridge.received) }
                    Section { Text("Bench prototype. Keep this app in the foreground. No calendar, location, or vehicle-control access.") }
                }.navigationTitle("Azera Bridge Lab")
                    .fileImporter(isPresented: $choosingFile, allowedContentTypes: [.data]) { result in
                        if case .success(let url) = result { bridge.files.start(url) }
                    }
            }
            .onChange(of: scenePhase) {
                if $0 != .active { microphone.stop() }
                if $0 == .background { mirror.stop() }
            }
            .onChange(of: mirror.running) { UIApplication.shared.isIdleTimerDisabled=$0 }
        }
    }
}
