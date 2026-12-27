import CS4
import Foundation

extension s4_stats { var bad: UInt64 { lost + refused + late + alarms + layout + restarts + dry }
    var words: String { let s = step; return withUnsafeBytes(of: s) { String(decoding: $0.prefix { $0 != 0 }, as: UTF8.self) } } }

enum Check {
    static func stats() -> s4_stats { var s = s4_stats(); s4_stats_get(&s); return s }
    /// Runs the S4 and counts what goes wrong. `sine`: something plays a pure tone of this many Hz on the sound card; how clean does it arrive?
    static func run(seconds: Double, sine: Double?) -> Bool { _ = s4_start(); var t = 0; while stats().state != Int32(S4_RUNNING), t < 60 { usleep(100_000); t += 1 }
        var s = stats(); guard s.state == Int32(S4_RUNNING) else { print("not running: state \(s.state), \(s.words) \(String(UInt32(bitPattern: s.error), radix: 16))"); s4_stop(); return false }
        usleep(sine == nil ? 1_200_000 : 5_000_000); s4_stats_clear(); usleep(200_000); s4_lights_all(12); let frames = Int(min(20, seconds) * 44100), buf = UnsafeMutablePointer<Float>.allocate(capacity: frames * 4); s4_tape(buf, frames)
        let e = Date().addingTimeInterval(seconds); while Date() < e { usleep(100_000) }; s = stats(); var ok = s.bad == 0
        print(String(format: "%.1f s, clock %.2f Hz, packets in %llu out %llu, playing %d, found by macOS %d\nlost %llu, refused %llu, late %llu, alarms %llu, layout %llu, restarts %llu, dry %llu = %@\nlongest wait %.2f ms (room for 32), lights %llu, controls %llu%@", s.seconds, s.clock, s.packetsIn, s.packetsOut, s.users, s.loads, s.lost, s.refused, s.late, s.alarms, s.layout, s.restarts, s.dry, s.bad == 0 ? "NO HICCUPS" : "HICCUPS", s.worstGap, s.lights, s.controls, s.error == 0 ? "" : ", last: \(s.words) \(String(UInt32(bitPattern: s.error), radix: 16))"))
        if let sine { for c in 0..<4 { let n = s4_taped(), r = rest((0..<n).map { Double(buf[$0 * 4 + c]) }, sine); print(String(format: "channel %d: %d frames, level %.3f, everything that is not the tone %.0f dB", c + 1, n, r.level, r.db)); ok = ok && r.db < -90 && r.level > 0.001 } }
        s4_stop(); return ok }
    static func rest(_ y: [Double], _ hz: Double) -> (level: Double, db: Double) { var ss = 0.0, cc = 0.0, sc = 0.0, ys = 0.0, yc = 0.0, yy = 0.0; for (i, v) in y.enumerated() { let s = sin(2 * .pi * hz * Double(i) / 44100), c = cos(2 * .pi * hz * Double(i) / 44100); ss += s * s; cc += c * c; sc += s * c; ys += v * s; yc += v * c; yy += v * v }
        let d = ss * cc - sc * sc, a = (ys * cc - yc * sc) / d, b = (yc * ss - ys * sc) / d; return (sqrt(a * a + b * b), 10 * log10(max((yy - a * ys - b * yc) / max(yy, 1e-20), 1e-16))) }
}
