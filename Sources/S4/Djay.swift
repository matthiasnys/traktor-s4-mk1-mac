import AppKit
import CS4

/// djay installs a mapping by itself when it opens one; it plays on the ports "S4 for djay" (decks.c).
@MainActor enum Djay {
    static let ids = ["com.algoriddim.djay-iphone-free", "com.algoriddim.djay-pro-mac"]; private static var was = false
    static func put() -> String { guard let f = Bundle.main.url(forResource: "Traktor Kontrol S4 MK1", withExtension: "djayMidiMapping") else { return "This app misses the djay file. Build it again." }
        guard let a = NSWorkspace.shared.urlForApplication(toOpen: f) ?? ids.lazy.compactMap({ NSWorkspace.shared.urlForApplication(withBundleIdentifier: $0) }).first else { return "No djay found. Install djay Pro, then try again." }
        NSWorkspace.shared.open([f], withApplicationAt: a, configuration: NSWorkspace.OpenConfiguration()) { _, e in if let e { Task { @MainActor in Model.log("djay: \(e.localizedDescription)") } } }; return "djay asks to install it: say yes. It then belongs to \u{201C}S4 for djay\u{201D} in djay\u{2019}s MIDI settings." }
    /// The lights go off when djay closes; it does not do that itself.
    static func watch() { let on = NSWorkspace.shared.runningApplications.contains { ids.contains($0.bundleIdentifier ?? "") }; if was, !on { s4_decks_gone() }; was = on } }
