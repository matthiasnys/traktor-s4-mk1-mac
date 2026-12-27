import CS4
import SwiftUI

/// The round that learns which button is which: a light blinks, you press it, on to the next.
struct Step { let id: String, say: String, lights: [Int32], turn: Bool
    static let all: [Step] = { var a: [Step] = []; func p(_ id: String, _ say: String, _ l: Int32...) { a.append(Step(id: id, say: "Press " + say, lights: l, turn: false)) }; func t(_ id: String, _ say: String) { a.append(Step(id: id, say: "Turn " + say + " to the right", lights: [], turn: true)) }
        for (d, side, L) in [("A", "left", [Int32](arrayLiteral: 25, 26, 27, 24, 23, 21, 19, 17, 31, 30, 29, 28, 47, 46, 44, 45, 33, 32)), ("B", "right", [65, 66, 67, 64, 79, 77, 75, 73, 71, 70, 69, 68, 183, 182, 180, 181, 185, 184])] {
            for (i, n) in ["Play", "Cue", "Sync", "Shift", "1 (hot cue)", "2 (hot cue)", "3 (hot cue)", "4 (hot cue)", "sample 1", "sample 2", "sample 3", "sample 4", "loop In", "loop Out", "Load", d == "A" ? "Deck C" : "Deck D", "tempo +", "tempo -"].enumerated() { p(d + "." + ["play", "cue", "sync", "shift", "hot1", "hot2", "hot3", "hot4", "smp1", "smp2", "smp3", "smp4", "in", "out", "load", "deck", "up", "down"][i], "\(n), \(side) deck", L[i]) }
            t(d + ".move", "the loop Move knob, \(side) deck,"); p(d + ".move", "that Move knob down, \(side) deck"); t(d + ".size", "the loop Size knob, \(side) deck,"); p(d + ".size", "that Size knob down, \(side) deck"); t(d + ".jog", "the \(side) jog wheel, by its edge,") }
        for (c, cue, f1, f2) in [("C", Int32(117), Int32(151), Int32(150)), ("A", 116, 149, 148), ("B", 125, 147, 146), ("D", 124, 145, 144)] { t(c + ".gain", "the Gain knob, channel \(c),"); p(c + ".gain", "that Gain knob down, channel \(c)"); p(c + ".fx1", "FX 1, channel \(c)", f1); p(c + ".fx2", "FX 2, channel \(c)", f2); p(c + ".pfl", "Cue (headphone), channel \(c)", cue) }
        for (u, L) in [("1", [Int32](arrayLiteral: 153, 154, 155, 156, 157)), ("2", [129, 130, 131, 132, 133])] { for (i, n) in ["button under Dry/Wet", "button 1", "button 2", "button 3", "Mode"].enumerated() { p("fx" + u + "." + ["on", "1", "2", "3", "mode"][i], "the \(n), FX \(u) (\(u == "1" ? "left" : "right"))", L[i]) } }
        t("browse", "the Browse knob in the middle"); p("browse", "that Browse knob down"); p("browser", "the blinking button near Browse", 121); p("snap", "Snap", 113); p("quant", "Quant", 120); p("master", "Master", 112); p("rec", "Rec, loop recorder", 118); p("undo", "Undo, loop recorder", 127); p("lplay", "Play, loop recorder", 126); p("lsize", "Size, loop recorder", 119); return a }() }

@MainActor final class Guide: ObservableObject {
    @Published var on = false; @Published var at = 0; @Published var known: [String: Int] = [:]; @Published var turns: [String: [Int]] = [:]; @Published var hint = ""; @Published var mixxx = ""
    private var base = [Int32](repeating: 0, count: 11), count = 0
    static let file = FileManager.default.homeDirectoryForCurrentUser.appending(path: "Library/Application Support/S4/buttons.json")
    init() { if let d = (try? Data(contentsOf: Self.file)) ?? Bundle.main.url(forResource: "buttons", withExtension: "json").flatMap({ try? Data(contentsOf: $0) }), let j = try? JSONSerialization.jsonObject(with: d) as? [String: Any] { known = j["buttons"] as? [String: Int] ?? [:]; turns = j["turns"] as? [String: [Int]] ?? [:] } }
    func name(_ b: Int) -> String { known.first { $0.value == b }?.key ?? "Button \(b)" }
    var step: Step? { on && at < Step.all.count ? Step.all[at] : nil }
    func begin() { on = true; at = 0; mixxx = ""; hint = ""; s4_midi_guiding(1); s4_lights_all(0); arm(); if let n = Step.all.firstIndex(where: { $0.turn ? turns[$0.id] == nil : known[$0.id] == nil }), n > 0 { at = n } }
    func end() { on = false; s4_lights_all(0); s4_midi_guiding(0); save() }
    private func arm() { base = now(); count = 0 }
    private func now() -> [Int32] { var b = [UInt8](repeating: 0, count: 96), k = [UInt16](repeating: 0, count: 48), t = [Int32](repeating: 0, count: 11); s4_controls_get(&b, &k, &t); return t }
    func go(_ by: Int) { s4_lights_all(0); hint = ""; at = max(0, at + by); arm(); if at >= Step.all.count { end() } }
    func pressed(_ b: Int) { guard let s = step, !s.turn else { return }; if let was = known.first(where: { $0.value == b && $0.key != s.id })?.key, let w = Step.all.first(where: { $0.id == was && !$0.turn }) { hint = "That one was already: \(w.say.replacingOccurrences(of: "Press ", with: "")). Try again, or go back."; return }
        known[s.id] = b; save(); go(1) }
    func beat() { guard let s = step else { return }; count += 1; for l in s.lights { s4_light(l, count % 15 < 9 ? 31 : 0) }
        if s.turn { let t = now(), d = (0..<11).map { t[$0] - base[$0] }; let need: Int32 = s.id.hasSuffix("jog") ? 60 : 3; if let i = (0..<11).max(by: { abs(d[$0]) < abs(d[$1]) }), abs(d[i]) >= need { if let o = turns.first(where: { $0.value[0] == i && $0.key != s.id })?.key { hint = "That is the one I know as \(o). Try another, or go back."; arm(); return }; turns[s.id] = [i, d[i] > 0 ? 1 : -1]; save(); go(1) } } }
    private func save() { try? FileManager.default.createDirectory(at: Self.file.deletingLastPathComponent(), withIntermediateDirectories: true); if let d = try? JSONSerialization.data(withJSONObject: ["buttons": known, "turns": turns], options: [.prettyPrinted, .sortedKeys]) { try? d.write(to: Self.file) } } }

struct GuideView: View { @ObservedObject var g: Guide; let ready: Bool
    var body: some View { let done = Step.all.filter { $0.turn ? g.turns[$0.id] != nil : g.known[$0.id] != nil }.count, n = Step.all.count; VStack(alignment: .leading, spacing: 10) {
        if let s = g.step { Text(s.say).font(.system(size: 26, weight: .bold)).lineLimit(1).minimumScaleFactor(0.6); Text(g.hint.isEmpty ? (s.lights.isEmpty ? "This one has no light" : "It blinks on your S4") : g.hint).font(.system(size: 13)).foregroundStyle(g.hint.isEmpty ? soft : .white)
            HStack { Button("Back") { g.go(-1) }.buttonStyle(Chip()).disabled(g.at == 0); Button("Skip") { g.go(1) }.buttonStyle(Chip()); Button("Stop for now") { g.end() }.buttonStyle(Chip()); Spacer(); Text("\(g.at + 1) of \(n)").font(.system(size: 13).monospacedDigit()).foregroundStyle(soft) } }
        else { HStack { VStack(alignment: .leading, spacing: 2) { Text("Learn the buttons").font(.system(size: 15, weight: .semibold)); Text(done == 0 ? "A button blinks on your S4, you press it. \(n) steps, you can stop halfway." : done == n ? "All \(n) known" : "\(done) of \(n) known").font(.system(size: 13)).foregroundStyle(soft) }; Spacer(); if done > 0 { Button("Put it in Mixxx") { g.mixxx = Mixxx.put(g.known, g.turns) }.buttonStyle(Chip(on: done == n)); Button("Put it in djay") { g.mixxx = Djay.put() }.buttonStyle(Chip()) }; Button(done == 0 ? "Start" : done == n ? "Do it again" : "Go on") { g.begin() }.buttonStyle(Chip(on: done < n)).disabled(!ready) }; if !g.mixxx.isEmpty { Text(g.mixxx).font(.system(size: 13)) } }
    }.padding(16).frame(maxWidth: .infinity, alignment: .leading).background(card.opacity(0.6), in: RoundedRectangle(cornerRadius: 10)) } }
