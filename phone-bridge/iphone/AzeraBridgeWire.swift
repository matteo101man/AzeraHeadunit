import Foundation

enum BridgeWire {
    static func crc(_ bytes: [UInt8]) -> UInt32 {
        var c: UInt32 = 0xffff_ffff
        for b in bytes { c ^= UInt32(b); for _ in 0..<8 { c = (c >> 1) ^ ((c & 1) != 0 ? 0xedb8_8320 : 0) } }
        return ~c
    }
    static func valid(_ f: [UInt8]) -> Bool {
        guard f.count == 20, f[0] == 65, f[1] == 90, f[2] == 1,
              (1...4).contains(f[3]), f[6] <= 8, f[7] & 0xfc == 0,
              f[6] != 0 || f[7] == 3 else { return false }
        guard f[(8 + Int(f[6]))..<16].allSatisfy({ $0 == 0 }) else { return false }
        let checksum = UInt32(f[16]) | UInt32(f[17]) << 8 | UInt32(f[18]) << 16 | UInt32(f[19]) << 24
        return checksum == crc(Array(f.prefix(16)))
    }
    static func sequence(_ f: [UInt8]) -> UInt16 { UInt16(f[4]) | UInt16(f[5]) << 8 }
    static func frames(kind: UInt8, bytes: [UInt8], sequence: inout UInt16) -> [Data] {
        guard bytes.count <= 192, (1...4).contains(kind) else { return [] }
        var out: [Data] = []; var offset = 0
        repeat {
            let count = min(8, bytes.count - offset)
            var f = [UInt8](repeating: 0, count: 20)
            f[0] = 65; f[1] = 90; f[2] = 1; f[3] = kind
            f[4] = UInt8(truncatingIfNeeded: sequence); f[5] = UInt8(sequence >> 8)
            f[6] = UInt8(count); f[7] = (offset == 0 ? 1 : 0) | (offset + count == bytes.count ? 2 : 0)
            if count > 0 { f.replaceSubrange(8..<(8 + count), with: bytes[offset..<(offset + count)]) }
            let c = crc(Array(f.prefix(16)))
            for i in 0..<4 { f[16 + i] = UInt8(truncatingIfNeeded: c >> (8 * i)) }
            out.append(Data(f)); sequence &+= 1; offset += count
        } while offset < bytes.count
        return out
    }
}

enum BridgeWireError: Error { case frame, sequence, utf8 }
struct BridgeMessage { let kind: UInt8; let text: String }

// The BLE adapter ACKs only frames accepted here. An exact retry is harmless;
// a changed retry, gap or reordered fragment cannot deliver a second message.
// Reset this value whenever the BLE session changes.
struct BridgeInbox {
    private var last: [UInt8]?
    private var bytes: [UInt8] = []
    private var kind: UInt8 = 0
    private var active = false
    mutating func push(_ frame: [UInt8]) throws -> BridgeMessage? {
        guard BridgeWire.valid(frame) else { self = BridgeInbox(); throw BridgeWireError.frame }
        let sequence = BridgeWire.sequence(frame)
        if let last {
            if frame == last { return nil }
            guard sequence == BridgeWire.sequence(last) &+ 1 else { self = BridgeInbox(); throw BridgeWireError.sequence }
        }
        if frame[7] & 1 != 0 { bytes = []; kind = frame[3]; active = true }
        guard active, kind == frame[3], bytes.count + Int(frame[6]) <= 192 else {
            self = BridgeInbox(); throw BridgeWireError.sequence
        }
        bytes += frame[8..<(8 + Int(frame[6]))]
        last = frame
        if frame[7] & 2 == 0 { return nil }
        active = false
        guard let text = String(bytes: bytes, encoding: .utf8) else { self = BridgeInbox(); throw BridgeWireError.utf8 }
        return BridgeMessage(kind: kind, text: text)
    }
}
