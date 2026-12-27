// The memory the sound card (in macOS) and the S4 app share. The app makes it; the sound card only shows up while the app keeps it alive.
#pragma once
#include <stdatomic.h>
#include <stdint.h>
#define S4_SHM "/nys.s4.sound"
#define S4_MAGIC 0x53344e33u
#define S4_RATE 44100
#define S4_CH 4
#define S4_RING 32768          // frames, about 0.74 s
#define S4_PERIOD 16384        // frames between two time stamps
typedef struct {
    uint32_t magic, bytes;
    _Atomic uint64_t beat;      // app: mach time, every ms while the S4 runs
    _Atomic uint32_t seed;      // app: goes up when the count starts again
    _Atomic uint32_t lock;      // app: odd while the two below change
    _Atomic uint64_t zeroFrame, zeroTime; // app: this frame of the S4 was at this mach time
    _Atomic uint64_t written;   // sound card: sound is there up to this frame
    _Atomic int32_t users;      // sound card: programs playing
    _Atomic uint32_t loads;     // sound card: times it found this memory
    float ring[S4_RING][S4_CH]; // sound card writes, the app reads and clears
} s4_shared;
