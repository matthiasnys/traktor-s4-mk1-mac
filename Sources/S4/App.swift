import CS4
import SwiftUI

let ink = Color(white: 0.055), card = Color(white: 0.11), line = Color(white: 0.2), soft = Color(white: 0.62), lit = Color(red: 0.55, green: 0.85, blue: 1)
struct Chip: ButtonStyle { var on = false; func makeBody(configuration c: Configuration) -> some View { c.label.font(.system(size: 13, weight: .medium)).lineLimit(1).fixedSize().padding(.horizontal, 13).frame(height: 32).foregroundStyle(on ? .black : .white).background(on ? lit : card).clipShape(RoundedRectangle(cornerRadius: 7)).overlay(RoundedRectangle(cornerRadius: 7).stroke(on ? .clear : line)).opacity(c.isPressed ? 0.6 : 1) } }

@MainActor final class Model: ObservableObject {
    @Published var s = s4_stats(); @Published var last = ""; @Published var sent = [Float](repeating: 0, count: 4); @Published var card = false
    let guide = Guide(), tester = Tester(), deck = Deck3D(); var still: NSImage?; private var ticks = 0, timer: Timer?, busy: NSObjectProtocol?, logged: UInt64 = 0, was: Int32 = -1
    init(live: Bool = true) { guard live else { return }; busy = ProcessInfo.processInfo.beginActivity(options: [.userInitiated, .latencyCritical, .idleSystemSleepDisabled], reason: "The S4 plays sound"); if s4_start() == 0 { last = "This Mac gave no shared memory" }; _ = s4_midi_start(); Mixxx.refresh(guide.known, guide.turns)
        timer = Timer.scheduledTimer(withTimeInterval: 1.0 / 30, repeats: true) { [weak self] _ in MainActor.assumeIsolated { self?.look() } } }
    private func look() { ticks += 1; let seen = NSApp?.windows.contains { $0.isVisible && $0.occlusionState.contains(.visible) } ?? true; if ticks % 4 == 0 { var n = s4_stats(); s4_stats_get(&n); if seen || n.state != s.state || n.bad != s.bad { s = n } }; if seen, ticks % 4 == 0 { sent = [s.outPeak.0, s.outPeak.1, s.outPeak.2, s.outPeak.3]; card = Self.installed }; var e = s4_event(); while s4_event_next(&e) != 0 { tester.event(Int(e.button), e.down != 0, guide.known); if e.down != 0 { last = guide.name(Int(e.button)); guide.pressed(Int(e.button)) } }; guide.beat(); tester.beat(guide.turns); if ticks % 60 == 0 { Djay.watch() }; if tester.on { deck.aim(tester.next.map { Tester.spot($0.id) }, near: false) } else { deck.aim(guide.step?.id) }; if seen, tester.on || guide.on || ticks % 2 == 0 { deck.follow(known: guide.known, turns: guide.turns) }
        if s.state != was || s.bad != logged { Self.log("state \(s.state) \(s.words), hiccups \(s.bad): lost \(s.lost) refused \(s.refused) late \(s.late) alarms \(s.alarms) layout \(s.layout) restarts \(s.restarts) dry \(s.dry), longest wait \(s.worstGap) ms"); was = s.state; logged = s.bad }
        // the meters of the S4 follow what goes to it
        guard !guide.on, !tester.on, s4_midi_taken() == 0 else { return }; for (n, base) in [(0, 97), (1, 89)] { let v = sent[n] <= 0.0005 ? 0 : min(1, max(0, (20 * log10(sent[n]) + 42) / 42)); for k in 0..<7 { s4_light(Int32(base + k), Float(k) / 7 < v ? 25 : 0) } } }
    static var installed: Bool { FileManager.default.fileExists(atPath: "/Library/Audio/Plug-Ins/HAL/TraktorS4.driver") }
    static func log(_ t: String) { let u = FileManager.default.homeDirectoryForCurrentUser.appending(path: "Library/Logs/S4.log"), l = "\(Date().formatted(.iso8601))  \(t)\n"; if let h = try? FileHandle(forWritingTo: u) { h.seekToEndOfFile(); h.write(Data(l.utf8)); try? h.close() } else { try? l.write(to: u, atomically: true, encoding: .utf8) } }
    var running: Bool { s.state == Int32(S4_RUNNING) }
    var status: String { switch Int(s.state) { case Int(S4_RUNNING): "S4 connected"; case Int(S4_BUSY): "Another program is using the S4"; case Int(S4_STARTING): "Starting the S4"; case Int(S4_FAILED): "The S4 does not start (\(s.words))"; default: "Plug in the S4: power and USB" } }
    var time: String { let t = Int(s.seconds); return t < 60 ? "\(t) s" : t < 3600 ? "\(t / 60) min" : "\(t / 3600) h \(t % 3600 / 60) min" } }

/// The two rounds: only one at a time.
struct Steps: View { @ObservedObject var g: Guide; @ObservedObject var t: Tester; let ready: Bool; var body: some View { if !t.on { GuideView(g: g, ready: ready) }; if !g.on { TesterView(t: t, ready: ready) } } }

struct Panel: View { @ObservedObject var m: Model; private let names = ["Main left", "Main right", "Headphone left", "Headphone right"]
    var body: some View { VStack(alignment: .leading, spacing: 16) {
        HStack(alignment: .firstTextBaseline) { Text(m.status).font(.system(size: 24, weight: .bold)); Spacer(); Text(!m.card ? "Sound card not installed yet" : !m.running ? "" : m.s.users > 0 ? "A program is playing" : "Choose Traktor Kontrol S4 in Mixxx or djay").font(.system(size: 13)).foregroundStyle(soft) }
        ZStack { if let i = m.still { Image(nsImage: i).resizable() } else { DeckView(deck: m.deck) } }.frame(width: 996, height: 500).clipShape(RoundedRectangle(cornerRadius: 10))
        if !m.card { CardView() }; Steps(g: m.guide, t: m.tester, ready: m.running)
        HStack(spacing: 12) { ForEach(0..<4, id: \.self) { i in VStack(alignment: .leading, spacing: 10) { HStack { Text("\(i + 1)").font(.system(size: 13).monospacedDigit()).foregroundStyle(soft); Text(names[i]).font(.system(size: 14, weight: .medium)); Spacer(); Button("Beep") { s4_beep(Int32(i), i % 2 == 0 ? 440 : 660, 0.06, 0.5) }.buttonStyle(Chip()).disabled(!m.running) }
            GeometryReader { g in ZStack(alignment: .leading) { Capsule().fill(ink); Capsule().fill(lit).frame(width: g.size.width * CGFloat(m.sent[i] < 0.001 ? 0 : min(1, max(0, (20 * log10(m.sent[i]) + 60) / 60)))) } }.frame(height: 8) }.padding(14).background(card.opacity(0.6), in: RoundedRectangle(cornerRadius: 10)) } }
        HStack(spacing: 22) { fact("Hiccups", m.running ? "\(m.s.bad)" : "-"); fact("Counted for", m.running ? m.time : "-"); fact("Clock", m.s.clock > 0 && m.running ? String(format: "%.1f Hz", m.s.clock) : "-"); fact("Last pressed", m.last.isEmpty ? "-" : m.last); Spacer(); Button("Count from zero") { s4_stats_clear() }.buttonStyle(Chip()).disabled(!m.running) }
    }.padding(22).frame(width: 1040).background(Color.black).foregroundStyle(.white).preferredColorScheme(.dark) }
    func fact(_ t: String, _ v: String) -> some View { VStack(alignment: .leading, spacing: 2) { Text(t).font(.system(size: 11)).foregroundStyle(soft); Text(v).font(.system(size: 15, weight: .semibold).monospacedDigit()) } } }

final class Delegate: NSObject, NSApplicationDelegate { func applicationShouldTerminateAfterLastWindowClosed(_ a: NSApplication) -> Bool { true }; func applicationWillTerminate(_ n: Notification) { s4_stop() }; func applicationDidFinishLaunching(_ n: Notification) { NSApp.activate() } }
struct S4App: App { @NSApplicationDelegateAdaptor(Delegate.self) var delegate; @StateObject var model = Model(); var body: some Scene { Window("S4", id: "s4") { Panel(m: model) }.windowResizability(.contentSize) } }
