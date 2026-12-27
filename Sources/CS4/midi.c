// The S4 as a MIDI device for Mixxx and others: two virtual ports with the same name.
//   out: 90 nn vv       button nn (0..95) down 7f / up 00
//        B0 nn hh, B1 nn ll   knob or fader nn (0..41), 14 bits: ll is sent first, hh completes it
//        B2 nn 40+d     something that turns: 0, 1 = jog wheels, 2..10 = the other nine; d = steps
//   in:  90 nn vv       light nn, 91 nn vv light 128 + nn, brightness 0..7f
//        9F 7F 00       the program lets go of the lights; the first light after that makes the S4 tell where all knobs are
#include "include/s4.h"
#include "ports.h"
#include <CoreMIDI/CoreMIDI.h>
#include <mach/mach_time.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
static MIDIClientRef client; static MIDIEndpointRef src, dst; static atomic_int taken, guiding, tell; static atomic_uchar asked[192]; static atomic_ullong sent, got; static pthread_t th;
static void light(int i, int v) { if (i < 0 || i > 191) return; atomic_store(&asked[i], (unsigned char)v); if (!atomic_exchange(&taken, 1)) atomic_store(&tell, 1); if (!atomic_load(&guiding)) s4_light(i, v); }
void s4_midi_light(int i, int v) { light(i, v); }
void s4_midi_release(void) { atomic_store(&taken, 0); if (!atomic_load(&guiding)) s4_lights_all(0); }
static void in(const MIDIPacketList *l, void *a, void *b) { const MIDIPacket *p = &l->packet[0]; for (UInt32 k = 0; k < l->numPackets; k++, p = MIDIPacketNext(p)) for (int i = 0; i + 2 < p->length; i += 3) { const uint8_t *m = p->data + i; if ((m[0] & 0xf0) != 0x90 && (m[0] & 0xf0) != 0x80) break; atomic_fetch_add(&got, 1);
        if (m[0] == 0x9f && m[1] == 0x7f) { atomic_store(&taken, 0); if (!atomic_load(&guiding)) s4_lights_all(0); continue; } int c = m[0] & 15, v = (m[0] & 0xf0) == 0x90 ? (m[2] + 3) / 4 : 0; if (c < 2) light(c * 128 + m[1], v > 31 ? 31 : v); } }
static MIDIPacketList *list; static uint8_t room[4096]; static MIDIPacket *at;
static void add(uint8_t a, uint8_t b, uint8_t c) { uint8_t m[3] = { a, b, c }; at = MIDIPacketListAdd(list, sizeof room, at, 0, 3, m); if (!at) { MIDIReceived(src, list); at = MIDIPacketListInit(list); at = MIDIPacketListAdd(list, sizeof room, at, 0, 3, m); } atomic_fetch_add(&sent, 1); }
static void *loop(void *x) { pthread_setname_np("S4 MIDI"); pthread_set_qos_class_self_np(QOS_CLASS_USER_INTERACTIVE, 0); uint8_t b[96], old[96] = { 0 }; uint16_t k[48], was[48]; int32_t t[11], tw[11]; int hot[48] = { 0 }, first = 1; for (int i = 0; i < 48; i++) was[i] = 0xffff; list = (MIDIPacketList *)room;
    for (;;) { usleep(1000); s4_controls_get(b, k, t); if (first) { memcpy(tw, t, sizeof tw); first = 0; } at = MIDIPacketListInit(list); if (atomic_load(&tell) && !atomic_load(&guiding)) { atomic_store(&tell, 0); usleep(300000); for (int i = 0; i < 48; i++) was[i] = 0xffff; at = MIDIPacketListInit(list); } int g = atomic_load(&guiding); unsigned long long n = atomic_load(&sent);
        for (int i = 0; i < 96; i++) if (b[i] != old[i]) { old[i] = b[i]; if (!g) { add(0x90, (uint8_t)i, b[i] ? 0x7f : 0); s4_decks_button(i, b[i] != 0); } }
        if (s4_heard()) for (int i = 0; i < 42; i++) { int d = abs((int)k[i] - (int)was[i]), edge = (k[i] < 12 || k[i] > 4083) && d > 0; if (hot[i] > 0) hot[i]--; if (was[i] == 0xffff || d >= 14 || edge || (hot[i] && d >= 3)) { if (d >= 14) hot[i] = 250; was[i] = k[i]; int v = k[i] < 12 ? 0 : k[i] > 4083 ? 16383 : (k[i] << 2) | (k[i] >> 10); if (!g) { add(0xb1, (uint8_t)i, v & 127); add(0xb0, (uint8_t)i, (uint8_t)(v >> 7)); s4_decks_knob(i, v); } } }
        for (int i = 0; i < 11; i++) { int d = t[i] - tw[i]; while (d) { int s = d > 63 ? 63 : d < -63 ? -63 : d; if (!g) { add(0xb2, (uint8_t)i, (uint8_t)(64 + s)); s4_decks_turn(i, s); } d -= s; } tw[i] = t[i]; }
        if (atomic_load(&sent) != n) MIDIReceived(src, list); s4_decks_tick(g); } }
int s4_midi_start(void) { if (client) return 1; CFStringRef n = CFSTR("Traktor Kontrol S4"); if (MIDIClientCreate(CFSTR("S4"), 0, 0, &client) || MIDISourceCreate(client, n, &src) || MIDIDestinationCreate(client, n, in, 0, &dst)) return 0;
    MIDIEndpointRef e[2] = { src, dst }; for (int i = 0; i < 2; i++) { MIDIObjectSetStringProperty(e[i], kMIDIPropertyManufacturer, CFSTR("NYS")); MIDIObjectSetStringProperty(e[i], kMIDIPropertyModel, n); MIDIObjectSetIntegerProperty(e[i], kMIDIPropertyUniqueID, 0x53344d31 + i); } s4_decks_open(client); return pthread_create(&th, 0, loop, 0) == 0; }
void s4_midi_guiding(int on) { atomic_store(&guiding, on); if (!on) { atomic_store(&tell, 1); for (int i = 0; i < 192; i++) s4_light(i, atomic_load(&taken) ? atomic_load(&asked[i]) : 0); } }
int s4_midi_taken(void) { return atomic_load(&taken); }
void s4_midi_counts(uint64_t *o, uint64_t *i) { *o = atomic_load(&sent); *i = atomic_load(&got); }
