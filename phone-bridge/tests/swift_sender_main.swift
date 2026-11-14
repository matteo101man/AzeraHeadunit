import Foundation
import Glibc

if CommandLine.arguments.last == "wire-tests" { runBridgeWireTests(); _exit(0) }
let sender = AzeraFileSender()
let framed = CommandLine.arguments.last == "framed"
var wireSequence: UInt16 = 65530
sender.onSend = { text in
    if framed {
        for frame in BridgeWire.frames(kind: 3, bytes: Array(text.utf8), sequence: &wireSequence) {
            print(frame.map { String(format: "%02X", $0) }.joined())
        }
    } else { print(text) }
    fflush(stdout)
}
sender.onStatus = { text, busy in
    if !busy {
        fputs(text + "\n", stderr)
        fflush(stderr)
        // The stdin reader may own libc's input lock. Avoid exit() trying to
        // flush that stream while the test peer is still holding stdin open.
        _exit(text == "File verified and saved on the headunit." ? 0 : 2)
    }
}
Thread.detachNewThread {
    var inbox = BridgeInbox()
    while let line = readLine() {
        if !framed { sender.receive(line); continue }
        guard line.count == 40 else { _exit(4) }
        var frame: [UInt8] = []
        var index = line.startIndex
        while index != line.endIndex {
            let next = line.index(index, offsetBy: 2)
            guard let byte = UInt8(line[index..<next], radix: 16) else { _exit(4) }
            frame.append(byte); index = next
        }
        do { if let message = try inbox.push(frame) { guard message.kind == 3 else { _exit(4) }; sender.receive(message.text) } }
        catch { _exit(4) }
    }
}
DispatchQueue.main.asyncAfter(deadline: .now() + 45) { _exit(3) }
sender.start(URL(fileURLWithPath: CommandLine.arguments[1]))
dispatchMain()
