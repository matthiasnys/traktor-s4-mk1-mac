import CS4
import SwiftUI

/// Test mode: touch everything, in any order. What works stays lit; the arrow shows what is left. Mixxx does not hear any of it.
@MainActor final class Tester: ObservableObject {
    struct Part { let id: String, name: String, how: String }
    static let knobs: [(Int, String)] = { var a: [(Int, String)] = [(6, "Crossfader"), (3, "Volume C"), (2, "Volume A"), (1, "Volume B"), (0, "Volume D"), (10, "Tempo, left deck"), (9, "Tempo, right deck")]
        for (c, f) in [("C", 32), ("A", 28), ("B", 24), ("D", 16)] { for (i, n) in ["Filter", "Low", "Mid", "Hi"].enumerated() { a.append((f + i, n + " " + c)) } }
        for (u, f) in [("1", 36), ("2", 20)] { for (i, n) in ["Dry/Wet", "Knob 1", "Knob 2", "Knob 3"].enumerated() { a.append((f + 3 - i, n + ", FX " + u)) } }
        a += [(4, "Dry/Wet, loop recorder"), (13, "Cue Mix, at the front"), (12, "Mic Vol, at the front")]; return a }()
    static let parts: [Part] = { var a: [Part] = []; func plain(_ s: Substring) -> String { let t = s.replacingOccurrences(of: " to the right", with: "").replacingOccurrences(of: "that ", with: "").replacingOccurrences(of: "the ", with: "").trimmingCharacters(in: CharacterSet(charactersIn: " ,")); return t.prefix(1).uppercased() + t.dropFirst() }
        for s in Step.all where !s.turn { a.append(Part(id: s.id, name: plain(s.say.dropFirst(6)), how: "press it")) }
        for k in knobs { a.append(Part(id: "k\(k.0)", name: k.1, how: "all the way to both ends")) }
        for s in Step.all where s.turn { a.append(Part(id: "t." + s.id, name: plain(s.say.dropFirst(5)), how: "turn it both ways")) }
        for (w, n) in [("A", "left"), ("B", "right")] { a.append(Part(id: "h.\(w).jog", name: "Top of the \(n) wheel", how: "lay your hand on it, then let go")) }; return a }()
    static let byId = Dictionary(uniqueKeysWithValues: parts.map { ($0.id, $0) })
    @Published var on = false; @Published var good: Set<String> = []; @Published var title = ""; @Published var detail = ""; @Published var allLights = false; @Published var tone = 0
    private var primed = false; private var lo = [Int](repeating: 9999, count: 48), hi = [Int](repeating: -1, count: 48), said = [Int](repeating: -1, count: 48), t0 = [Int32](repeating: 0, count: 11), far = [(Int32, Int32)](repeating: (0, 0), count: 11), rest = [Int](repeating: 0, count: 48), toneAt = 0
    var next: Part? { on ? Self.parts.first { !good.contains($0.id) } : nil }
    /// Where on the deck a part is.
    static func spot(_ id: String) -> String { id.hasPrefix("t.") || id.hasPrefix("h.") ? String(id.dropFirst(2)) : id }
    private func read() -> ([UInt16], [Int32]) { var b = [UInt8](repeating: 0, count: 96), k = [UInt16](repeating: 0, count: 48), t = [Int32](repeating: 0, count: 11); s4_controls_get(&b, &k, &t); return (k, t) }
    func begin() { s4_midi_guiding(1); s4_lights_all(0); on = true; good = []; allLights = false; tone = 0; title = "Touch anything on your S4"; detail = "What works stays lit. The arrow shows what is left."; primed = false; let t = read().1; t0 = t; far = far.map { _ in (0, 0) };}
    func end() { on = false; tone = 0; s4_lights_all(0); s4_midi_guiding(0); Model.log("test: \(good.count) of \(Self.parts.count) good; left: \(Self.parts.filter { !good.contains($0.id) }.map(\.id).joined(separator: " ")); travel: " + Self.knobs.map { "\($0.0)=\(lo[$0.0])..\(hi[$0.0])" }.joined(separator: " ") + "; touch \(rest[14]) \(lo[14])..\(hi[14]), \(rest[15]) \(lo[15])..\(hi[15]); turns \(far.map { "\($0.0)..\($0.1)" }.joined(separator: " "))") }
    private func pass(_ id: String) { if good.insert(id).inserted, good.count == Self.parts.count { Model.log("test: everything good") } }
    func event(_ b: Int, _ down: Bool, _ known: [String: Int]) { guard on else { return }; guard let id = known.first(where: { $0.value == b })?.key, let p = Self.byId[id] else { title = "Button \(b)"; detail = "This one has no name yet"; return }; title = p.name; detail = down ? "Pressed" : "Let go"; if !down { pass(id) } }
    func beat(_ turns: [String: [Int]]) { guard on else { return }; let (k, t) = read()
        // the S4 tells where everything is at the first touch
        if !primed, s4_heard() != 0 { primed = true; for i in 0..<48 { rest[i] = Int(k[i]); lo[i] = Int(k[i]); hi[i] = lo[i]; said[i] = i == 14 || i == 15 ? 0 : lo[i] } }
        if primed { for (i, n) in Self.knobs { let v = Int(k[i]); lo[i] = min(lo[i], v); hi[i] = max(hi[i], v); if abs(v - said[i]) > 24 { said[i] = v; title = n; let ends = [lo[i] < 60 ? nil : "one end", hi[i] > 4035 ? nil : "the other end"].compactMap { $0 }; detail = "\(Int((Double(v) / 4095 * 100).rounded())) %" + (ends.isEmpty ? "" : ends.count == 2 ? ", go to both ends" : ", now " + ends[0]) }; if lo[i] < 60, hi[i] > 4035 { pass("k\(i)") } } }
        for (id, m) in turns { let d = (t[m[0]] - t0[m[0]]) * Int32(m[1]), i = m[0], jog = id.hasSuffix("jog"), need: Int32 = jog ? 80 : 2; if d != 0 { t0[i] = t[i]; let up = d > 0; title = Self.byId["t." + id]?.name ?? id; detail = up ? "To the right" : "To the left"; far[i] = (far[i].0 + min(0, d), far[i].1 + max(0, d)) }; if far[i].0 <= -need, far[i].1 >= need { pass("t." + id) } }
        if primed { for (i, id) in [(14, "A"), (15, "B")] { let v = Int(k[i]); lo[i] = min(lo[i], v); hi[i] = max(hi[i], v); let off = abs(v - rest[i]); if off > 300, said[i] != 1 { said[i] = 1; title = id == "A" ? "Top of the left wheel" : "Top of the right wheel"; detail = "Touched" }; if off < 150, said[i] == 1 { said[i] = 0; detail = "Let go"; pass("h.\(id).jog") } } }
        // lit = tested
        if allLights { s4_lights_all(31) } else { var l = [Int32](repeating: 0, count: 192); for s in Step.all where !s.turn && good.contains(s.id) { for x in s.lights { l[Int(x)] = 31 } }; for i in 0..<192 { s4_light(Int32(i), l[i]) } }
        if tone > 0 { toneAt += 1; if toneAt % 15 == 1 { let n = toneAt / 15; if n >= 24 { tone = 0; title = "Tone done"; detail = "Did the bars next to MAIN light up?" } else { let db = -36 + Double(n % 12) * 3; s4_beep(n < 12 ? 0 : 1, 440, Float(pow(10, db / 20)), 0.5); title = n < 12 ? "Tone on the left" : "Tone on the right"; detail = "\(Int(db)) dB. Watch the bars next to MAIN." } } } }
    func playTone() { tone = 1; toneAt = 0 } }

struct TesterView: View { @ObservedObject var t: Tester; let ready: Bool; @State private var sure = false
    var body: some View { let n = Tester.parts.count; VStack(alignment: .leading, spacing: 10) {
        if !t.on { HStack { VStack(alignment: .leading, spacing: 2) { Text("Test the controls").font(.system(size: 15, weight: .semibold)); Text("Touch everything once and see what works. Your DJ software does not hear it.").font(.system(size: 13)).foregroundStyle(soft) }; Spacer(); Button("Start the test") { sure = false; t.begin() }.buttonStyle(Chip()).disabled(!ready) } }
        else { HStack(alignment: .firstTextBaseline) { Text(t.title).font(.system(size: 26, weight: .bold)).lineLimit(1).minimumScaleFactor(0.6); Text(t.detail).font(.system(size: 15).monospacedDigit()).foregroundStyle(soft).lineLimit(1); Spacer(); Text("\(t.good.count) of \(n) work").font(.system(size: 15, weight: .semibold).monospacedDigit()) }
            GeometryReader { g in ZStack(alignment: .leading) { Capsule().fill(ink); Capsule().fill(lit).frame(width: g.size.width * CGFloat(t.good.count) / CGFloat(n)) } }.frame(height: 6)
            Text(t.next.map { "Next: \($0.name), \($0.how)" } ?? "Everything works.").font(.system(size: 13)).foregroundStyle(soft).lineLimit(1)
            HStack { Button(t.allLights ? "Lights back" : "All lights on") { t.allLights.toggle() }.buttonStyle(Chip(on: t.allLights)); if t.tone > 0 { Button("Stop the tone") { t.tone = 0 }.buttonStyle(Chip()) } else if sure { Button("MAIN is down, play the tone") { sure = false; t.playTone() }.buttonStyle(Chip(on: true)); Button("Cancel") { sure = false }.buttonStyle(Chip()) } else { Button("Test the MAIN bars") { sure = true }.buttonStyle(Chip()) }; Button("Start again") { t.begin() }.buttonStyle(Chip()); Spacer(); Button("Done") { t.end() }.buttonStyle(Chip()) }
            if sure { Text("This tone gets loud. Start with MAIN and CUE VOL all the way down, then turn MAIN up slowly.").font(.system(size: 13, weight: .medium)) } else { Text("MAIN and CUE VOL work inside the S4 itself, so the app cannot see them.").font(.system(size: 12)).foregroundStyle(soft) } }
    }.padding(16).frame(maxWidth: .infinity, alignment: .leading).background(card.opacity(0.6), in: RoundedRectangle(cornerRadius: 10)) } }
