import Foundation

enum AzeraMicrophoneWire {
    static let samples = 320
    struct Request { let epoch: UInt32; let ticket: UInt32; let source: UInt32 }
    enum WireError: Error { case malformed }
    static func u32(_ p: [UInt8], _ at: Int) -> UInt32 {
        UInt32(p[at]) | UInt32(p[at+1]) << 8 | UInt32(p[at+2]) << 16 | UInt32(p[at+3]) << 24
    }
    static func request(_ p: [UInt8]) throws -> Request {
        guard p.count == 16, Array(p[0..<4]) == Array("AZQ1".utf8) else { throw WireError.malformed }
        let epoch = u32(p,4), ticket = u32(p,8), source = u32(p,12)
        guard epoch != 0, ticket != 0, source == 2 || source == 3 else { throw WireError.malformed }
        return Request(epoch: epoch, ticket: ticket, source: source)
    }
    static func frame(_ request: Request, sequence: UInt32, pcm: [Int16]) throws -> [UInt8] {
        guard sequence != 0, pcm.count == samples else { throw WireError.malformed }
        var p = Array("AZM1".utf8)
        for n: UInt32 in [request.source,request.epoch,sequence,request.ticket,320,16000,640] {
            for shift in stride(from: 0, to: 32, by: 8) { p.append(UInt8(truncatingIfNeeded: n >> shift)) }
        }
        for sample in pcm { let n = UInt16(bitPattern: sample); p.append(UInt8(truncatingIfNeeded: n)); p.append(UInt8(truncatingIfNeeded: n >> 8)) }
        return p
    }
}
