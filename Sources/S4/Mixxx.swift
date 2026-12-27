import AppKit

/// Puts the mapping, with the learned numbers in it, in the folder where Mixxx looks for the user's own mappings.
@MainActor enum Mixxx {
    static let home = FileManager.default.homeDirectoryForCurrentUser
    static let places = [home.appending(path: "Library/Containers/org.mixxx.mixxx/Data/Library/Application Support/Mixxx"), home.appending(path: "Library/Application Support/Mixxx")]
    static func script(_ known: [String: Int], _ turns: [String: [Int]]) -> String? { func j(_ v: Any) -> String { (try? JSONSerialization.data(withJSONObject: v, options: .sortedKeys)).flatMap { String(data: $0, encoding: .utf8) } ?? "{}" }
        guard let u = Bundle.main.url(forResource: "S4-MK1", withExtension: "js"), let s = try? String(contentsOf: u, encoding: .utf8) else { return nil }; return s.replacingOccurrences(of: "/*KEYS*/{}/*KEYS*/", with: j(known)).replacingOccurrences(of: "/*TURNS*/{}/*TURNS*/", with: j(turns)) }
    /// A newer app brings its newer mapping along, where the user put it before; macOS may refuse, then the button does it.
    static func refresh(_ known: [String: Int], _ turns: [String: [Int]]) { guard let p = UserDefaults.standard.string(forKey: "mixxx"), let js = script(known, turns) else { return }; let u = URL(fileURLWithPath: p).appending(path: "S4-MK1.js"); if (try? String(contentsOf: u, encoding: .utf8)) == js { return }; do { try Data(js.utf8).write(to: u); Model.log("mixxx: mapping renewed") } catch { Model.log("mixxx: not renewed, \(error.localizedDescription)") } }
    /// What to tell the user.
    static func put(_ known: [String: Int], _ turns: [String: [Int]]) -> String { guard let js = script(known, turns), let x = Bundle.main.url(forResource: "S4-MK1.midi", withExtension: "xml"), let xml = try? Data(contentsOf: x) else { return "This app misses the Mixxx files. Build it again." }
        guard let p = places.first(where: { FileManager.default.fileExists(atPath: $0.path) }) else { return "No Mixxx found. Open Mixxx once, then try again." }
        let d = p.appending(path: "controllers"), done = "Done. Restart Mixxx, then once: Settings, Controllers, Traktor Kontrol S4, switch it on."
        func write(_ to: URL) -> Bool { do { try Data(js.utf8).write(to: to.appending(path: "S4-MK1.js")); try xml.write(to: to.appending(path: "S4-MK1.midi.xml")); Model.log("mixxx: written to \(to.path)"); if to.path.contains("/Mixxx/") { UserDefaults.standard.set(to.path, forKey: "mixxx") }; return true } catch { Model.log("mixxx: \(error.localizedDescription)"); return false } }
        try? FileManager.default.createDirectory(at: d, withIntermediateDirectories: true); if write(d) { return done }
        // macOS keeps other apps out of the folder of Mixxx, until the user points at it
        let o = NSOpenPanel(); o.canChooseDirectories = true; o.canChooseFiles = false; o.directoryURL = d; o.message = "macOS protects the folder of Mixxx. This is the right folder: click Allow."; o.prompt = "Allow"
        guard o.runModal() == .OK, let u = o.url else { return "Not done: the folder of Mixxx was not chosen." }; if write(u.lastPathComponent == "Mixxx" ? u.appending(path: "controllers") : u) { return done }
        // still not: the user drags them there
        let t = home.appending(path: "Downloads/S4 for Mixxx"); try? FileManager.default.createDirectory(at: t, withIntermediateDirectories: true); guard write(t) else { return "macOS did not allow it." }
        NSWorkspace.shared.activateFileViewerSelecting([t.appending(path: "S4-MK1.js"), t.appending(path: "S4-MK1.midi.xml")]); return "Last step by hand: in Mixxx, Settings, Controllers, Open User Mapping Folder, and drag these two files into it." } }
