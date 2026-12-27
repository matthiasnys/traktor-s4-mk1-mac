// Traktor Kontrol S4 MK1 from user space. One real-time thread does all USB work: sound, controls and lights.
#pragma once
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
enum { S4_NONE = 0, S4_STARTING = 1, S4_RUNNING = 2, S4_BUSY = 3, S4_FAILED = 4 };
typedef struct {
    int state; double seconds;                 // seconds of sound since the counters were cleared
    uint64_t frames;                                 // sound frames that came in
    uint64_t packetsIn, packetsOut;
    uint64_t lost, refused, late, alarms, layout;    // each of these is something you may hear
    uint64_t restarts, dry, opens;                   // stream started again; the sound card came too late; times connected
    float worstGap;                                  // longest wait between two 1 ms steps, in ms
    float inPeak[4], outPeak[4];                     // fall back by themselves
    double clock; int users, loads;                  // frames a second, measured; programs playing on the sound card; times macOS found us
    uint64_t lights, controls;                       // messages
    int error; char step[40];                        // the last thing that failed, with its macOS code
} s4_stats;
typedef struct { uint8_t button, down; } s4_event;

int s4_start(void);               // finds the S4 by itself, also when it is plugged in later. 0 = no shared memory
void s4_stop(void);               // lights off, S4 released
void s4_stats_get(s4_stats *out);
void s4_stats_clear(void);
int  s4_event_next(s4_event *out);                                   // 1 = there was one
void s4_controls_get(uint8_t buttons[96], uint16_t knobs[48], int32_t turns[11]); // knobs[(block-2)*7 + n], n 0..6; turns: 2 wheels, 9 encoders
void s4_light(int number, int value);                                // 0..191, 0..31
void s4_lights_all(int value);
void s4_beep(int channel, float hz, float level, float seconds);     // channel 0..3
void s4_gain(float main, float phones);                              // of what programs play, not of the beeps
void s4_tape(float *four, long frames);                              // tests: keep what goes to the S4
long s4_taped(void);
void s4_lights_get(uint8_t lights[192]);                              // what the lights show now, 0..31
int s4_heard(void);                                                  // 0: the S4 did not tell yet where its knobs are; it waits until something is touched
int s4_midi_start(void);                                             // see midi.c
void s4_midi_guiding(int on);                                        // the round that learns the buttons has the lights and the buttons for itself
int s4_midi_taken(void);                                             // a program lights the lights
void s4_midi_counts(uint64_t *sent, uint64_t *got);
int s4_decks_talks(void);                                            // see decks.c: djay sends its lights
void s4_decks_gone(void);                                            // djay is closed: its lights go off
#ifdef __cplusplus
}
#endif
