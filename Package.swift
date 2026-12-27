// swift-tools-version:6.0
import PackageDescription
let package = Package(name: "S4", platforms: [.macOS(.v15)], targets: [
    .target(name: "CS4", cSettings: [.unsafeFlags(["-O2"])], linkerSettings: [.linkedFramework("IOKit"), .linkedFramework("CoreMIDI"), .linkedFramework("CoreFoundation")]),
    .executableTarget(name: "S4", dependencies: ["CS4"], swiftSettings: [.swiftLanguageMode(.v5)])])
