// swift-tools-version: 6.0
import PackageDescription
let package = Package(
    name: "AzeraBridgeLab-Builder",
    platforms: [
        .iOS("16.0"),
    ],
    dependencies: [
        .package(name: "RootPackage", path: "../.."),
    ],
    targets: [
        .executableTarget(
    name: "AzeraBridgeLab-App",
    dependencies: [
        .product(name: "AzeraBridgeLab", package: "RootPackage"),
    ],
    linkerSettings: [
    .unsafeFlags([
        "-Xlinker", "-rpath", "-Xlinker", "@executable_path/Frameworks",
    ]),
]
)
    ]
)
