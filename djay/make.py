#!/usr/bin/env python3
"""Writes the mapping for djay: which of the plain MIDI messages of Sources/CS4/decks.c does what. Run it after a change."""
import os, plistlib
NOTE, CC, BEND, UP, controls, outputs = 1, 3, 6, 64, [], []
def key(ch, n, path, light=True, **more): controls.append({"midiChannel": ch, "midiMessageType": NOTE, "midiData": n, "keyPath": path, **({"output": {}} if light else {}), **more})
def knob(ch, n, path, **more): controls.append({"midiChannel": ch, "midiMessageType": CC, "midiData": n, "keyPath": path, **more})
def turn(ch, n, path, **more): knob(ch, n, path, controlType="rotary-64", **more)
for d in range(1, 5):
    c, t = d - 1, f"turntable{d}."; s = f"sampler.turntable{2 - d % 2}."
    for n, path in {0: "playPause", 1: "cuePositionOrJumpConsideringPlayState1", 2: "bpmSync", UP: "key", UP + 1: "gotoBeginningAndPlay", UP + 2: "turntableIsSyncMaster", 12: "loopIn", 13: "loopOut", UP + 12: "loopInOrMoveInPoint", UP + 13: "loopOutOrMoveOutPoint",
                    16: "pitchBendPlus", 17: "pitchBendMinus", UP + 16: "pitchPlus", UP + 17: "pitchMinus", 18: "autoLoopOnOff", 19: "loopingActiveAndReloopWhenOff", UP + 18: "resetPitch", 25: "instantFx1", 29: "instantFx2", 30: "deckSlipToggle"}.items(): key(c, n, t + path)
    for i in range(1, 5): key(c, 3 + i, f"{t}cueOrJumpIfAlreadySet{i}"); key(c, UP + 3 + i, f"{t}clearCuePoint{i}", False); key(c, 7 + i, f"{s}player{i}.playingConsideringHoldSetting")
    key(c, 14, f"musicLibrary.load{d}", False); key(c, 20, f"mixer.monitorActive{d}"); key(c, 21, t + "resetGain", False); key(c, 24, t + "scratchingMode", False)
    for e in (1, 2, 3): key(c, 25 + e, f"{t}fx{e}Enabled"); key(c, UP + 25 + e, f"{t}fx{e}SelectNext", False); knob(c, 8 + e, f"{t}fx{e}WetDryValue"); knob(c, 40 + e, f"{t}fx{e}ParameterValue")
    key(c, 22, t + "fx1Enabled"); key(c, 23, t + "fx2Enabled"); knob(c, 8, t + "fx1ParameterValue")
    turn(c, 0, t + "scratchingMove", rotarySensitivity=14.0); turn(c, 1, t + "pitchBendMove", rotarySensitivity=14.0); turn(c, 2, t + "jogSeekMove", rotarySensitivity=14.0)
    turn(c, 3, t + "autoLoopDurationRotary"); turn(c, 4, t + "skipRotary"); turn(c, 36, t + "skipDurationRotary"); turn(c, 5, t + "gain")
    for n, path in {17: "highEQ", 18: "midEQ", 19: "lowEQ", 20: "filter"}.items(): knob(c, n, t + path)
    knob(c, 16, f"mixer.lineVolume{d}"); controls.append({"midiChannel": c, "midiMessageType": BEND, "midiData": 0, "keyPath": t + "speed", "pickupMode": True})
    outputs += [{"midiChannel": c, "midiMessageType": NOTE, "midiData": 14, "keyPath": t + "song.loadingSuccess"}, {"midiChannel": c, "midiMessageType": CC, "midiData": 30, "controlType": "control", "keyPath": t + "monoMeter"}, {"midiChannel": c, "midiMessageType": CC, "midiData": 31, "controlType": "control", "keyPath": t + "display.songProgress"}]
knob(8, 0, "mixer.crossfade"); knob(8, 1, "mixer.monitorMix"); knob(8, 2, "sampler.volume"); turn(8, 3, "musicLibrary.libraryRotary", flipped=True); turn(8, 35, "musicLibrary.sectionRotary", flipped=True)
key(8, 0, "musicLibrary.toggleLibrarySource", False); key(8, UP, "musicLibrary.libraryBack", False); key(8, 1, "musicLibrary.toggleLibraryVisible"); key(8, 3, "application.quantizeToggle"); key(8, 5, "application.recording")
seen = [(c["midiChannel"], c["midiMessageType"], c["midiData"]) for c in controls]; assert len(seen) == len(set(seen)), "one message, two jobs"
with open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "Traktor Kontrol S4 MK1.djayMidiMapping"), "wb") as f: plistlib.dump({"uuid": "6B0B5C1E-54D4-4B1A-9C1F-53344D4B3101", "version": 1, "schemeVersion": 1, "endpointName": "S4 for djay", "controls": controls, "outputs": outputs}, f)
print(len(controls), "controls,", len(outputs), "extra lights")
