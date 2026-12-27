import SwiftUI

/// Puts the sound card, which travels inside the app, into macOS. macOS asks for the password.
@MainActor final class Installer: ObservableObject { @Published var busy = false; @Published var words = ""
    func install() { guard !busy, let from = Bundle.main.url(forResource: "TraktorS4", withExtension: "driver")?.path else { words = "This app misses the sound card. Download it again."; return }
        busy = true; words = "macOS asks for your password..."; let to = "/Library/Audio/Plug-Ins/HAL/TraktorS4.driver"
        let script = "on run a\nset f to quoted form of item 1 of a\nset t to quoted form of item 2 of a\ndo shell script \"rm -rf \" & t & \" && ditto --noqtn \" & f & \" \" & t & \" && chown -R root:wheel \" & t & \" && killall coreaudiod\" with prompt \"S4 wants to install the sound card Traktor Kontrol S4.\" with administrator privileges\nend run"
        let p = Process(), e = Pipe(); p.executableURL = URL(fileURLWithPath: "/usr/bin/osascript"); p.arguments = ["-e", script, from, to]; p.standardError = e; p.standardOutput = FileHandle.nullDevice
        p.terminationHandler = { p in let said = String(data: e.fileHandleForReading.readDataToEndOfFile(), encoding: .utf8) ?? "", ok = p.terminationStatus == 0; Task { @MainActor in self.busy = false; Model.log("card: " + (ok ? "installed" : said)); self.words = ok ? "Done." : said.contains("-128") ? "Not done: you cancelled." : "That did not work. The reason is in ~/Library/Logs/S4.log." } }
        do { try p.run() } catch { busy = false; words = "That did not work: \(error.localizedDescription)" } } }

struct CardView: View { @StateObject private var i = Installer()
    var body: some View { HStack(alignment: .center) { VStack(alignment: .leading, spacing: 3) { Text("First: the sound card").font(.system(size: 15, weight: .semibold)); Text(i.words.isEmpty ? "Needed once, so Mixxx can play through the S4. All sound on this Mac stops for a second or two." : i.words).font(.system(size: 13)).foregroundStyle(soft) }; Spacer(); Button("Install the sound card") { i.install() }.buttonStyle(Chip(on: true)).disabled(i.busy)
    }.padding(16).frame(maxWidth: .infinity, alignment: .leading).background(card.opacity(0.6), in: RoundedRectangle(cornerRadius: 10)) } }
