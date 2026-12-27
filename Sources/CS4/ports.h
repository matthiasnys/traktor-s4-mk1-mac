// Between midi.c and decks.c.
#pragma once
#include <CoreMIDI/CoreMIDI.h>
void s4_midi_light(int number, int value);   // 0..31, for the program that has the lights
void s4_midi_release(void);                  // nobody has the lights
void s4_decks_open(MIDIClientRef client);
void s4_decks_button(int button, int down);
void s4_decks_knob(int knob, int value);     // 0..16383
void s4_decks_turn(int which, int steps);    // -63..63
void s4_decks_tick(int guiding);
