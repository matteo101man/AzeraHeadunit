import Foundation

func runBridgeWireTests() {
    func require(_ value: Bool, _ label: String) { if !value { fatalError(label) } }
    func sealed(_ input: [UInt8]) -> [UInt8] {
        var frame = input
        let crc = BridgeWire.crc(Array(frame.prefix(16)))
        for i in 0..<4 { frame[16+i] = UInt8(truncatingIfNeeded: crc >> (8*i)) }
        return frame
    }
    func rejected(_ frame: [UInt8], _ label: String) {
        var inbox = BridgeInbox()
        do { _ = try inbox.push(frame); fatalError(label) } catch { }
    }
    var sequence: UInt16 = 65530
    let bytes = Array(String(repeating: "A", count: 192).utf8)
    let frames = BridgeWire.frames(kind: 3, bytes: bytes, sequence: &sequence)
    require(frames.count == 24 && sequence == 18, "192 byte bound and sequence wrap")
    var inbox = BridgeInbox(); var delivered = 0
    for frame in frames {
        require(BridgeWire.valid(Array(frame)), "production frame validates")
        if let message = try! inbox.push(Array(frame)) { require(Array(message.text.utf8) == bytes && message.kind == 3, "assembled payload"); delivered += 1 }
        require(try! inbox.push(Array(frame)) == nil, "exact duplicate does not redeliver")
    }
    require(delivered == 1, "one complete message")
    require(BridgeWire.frames(kind: 3, bytes: bytes+[65], sequence: &sequence).isEmpty, "oversized encode refused")
    require(BridgeWire.frames(kind: 0, bytes: [], sequence: &sequence).isEmpty, "invalid encode kind refused")
    let empty = Array(BridgeWire.frames(kind: 3, bytes: [], sequence: &sequence)[0])
    require(empty[6] == 0 && empty[7] == 3, "empty message encoding")
    var blank = BridgeInbox(); require(try! blank.push(empty)?.text == "", "empty decode")
    let utf8 = "AAAAAAAé"
    var unicode = BridgeInbox();var result: BridgeMessage?
    for frame in BridgeWire.frames(kind: 3, bytes: Array(utf8.utf8), sequence: &sequence) { result = try! unicode.push(Array(frame)) }
    require(result?.text == utf8, "UTF-8 split across fragments")
    rejected(Array(BridgeWire.frames(kind: 3, bytes: [0xc3], sequence: &sequence)[0]), "invalid UTF-8 rejected")
    let seed = Array(BridgeWire.frames(kind: 3, bytes: [65], sequence: &sequence)[0])
    for (offset,value) in [(0,UInt8(0)),(2,2),(3,5),(6,9),(7,4),(9,1)] {
        var bad=seed;bad[offset]=value;rejected(sealed(bad),"invalid frame field")
    }
    var badCRC=seed;badCRC[16] ^= 1;rejected(badCRC,"CRC mismatch")
    var noStart=seed;noStart[7]=2;rejected(sealed(noStart),"orphan continuation")
    var changed=BridgeInbox();_ = try! changed.push(seed)
    var retry=seed;retry[8]=66
    do { _ = try changed.push(sealed(retry));fatalError("changed same-sequence retry") } catch { }
    var gap=BridgeInbox();_ = try! gap.push(Array(frames[0]))
    do { _ = try gap.push(Array(frames[2]));fatalError("gap") } catch { }
    var ordered=BridgeInbox();_ = try! ordered.push(Array(frames[0]))
    do { _ = try ordered.push(Array(frames[23]));fatalError("reordering") } catch { }
    var long=BridgeInbox()
    for index in 0..<25 {
        var frame=seed;frame[4]=UInt8(index);frame[5]=0;frame[6]=8;frame[7]=index==0 ? 1 : 0
        for i in 8..<16 { frame[i]=65 }
        if index<24 { require(try! long.push(sealed(frame)) == nil,"bounded incomplete message") }
        else { do { _ = try long.push(sealed(frame));fatalError("assembly above 192 bytes") } catch { } }
    }
    print("PASS Swift wire: framing bounds, CRC/padding/fields, sequence wrap, UTF-8, exact/changed retries, gap/reordering, assembly overflow")
    fflush(stdout)
}
