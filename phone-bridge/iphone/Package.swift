// swift-tools-version: 6.0
import PackageDescription

let package = Package(
    name: "AzeraBridgeLab",
    platforms: [.iOS(.v16)],
    products: [.library(name: "AzeraBridgeLab", targets: ["AzeraBridgeLab"])],
    targets: [
        .target(
            name: "AzeraBridgeLab",
            path: ".",
            exclude: ["Info.plist", "project.yml", "xtool.yml", "BUILD-LINUX.md"],
            sources: ["AzeraBridgeLab.swift", "AzeraBridgeWire.swift", "AzeraFileSender.swift", "AzeraMicrophoneWire.swift", "AzeraMicrophoneCapture.swift", "AzeraMirrorCapture.swift", "AzeraMusicTranscription.swift"]
        )
    ],
    swiftLanguageModes: [.v5]
)
