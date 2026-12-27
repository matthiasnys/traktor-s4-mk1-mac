// Traktor Kontrol S4 (the first one) for Mixxx, through the S4 app. The messages are described in Sources/CS4/midi.c.
// The S4 app fills in KEYS (which number is which button) and TURNS (which number turns, and which way) when it puts this file in Mixxx.
var S4MK1 = {};
(function(me) {
    const KEYS = /*KEYS*/{}/*KEYS*/, TURNS = /*TURNS*/{}/*TURNS*/;
    const ON = 127, HALF = 48, DIM = 8, OFF = 0;
    const EQ = {C: 32, A: 28, B: 24, D: 16}, VOLUME = {D: 0, B: 1, A: 2, C: 3}, CHANNEL = {A: "[Channel1]", B: "[Channel2]", C: "[Channel3]", D: "[Channel4]"};
    const TOUCH = {A: 14, B: 15}, TEMPO = {A: 10, B: 9}, CROSS = 6, CUEMIX = 13, SAMPLES = 4, FX = {1: 39, 2: 23}; // of an FX unit the S4 counts backwards: Dry/Wet is the highest number, knob 3 the lowest
    const LIGHT = {
        A: {play: 25, cue: 26, sync: 27, shift: 24, blue: [22, 20, 18, 16], green: [23, 21, 19, 17], smp: [31, 30, 29, 28], in: 47, out: 46, load: 44, deck: 45, up: 33, down: 32, master: 34, keylock: 35, first: 37, second: 36, samples: 38, onair: 39, digits: [55, 63]},
        B: {play: 65, cue: 66, sync: 67, shift: 64, blue: [78, 76, 74, 72], green: [79, 77, 75, 73], smp: [71, 70, 69, 68], in: 183, out: 182, load: 180, deck: 181, up: 185, down: 184, master: 186, keylock: 187, first: 189, second: 188, samples: 190, onair: 191, digits: [175, 167]}};
    const MIX = {A: {pfl: 116, on: 114, fx: [149, 148], meter: 97}, B: {pfl: 125, on: 122, fx: [147, 146], meter: 89}, C: {pfl: 117, on: 115, fx: [151, 150], meter: 105}, D: {pfl: 124, on: 123, fx: [145, 144], meter: 81}};
    const UNIT = {1: 153, 2: 129}, MID = {snap: 113, quant: 120, browser: 121, rec: 118, clipLeft: 158, clipRight: 159, usb: 13, quantIcon: 10, snapIcon: 14};
    // On the glass every digit is turned half round to the names in the Linux driver: d e f a b c g.
    const SEG = {" ": "", 0: "abcdef", 1: "bc", 2: "abged", 3: "abgcd", 4: "fgbc", 5: "afgcd", 6: "afgedc", 7: "abc", 8: "abcdefg", 9: "abcdfg", "-": "g"};
    const set = (g, k, v) => engine.setValue(g, k, v), get = (g, k) => engine.getValue(g, k), flip = (g, k) => set(g, k, get(g, k) ? 0 : 1);
    const light = (n, v) => { v = Math.round(v); if (shown[n] !== v) { shown[n] = v; midi.sendShortMsg(n < 128 ? 0x90 : 0x91, n & 127, v); } };
    let shown = [], low = [], show = "loop", mode = {}, side = {}, wires = [], timers = [];

    /// One half of the S4; it plays deck A or C, B or D.
    class Side {
        constructor(name) { this.name = name; this.second = false; this.shift = false; this.touched = false; this.wires = []; this.l = LIGHT[name]; this.rest = undefined; this.spin = 0; this.letGo = 0; }
        get letter() { return this.name === "A" ? (this.second ? "C" : "A") : (this.second ? "D" : "B"); }
        get g() { return CHANNEL[this.letter]; }
        get number() { return Number(this.g[8]); }
        wire(k, f, g) { const c = engine.makeConnection(g || this.g, k, f); if (c) { this.wires.push(c); c.trigger(); } }
        choose(second) { this.release(true); this.second = second; this.wires.forEach((c) => c.disconnect()); this.wires = []; const l = this.l, g = this.g;
            light(l.first, second ? OFF : ON); light(l.second, second ? ON : OFF); light(l.deck, second ? ON : DIM); light(l.shift, DIM); light(l.up, DIM); light(l.down, DIM);
            this.wire("play_indicator", (v) => light(l.play, v ? ON : DIM)); this.wire("cue_indicator", (v) => light(l.cue, v ? ON : DIM)); this.wire("sync_enabled", (v) => light(l.sync, v ? ON : DIM));
            this.wire("sync_leader", (v) => light(l.master, v ? ON : OFF)); this.wire("keylock", (v) => light(l.keylock, v ? ON : OFF)); this.wire("track_loaded", (v) => light(l.load, v ? DIM : ON));
            this.wire("loop_enabled", (v) => { light(l.in, v ? ON : DIM); light(l.out, v ? ON : DIM); }); if (show === "bpm") { this.wire("bpm", (v) => this.write(v ? String(Math.round(v) % 100).padStart(2, "0") : "  ", false)); } else if (show === "left") { this.wire("time_remaining", (v) => { const s = Math.max(0, Math.ceil(v)); this.write(!get(this.g, "track_loaded") ? "  " : String(s < 100 ? s : Math.min(99, Math.floor(s / 60))).padStart(2, " "), s >= 100); }); } else { this.wire("beatloop_size", (v) => { const under = v < 1; this.write(String(Math.min(99, Math.round(under ? 1 / v : v))).padStart(2, " "), under); }); }
            const air = () => light(l.onair, get(g, "play") && get(g, "volume") > 0.02 ? ON : OFF); this.wire("play", air); this.wire("volume", air);
            for (let i = 0; i < 4; i++) { const h = "hotcue_" + (i + 1), f = () => { const s = get(g, h + "_status"), loop = get(g, h + "_type") === 4; light(l.blue[i], s && !loop ? (s === 2 ? ON : HALF) : OFF); light(l.green[i], s && loop ? (s === 2 ? ON : HALF) : OFF); }; this.wire(h + "_status", f); this.wire(h + "_type", f); } }
        /// Two digits on the display, and the dot of the left one.
        write(t, dot) { this.l.digits.forEach((first, i) => { for (let s = 0; s < 7; s++) { light(first - s, SEG[t[i]].includes("defabcg"[s]) ? ON : OFF); } light(first - 7, dot && i === 0 ? ON : OFF); }); }
        press(k, d) { const g = this.g, s = this.shift, n = Number(k[3]);
            switch (k) {
            case "shift": this.shift = d; light(this.l.shift, d ? ON : DIM); break;
            case "play": if (d) { if (s) { flip(g, "keylock"); } else { this.release(true); flip(g, "play"); this.onBeat(); } } break;
            case "cue": if (s) { if (d) { set(g, "start_stop", 1); } } else { set(g, "cue_default", d ? 1 : 0); } break;
            case "sync": if (d) { if (s) { flip(g, "sync_leader"); } else { flip(g, "sync_enabled"); this.onBeat(); } } break; // tempo, and at once the beat, also without quantize
            case "hot1": case "hot2": case "hot3": case "hot4": if (s) { if (d) { set(g, "hotcue_" + n + "_clear", 1); } } else { set(g, "hotcue_" + n + "_activate", d ? 1 : 0); } break;
            case "smp1": case "smp2": case "smp3": case "smp4": if (d) { const p = "[Sampler" + (n + (this.name === "B" ? 4 : 0)) + "]"; if (s) { set(p, get(p, "play") ? "start_stop" : "eject", 1); if (!get(p, "play")) { set(p, "eject", 0); } } else { set(p, get(p, "track_loaded") ? "cue_gotoandplay" : "LoadSelectedTrack", 1); } } break;
            case "in": set(g, s ? "loop_in_goto" : "loop_in", d ? 1 : 0); break;
            case "out": set(g, s ? "loop_out_goto" : "loop_out", d ? 1 : 0); break;
            case "load": if (d) { if (s) { if (!get(g, "play")) { set(g, "eject", 1); set(g, "eject", 0); } } else { set(g, "LoadSelectedTrack", 1); } } break;
            case "deck": if (d) { this.choose(!this.second); } break;
            case "up": set(g, s ? "rate_perm_up_small" : "rate_temp_up", d ? 1 : 0); light(this.l.up, d ? ON : DIM); break;
            case "down": set(g, s ? "rate_perm_down_small" : "rate_temp_down", d ? 1 : 0); light(this.l.down, d ? ON : DIM); break;
            case "move": if (d) { set(g, s ? "reloop_andstop" : "reloop_toggle", 1); } break;
            case "size": if (d) { set(g, s ? "pitch_adjust_set_default" : "beatloop_activate", 1); if (!s) { set(g, "beatloop_activate", 0); } } break; } }
        turn(k, n) { const g = this.g, up = n > 0; if (k === "jog") { return this.jog(n); }
            for (let i = 0; i < Math.abs(n); i++) {
                if (k === "size") { set(g, this.shift ? (up ? "pitch_up" : "pitch_down") : (up ? "loop_double" : "loop_halve"), 1); }
                if (k === "move") { if (this.shift) { set(g, "beatjump_size", Math.min(512, Math.max(1 / 32, get(g, "beatjump_size") * (up ? 2 : 0.5)))); } else if (get(g, "loop_enabled")) { set(g, "loop_move", up ? 1 : -1); } else { set(g, up ? "beatjump_forward" : "beatjump_backward", 1); } } } }
        /// With Sync on, the beats lie on top of each other, whichever of Sync and Play came first.
        onBeat() { const g = this.g; if (get(g, "sync_enabled") && get(g, "play")) { engine.beginTimer(30, () => { set(g, "beatsync_phase", 1); set(g, "beatsync_phase", 0); }, true); } }
        /// Touching the top scratches; the edge pushes a playing track, and winds a stopped one.
        jog(n) { this.spin = Date.now(); if (engine.isScratching(this.number)) { engine.scratchTick(this.number, n); } else { set(this.g, "jog", get(this.g, "play") ? n / 8 : n / (this.shift ? 0.5 : 4)); } }
        touch(v) { if (this.rest === undefined) { this.rest = v; } if (!this.touched) { this.rest += (v - this.rest) * (Math.abs(v - this.rest) < 60 ? 0.05 : 0); } const d = Math.abs(v - this.rest), on = d > (this.touched ? 120 : 220); if (on === this.touched) { return; } this.touched = on;
            if (on) { if (this.letGo) { engine.stopTimer(this.letGo); this.letGo = 0; } if (get(this.g, "track_loaded")) { engine.scratchEnable(this.number, 1024, 100 / 3, 1 / 8, 1 / 64, true); } } else { this.wait(); } }
        /// Hand off: at once, or when the wheel has come to rest.
        wait() { if (this.letGo) { return; } if (Date.now() - this.spin > 60) { this.release(false); return; } this.letGo = engine.beginTimer(40, () => { this.letGo = 0; if (!this.touched) { this.wait(); } }, true); }
        release(now) { if (this.letGo) { engine.stopTimer(this.letGo); this.letGo = 0; } if (engine.isScratching(this.number)) { engine.scratchDisable(this.number, !now); } }
    }

    // Knob and button 1, 2, 3 of an FX unit are the three places you see in Mixxx; a button on an empty place puts an effect in it, SHIFT takes the next one.
    // MODE (lit) goes into the first effect: the knobs are its own first three controls, which Mixxx then shows; 1 = on, 2 and 3 = the effect before and after. SHIFT + MODE = the next set.
    const slot = (u, e) => "[EffectRack1_EffectUnit" + u + "_Effect" + e + "]", single = (u) => mode[u] === true, fill = (e) => { set(e, "next_effect", 1); set(e, "enabled", 1); };
    const fxLights = (u) => { const one = single(u); [1, 2, 3].forEach((e) => { const g = slot(u, one ? 1 : e), on = get(g, "loaded") && get(g, "enabled"); light(UNIT[u] + e, one && e > 1 ? DIM : on ? ON : get(g, "loaded") ? DIM : OFF); }); light(UNIT[u] + 4, one ? ON : DIM); };
    const both = (f) => ["A", "B", "C", "D"].forEach(f), shifted = () => side.A.shift || side.B.shift;
    const pressed = (id, d) => { const [a, k] = id.split(".");
        if (k === undefined) { if (!d) { return; }
            switch (id) {
            case "browse": set("[Library]", "GoToItem", 1); break;
            case "browser": flip("[Skin]", "show_maximized_library"); break;
            case "quant": { const v = get("[Channel1]", "quantize") ? 0 : 1; both((c) => set(CHANNEL[c], "quantize", v)); break; }
            case "snap": { const v = get("[Channel1]", "slip_enabled") ? 0 : 1; both((c) => set(CHANNEL[c], "slip_enabled", v)); break; }
            case "rec": set("[Recording]", "toggle_recording", 1); break; } return; }
        if (CHANNEL[a] && k === "pfl") { if (d) { flip(CHANNEL[a], "pfl"); } return; } if (CHANNEL[a] && k === "gain") { if (d) { set(CHANNEL[a], "pregain", 1); } return; }
        if (CHANNEL[a] && (k === "fx1" || k === "fx2")) { if (d) { flip("[EffectRack1_EffectUnit" + k[2] + "]", "group_" + CHANNEL[a] + "_enable"); } return; }
        if (a === "fx1" || a === "fx2") { if (!d) { return; } const u = "[EffectRack1_EffectUnit" + a[2] + "]"; if (k === "on") { flip(u, "enabled"); } else if (k === "mode") { if (shifted()) { set(u, "next_chain_preset", 1); } else { mode[a[2]] = !single(a[2]); set(u, "show_parameters", single(a[2]) ? 1 : 0); fxLights(a[2]); } } else if (single(a[2])) { const e = slot(a[2], 1); if (k === "1") { if (get(e, "loaded")) { flip(e, "enabled"); } else { fill(e); } } else { set(e, k === "2" ? "prev_effect" : "next_effect", 1); } } else { const e = slot(a[2], k); if (shifted() || !get(e, "loaded")) { fill(e); } else { flip(e, "enabled"); } } return; }
        if (side[a]) { side[a].press(k, d); } };
    const turned = (id, n) => { const [a, k] = id.split("."); if (id === "browse") { set("[Library]", shifted() ? "MoveFocus" : "MoveVertical", n); } else if (k === "gain") { const g = CHANNEL[a]; set(g, "pregain", Math.min(4, Math.max(0, get(g, "pregain") + n * 0.05))); } else if (side[a]) { side[a].turn(k, n); } };
    const par = (g, k, v) => engine.setParameter(g, k, v);
    const moved = (n, raw) => { const v = raw / 16383;
        for (const c in EQ) { const i = n - EQ[c]; if (i === 0) { return par("[QuickEffectRack1_" + CHANNEL[c] + "]", "super1", v); } if (i > 0 && i < 4) { return par("[EqualizerRack1_" + CHANNEL[c] + "_Effect1]", "parameter" + i, v); } if (n === VOLUME[c]) { return par(CHANNEL[c], "volume", v); } }
        for (const s in TEMPO) { if (n === TEMPO[s]) { return par(side[s].g, "rate", v); } if (n === TOUCH[s]) { return side[s].touch(raw >> 2); } }
        for (const u in FX) { const i = FX[u] - n, g = "[EffectRack1_EffectUnit" + u; if (i === 0) { return set(g + "]", "mix", v); } if (i > 0 && i < 4) { return single(u) ? par(slot(u, 1), "parameter" + i, v) : set(slot(u, i), "meta", v); } }
        if (n === SAMPLES) { for (let i = 1; i <= 8; i++) { par("[Sampler" + i + "]", "volume", v); } } // the Dry/Wet of the loop recorder, which Mixxx does not have
        if (n === CROSS) { set("[Master]", "crossfader", v * 2 - 1); } else if (n === CUEMIX) { set("[Master]", "headMix", v * 2 - 1); } };

    me.init = () => { show = (engine.getSetting && engine.getSetting("display")) || "loop"; shown = []; low = []; mode = {}; for (const id in KEYS) { midi.makeInputHandler(0x90, KEYS[id], (ch, c, v) => pressed(id, v > 0)); }
        for (const id in TURNS) { midi.makeInputHandler(0xB2, TURNS[id][0], (ch, c, v) => turned(id, (v - 64) * TURNS[id][1])); }
        for (let n = 0; n < 42; n++) { midi.makeInputHandler(0xB1, n, (ch, c, v) => { low[n] = v; }); midi.makeInputHandler(0xB0, n, (ch, c, v) => moved(n, (v << 7) | (low[n] || 0))); }
        for (let n = 0; n < 192; n++) { shown[n] = -1; light(n, OFF); } const wire = (g, k, f) => { const c = engine.makeConnection(g, k, f); if (c) { wires.push(c); c.trigger(); } };
        both((c) => { const g = CHANNEL[c], m = MIX[c]; engine.softTakeover(g, "rate", true); wire(g, "pfl", (v) => light(m.pfl, v ? ON : DIM)); wire(g, "track_loaded", (v) => light(m.on, v ? ON : OFF)); [1, 2].forEach((u) => wire("[EffectRack1_EffectUnit" + u + "]", "group_" + g + "_enable", (v) => light(m.fx[u - 1], v ? ON : DIM)));
            wire(g, "vu_meter", (v) => { for (let i = 0; i < 6; i++) { light(m.meter + i, v * 6 > i + 0.3 ? ON : OFF); } }); wire(g, "peak_indicator", (v) => light(m.meter + 6, v ? ON : OFF)); });
        [1, 2].forEach((u) => { const g = "[EffectRack1_EffectUnit" + u; wire(g + "]", "enabled", (v) => light(UNIT[u], v ? ON : DIM)); [1, 2, 3].forEach((e) => { wire(slot(u, e), "enabled", () => fxLights(u)); wire(slot(u, e), "loaded", () => fxLights(u)); }); });
        [["A", 0], ["B", 4]].forEach(([s, d]) => { for (let i = 0; i < 4; i++) { const p = "[Sampler" + (i + 1 + d) + "]", f = () => light(LIGHT[s].smp[i], get(p, "play") ? ON : get(p, "track_loaded") ? HALF : OFF); wire(p, "play", f); wire(p, "track_loaded", f); } });
        // the bars of the MAIN meters have no light number: the S4 does those itself
        wire("[Main]", "peak_indicator_left", (v) => light(MID.clipLeft, v ? ON : OFF)); wire("[Main]", "peak_indicator_right", (v) => light(MID.clipRight, v ? ON : OFF)); light(MID.usb, ON);
        wire("[Channel1]", "quantize", (v) => { light(MID.quant, v ? ON : DIM); light(MID.quantIcon, v ? ON : OFF); }); wire("[Channel1]", "slip_enabled", (v) => { light(MID.snap, v ? ON : DIM); light(MID.snapIcon, v ? ON : OFF); }); wire("[Skin]", "show_maximized_library", (v) => light(MID.browser, v ? ON : DIM)); wire("[Recording]", "status", (v) => light(MID.rec, v ? ON : DIM));
        side = {A: new Side("A"), B: new Side("B")}; side.A.choose(false); side.B.choose(false); both((c) => set(CHANNEL[c], "quantize", 1)); }; // beats stay on beats; the Quant button turns it off
    me.shutdown = () => { for (const s in side) { side[s].release(true); side[s].wires.forEach((c) => c.disconnect()); } wires.forEach((c) => c.disconnect()); wires = []; midi.sendShortMsg(0x9F, 0x7F, 0); };
    me.look = () => ({side, shown});
})(S4MK1);
