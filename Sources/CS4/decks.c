// The S4 as an ordinary four-deck controller, for programs that only know plain MIDI (djay): a second pair of ports, "S4 for djay".
// The deck buttons, SHIFT, the touch of the wheels and the lights are done here, so the program needs no layers of its own.
//   channel 1..4 = deck A..D, channel 9 = the rest.  note n = button, n + 64 = with SHIFT
//   deck:  notes 0 play 1 cue 2 sync 4-7 cue points 8-11 samples 12 in 13 out 14 load 16 up 17 down 18 size 19 move 20 headphone 21 gain 22, 23 FX buttons
//                24 hand on the wheel 25-28 the FX unit above it: on, 1, 2, 3 29 mode 30 snap
//          control 0 wheel with the hand on it, 1 wheel at the edge, 2 wheel with SHIFT, 3 size, 4 move, 5 gain (40h + steps; + 32 with SHIFT)
//                  8 dry/wet 9-11 FX 1-3 (+ 32 with SHIFT) 16 volume 17 high 18 mid 19 low 20 filter;  pitch bend = tempo, 14 bits
//   rest:  notes 0 browse 1 browser 3 quant 4 master 5 rec 6 undo 7 play 8 size;  control 0 crossfader 1 cue mix 2 dry/wet in the middle 3 browse
//   back:  the same notes are the lights; control 30 = level 0..127, 31 = how far the track is 0..127
#include "include/s4.h"
#include "ports.h"
#include <stdatomic.h>
#include <stdlib.h>
#include <string.h>
enum { SIDE, STRIP, REST, FX, OFF = 0, DIM = 4, HALF = 12, ON = 31, SHIFT = 100, DECK = 101, SNAP = 102, NOTE_TOUCH = 24 };
static const struct { uint8_t button, kind, which, note; } KEY[] = {
    {7,SIDE,0,0},{5,SIDE,0,1},{3,SIDE,0,2},{1,SIDE,0,SHIFT},{0,SIDE,0,4},{2,SIDE,0,5},{4,SIDE,0,6},{6,SIDE,0,7},{9,SIDE,0,8},{11,SIDE,0,9},{13,SIDE,0,10},{15,SIDE,0,11},{10,SIDE,0,12},{12,SIDE,0,13},{14,SIDE,0,14},{8,SIDE,0,DECK},{16,SIDE,0,16},{17,SIDE,0,17},{18,SIDE,0,18},{19,SIDE,0,19},
    {63,SIDE,1,0},{61,SIDE,1,1},{59,SIDE,1,2},{57,SIDE,1,SHIFT},{56,SIDE,1,4},{58,SIDE,1,5},{60,SIDE,1,6},{62,SIDE,1,7},{49,SIDE,1,8},{51,SIDE,1,9},{53,SIDE,1,10},{55,SIDE,1,11},{50,SIDE,1,12},{52,SIDE,1,13},{54,SIDE,1,14},{48,SIDE,1,DECK},{40,SIDE,1,16},{41,SIDE,1,17},{42,SIDE,1,18},{43,SIDE,1,19},
    {33,STRIP,0,20},{71,STRIP,0,21},{74,STRIP,0,22},{75,STRIP,0,23},{34,STRIP,1,20},{94,STRIP,1,21},{76,STRIP,1,22},{77,STRIP,1,23},{32,STRIP,2,20},{70,STRIP,2,21},{72,STRIP,2,22},{73,STRIP,2,23},{35,STRIP,3,20},{95,STRIP,3,21},{78,STRIP,3,22},{79,STRIP,3,23},
    {65,FX,0,25},{66,FX,0,26},{67,FX,0,27},{68,FX,0,28},{69,FX,0,29},{89,FX,1,25},{90,FX,1,26},{91,FX,1,27},{92,FX,1,28},{93,FX,1,29},
    {36,REST,0,0},{28,REST,0,1},{29,REST,0,SNAP},{31,REST,0,3},{30,REST,0,4},{25,REST,0,5},{26,REST,0,6},{27,REST,0,7},{24,REST,0,8} };
static const struct { uint8_t play, cue, sync, shift, blue[4], smp[4], in, out, load, deck, up, down, master, keylock, first, second, onair, digits[2], fx; } SL[2] = {
    {25,26,27,24,{22,20,18,16},{31,30,29,28},47,46,44,45,33,32,34,35,37,36,39,{55,63},153}, {65,66,67,64,{78,76,74,72},{71,70,69,68},183,182,180,181,185,184,186,187,189,188,191,{175,167},129} };
static const struct { uint8_t pfl, on, fx[2], meter, volume, eq; } ML[4] = { {116,114,{149,148},97,2,28}, {125,122,{147,146},89,1,24}, {117,115,{151,150},105,3,32}, {124,123,{145,144},81,0,16} };

static MIDIEndpointRef src, dst; static atomic_uchar val[16][128], level[4], along[4]; static atomic_int talks, dirty; static uint8_t held[96], shown[192]; static int second[2], shift[2], touched[2], spin[2]; static float rest[2] = { -1, -1 };
static void send(int a, int b, int c) { uint8_t m[3] = { (uint8_t)a, (uint8_t)b, (uint8_t)c }, room[128]; MIDIPacketList *l = (MIDIPacketList *)room; MIDIPacketListAdd(l, sizeof room, MIDIPacketListInit(l), 0, 3, m); MIDIReceived(src, l); }
static int deck(int s) { return s + 2 * second[s]; }
static void in(const MIDIPacketList *l, void *a, void *b) { const MIDIPacket *p = &l->packet[0]; for (UInt32 k = 0; k < l->numPackets; k++, p = MIDIPacketNext(p)) for (int i = 0; i + 2 < p->length; i += 3) { const uint8_t *m = p->data + i; int t = m[0] & 0xf0, c = m[0] & 15, n = m[1] & 127, v = m[2] & 127;
        if (t == 0x90 || t == 0x80) atomic_store(&val[c][n], (unsigned char)(t == 0x90 ? v : 0)); else if (t == 0xb0) { if (c < 4 && n == 30) atomic_store(&level[c], (unsigned char)v); else if (c < 4 && n == 31) atomic_store(&along[c], (unsigned char)v); } else break; atomic_store(&talks, 1); atomic_store(&dirty, 1); } }
void s4_decks_open(MIDIClientRef client) { CFStringRef n = CFSTR("S4 for djay"); if (MIDISourceCreate(client, n, &src) || MIDIDestinationCreate(client, n, in, 0, &dst)) { src = 0; return; }
    MIDIEndpointRef e[2] = { src, dst }; for (int i = 0; i < 2; i++) { MIDIObjectSetStringProperty(e[i], kMIDIPropertyManufacturer, CFSTR("NYS")); MIDIObjectSetStringProperty(e[i], kMIDIPropertyModel, n); MIDIObjectSetIntegerProperty(e[i], kMIDIPropertyUniqueID, 0x53344d41 + i); } memset(held, 255, sizeof held); }
static void untouch(int s) { if (touched[s] == 0) return; touched[s] = 0; send(0x90 | deck(s), NOTE_TOUCH, 0); }
void s4_decks_button(int b, int down) { if (!src) return; for (size_t i = 0; i < sizeof KEY / sizeof *KEY; i++) if (KEY[i].button == b) { int w = KEY[i].which, n = KEY[i].note, side = KEY[i].kind == SIDE || KEY[i].kind == FX, sh = side ? shift[w] : shift[0] || shift[1];
            if (n == SHIFT) { shift[w] = down; atomic_store(&dirty, 1); return; } if (n == DECK) { if (down) { untouch(w); second[w] ^= 1; atomic_store(&dirty, 1); } return; }
            if (n == SNAP) { for (int c = 0; c < 4; c++) send(0x90 | c, 30, down ? 127 : 0); return; }
            // the note that went down is the one that comes up, also when SHIFT or the deck changed in between
            int c = side ? deck(w) : KEY[i].kind == STRIP ? w : 8; static uint8_t at[96]; if (down) { held[b] = (uint8_t)(n + (sh ? 64 : 0)); at[b] = (uint8_t)c; } else if (held[b] == 255) return; send(0x90 | at[b], held[b], down ? 127 : 0); if (!down) held[b] = 255; return; } }
static void control(int ch, int n, int v) { static uint8_t last[16][128], ever[16][128]; int h = v >> 7; if (ever[ch][n] && last[ch][n] == h) return; ever[ch][n] = 1; last[ch][n] = (uint8_t)h; send(0xb0 | ch, n, h); }
void s4_decks_knob(int n, int v) { if (!src) return;
    for (int c = 0; c < 4; c++) { if (n == ML[c].volume) { control(c, 16, v); return; } int i = n - ML[c].eq; if (i >= 0 && i < 4) { static const uint8_t to[4] = { 20, 19, 18, 17 }; control(c, to[i], v); return; } }
    for (int s = 0; s < 2; s++) { int i = (s ? 23 : 39) - n; if (i >= 0 && i < 4) { control(deck(s), 8 + i + (shift[s] ? 32 : 0), v); return; } if (n == (s ? 9 : 10)) { send(0xe0 | deck(s), v & 127, v >> 7); return; }
        if (n == (s ? 15 : 14)) { float x = v / 4.f; if (rest[s] < 0) rest[s] = x; float d = x - rest[s]; if (d < 0) d = -d; if (!touched[s] && d < 60) rest[s] += (x - rest[s]) * 0.05f; int on = d > (touched[s] ? 120 : 220); if (on && touched[s] != 1) { if (!touched[s]) send(0x90 | deck(s), NOTE_TOUCH, 127); touched[s] = 1; } else if (!on && touched[s] == 1) { touched[s] = 2; spin[s] = 60; } return; } }
    if (n == 6) control(8, 0, v); else if (n == 13) control(8, 1, v); else if (n == 4) control(8, 2, v); }
void s4_decks_turn(int i, int d) { if (!src) return; static const struct { uint8_t kind, which, to; } T[11] = { {SIDE,0,0},{SIDE,1,0},{REST,0,3},{SIDE,0,4},{SIDE,0,3},{SIDE,1,4},{SIDE,1,3},{STRIP,0,5},{STRIP,1,5},{STRIP,2,5},{STRIP,3,5} };
    int w = T[i].which, sh = shift[0] || shift[1]; if (i < 2) { if (touched[w] == 2) spin[w] = 60; send(0xb0 | deck(w), touched[w] ? 0 : shift[w] ? 2 : 1, 64 + d); return; } int c = T[i].kind == SIDE ? deck(w) : T[i].kind == STRIP ? w : 8; if (T[i].kind == SIDE) sh = shift[w]; send(0xb0 | c, T[i].to + (sh ? 32 : 0), 64 + d); }
static void put(uint8_t *l, int n, int v) { l[n] = (uint8_t)v; }
static void digit(uint8_t *l, int first, int d) { static const char *seg[10] = { "abcdef","bc","abged","abgcd","fgbc","afgcd","afgedc","abc","abcdefg","abcdfg" }; for (int s = 0; s < 7; s++) put(l, first - s, d >= 0 && strchr(seg[d], "defabcg"[s]) ? ON : OFF); }
/// Every millisecond. A wheel that was let go while it spins stays in the hand until it stands still.
void s4_decks_tick(int guiding) { if (!src) return; for (int s = 0; s < 2; s++) if (touched[s] == 2 && --spin[s] <= 0) untouch(s);
    static int wait; if (!atomic_load(&talks) || guiding || wait-- > 0 || !atomic_exchange(&dirty, 0)) return; wait = 8; uint8_t l[192] = { 0 };
    #define V(c, n) atomic_load(&val[c][n])
    #define LIT(c, n) (V(c, n) ? ON : DIM)
    for (int s = 0; s < 2; s++) { int c = deck(s), up = shift[s] ? 64 : 0; put(l, SL[s].play, LIT(c, up)); put(l, SL[s].cue, LIT(c, 1 + up)); put(l, SL[s].sync, LIT(c, 2 + up)); put(l, SL[s].shift, up ? ON : DIM); for (int i = 0; i < 4; i++) { put(l, SL[s].blue[i], V(c, 4 + i) ? ON : OFF); put(l, SL[s].smp[i], LIT(c, 8 + i)); }
        put(l, SL[s].in, LIT(c, 12)); put(l, SL[s].out, LIT(c, 13)); put(l, SL[s].load, V(c, 14) ? DIM : ON); put(l, SL[s].deck, second[s] ? ON : DIM); put(l, SL[s].first, second[s] ? OFF : ON); put(l, SL[s].second, second[s] ? ON : OFF); put(l, SL[s].up, LIT(c, 16)); put(l, SL[s].down, LIT(c, 17)); put(l, SL[s].keylock, V(c, 64) ? ON : OFF); put(l, SL[s].master, V(c, 66) ? ON : OFF); put(l, SL[s].onair, V(c, 0) ? ON : OFF);
        for (int i = 0; i < 5; i++) put(l, SL[s].fx + i, LIT(c, 25 + i)); if (V(c, 14)) { int n = atomic_load(&along[c]) * 100 / 128; digit(l, SL[s].digits[0], n / 10); digit(l, SL[s].digits[1], n % 10); } }
    for (int c = 0; c < 4; c++) { put(l, ML[c].pfl, LIT(c, 20)); put(l, ML[c].on, V(c, 14) ? ON : OFF); put(l, ML[c].fx[0], LIT(c, 22)); put(l, ML[c].fx[1], LIT(c, 23)); int v = atomic_load(&level[c]); for (int i = 0; i < 7; i++) put(l, ML[c].meter + i, v * 7 > i * 127 + 40 ? ON : OFF); }
    put(l, 13, ON); put(l, 113, LIT(0, 30)); put(l, 14, V(0, 30) ? ON : OFF); put(l, 120, LIT(8, 3)); put(l, 10, V(8, 3) ? ON : OFF); put(l, 121, LIT(8, 1)); put(l, 118, LIT(8, 5));
    static int began; if (!began || !s4_midi_taken()) { memset(shown, 255, sizeof shown); began = 1; } for (int i = 0; i < 192; i++) if (l[i] != shown[i]) { shown[i] = l[i]; s4_midi_light(i, l[i]); } }
/// The program is gone: let go of the lights.
void s4_decks_gone(void) { if (!atomic_exchange(&talks, 0)) return; memset(val, 0, sizeof val); memset(level, 0, sizeof level); memset(along, 0, sizeof along); s4_midi_release(); }
int s4_decks_talks(void) { return atomic_load(&talks); }
