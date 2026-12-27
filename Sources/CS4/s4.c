#include "include/s4.h"
#include "include/s4_shared.h"
#include <CoreFoundation/CoreFoundation.h>
#include <IOKit/IOKitLib.h>
#include <IOKit/IOCFPlugIn.h>
#include <IOKit/usb/IOUSBLib.h>
#include <mach/mach.h>
#include <mach/mach_time.h>
#include <mach/thread_policy.h>
#include <math.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <fcntl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>

#define NIN 32          // 1 ms reads waiting: how long macOS may keep us waiting before sound is lost
#define NOUT 64
#define SLOTS 8         // microframes in 1 ms
#define SLOT 512
#define AHEAD 12        // ms between the plan and the wire: macOS was seen to hold us up 4 ms (7.7 ms once) with all cores busy

typedef IOUSBInterfaceInterface300 **Intf; typedef IOUSBDeviceInterface320 **Dev;
typedef struct { int k; uint8_t *buf; IOUSBIsocFrame f[SLOTS]; int busy; } Xfer;

static double clockScale(void) { static double s = 0; if (s == 0) { mach_timebase_info_data_t t; mach_timebase_info(&t); s = (double)t.numer / t.denom / 1e9; } return s; }
static double now(void) { return mach_absolute_time() * clockScale(); }

// ---- shared with other threads
static atomic_int wanted, state, alive;
static pthread_t thread; static pthread_mutex_t lifeLock = PTHREAD_MUTEX_INITIALIZER;
static atomic_uchar wish[192], buttons[96]; static atomic_ushort knobs[48]; static atomic_int turns[11];
static s4_event events[1024]; static atomic_uint evHead, evTail;
static struct { atomic_ullong frames, pin, pout, lost, refused, late, alarms, layout, restarts, dry, opens, lights, controls; atomic_int error; } st;
static _Atomic float worst, inPeak[4], outPeak[4]; static _Atomic double measured; static const char *_Atomic step = ""; static atomic_int clearAsked;
static _Atomic double since; static atomic_int heard;

// ---- the sound that is played: what programs play on the sound card, and beeps
static s4_shared *mem; static uint64_t pos; static struct { atomic_int go; int ch; float hz, level, secs; } beepAsk; static struct { int ch; long at, n; float hz, level; } beep;
static float *_Atomic tape; static atomic_long tapeAt; static long tapeSize; static _Atomic float gain[2] = { 1, 1 }; static float g[2] = { 1, 1 };
static int makeMem(void) { if (mem) return 1; mode_t u = umask(0); for (int i = 0; i < 2 && !mem; i++) { int fd = shm_open(S4_SHM, O_CREAT | O_RDWR, 0666); if (fd < 0) break; struct stat s = { 0 }; fstat(fd, &s); if (s.st_size == 0) ftruncate(fd, sizeof(s4_shared)); else if (s.st_size < (off_t)sizeof(s4_shared)) { close(fd); shm_unlink(S4_SHM); continue; } // an older version made it
        void *m = mmap(0, sizeof(s4_shared), PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0); close(fd); if (m != MAP_FAILED) mem = m; } umask(u); if (!mem) return 0; atomic_store(&mem->beat, 0); mem->bytes = sizeof(s4_shared); mem->magic = S4_MAGIC; mlock(mem, sizeof(s4_shared)); return 1; }

// The clock of the S4, smoothed: when was frame `pos` there? (a delay-locked loop; the calls themselves come up to a millisecond late)
static struct { double at, per, b, c; int n; uint64_t zero; int out; } dll;
static void tick(double t, int n) { if (!dll.n) { dll.at = t; dll.per = 1.0 / S4_RATE; } else { double bw = dll.n < 600 ? 2.0 : 0.05, w = 2 * M_PI * bw * n / S4_RATE; double want = dll.at + dll.per * n, e = t - want, lim = dll.n < 600 ? 0.01 : 0.001; e = e > lim ? lim : e < -lim ? -lim : e; dll.at = want + e * w * 1.414; dll.per += e * w * w / n; } dll.n++; pos += (uint64_t)n;
    uint64_t z = pos / S4_PERIOD * S4_PERIOD; if (dll.n < 900) return; if (!dll.out || z != dll.zero) { uint32_t l = atomic_load(&mem->lock) + 1; atomic_store(&mem->lock, l | 1); atomic_store(&mem->zeroFrame, z); atomic_store(&mem->zeroTime, (uint64_t)((dll.at - (double)(pos - z) * dll.per) / clockScale())); if (!dll.out) { uint32_t s = atomic_load(&mem->seed) + 1; atomic_store(&mem->seed, s ? s : 1); } atomic_store(&mem->lock, (l | 1) + 1); dll.zero = z; dll.out = 1; atomic_store(&measured, 1 / dll.per); }
    atomic_store(&mem->beat, mach_absolute_time()); }

/// `n` frames of 4 channels. Real time: no locks, no memory, no system calls.
static void render(float *out, int n) {
    uint64_t w = atomic_load_explicit(&mem->written, memory_order_acquire); int playing = dll.out && atomic_load(&mem->users) > 0 && w + 4096 > pos && w < pos + S4_RING; if (playing && w < pos + (uint64_t)n) atomic_fetch_add(&st.dry, 1);
    for (int i = 0; i < n; i++) { float *r = mem->ring[(pos + (uint64_t)i) % S4_RING]; for (int c = 0; c < 4; c++) { float aim = atomic_load(&gain[c / 2]); if (c == 0 || c == 2) g[c / 2] += (aim - g[c / 2]) * 0.002f; out[i * 4 + c] = r[c] * g[c / 2]; r[c] = 0; } }
    if (atomic_load_explicit(&beepAsk.go, memory_order_acquire)) { beep.ch = beepAsk.ch; beep.hz = beepAsk.hz; beep.level = beepAsk.level; beep.n = (long)(beepAsk.secs * S4_RATE); beep.at = 0; atomic_store(&beepAsk.go, 0); }
    for (int i = 0; i < n && beep.at < beep.n; i++, beep.at++) { double u = (double)beep.at / S4_RATE, left = (double)(beep.n - beep.at) / S4_RATE, e = fmin(1, fmin(u / 0.02, left / 0.05)); out[i * 4 + beep.ch] += (float)(sin(2 * M_PI * beep.hz * u) * beep.level * e); }
    for (int c = 0; c < 4; c++) { float pk = atomic_load(&outPeak[c]) * 0.9985f; for (int i = 0; i < n; i++) { float v = fabsf(out[i * 4 + c]); if (v > pk) pk = v; } atomic_store(&outPeak[c], pk); }
    float *t = atomic_load(&tape); long at = atomic_load(&tapeAt); if (t && at + n <= tapeSize) { memcpy(t + at * 4, out, sizeof(float) * 4 * (size_t)n); atomic_store(&tapeAt, at + n); }
}
void s4_tape(float *b, long frames) { atomic_store(&tape, NULL); usleep(5000); tapeSize = frames; atomic_store(&tapeAt, 0); atomic_store(&tape, b); }
long s4_taped(void) { return atomic_load(&tapeAt); }
void s4_gain(float m, float p) { atomic_store(&gain[0], m); atomic_store(&gain[1], p); }
void s4_beep(int ch, float hz, float level, float secs) { if (ch < 0 || ch > 3) return; beepAsk.ch = ch; beepAsk.hz = hz; beepAsk.level = level; beepAsk.secs = secs; atomic_store_explicit(&beepAsk.go, 1, memory_order_release); }

// ---- USB, all on one thread
static Intf intf; static Dev dev; static CFRunLoopSourceRef source; static uint8_t pIn1, pOut1, pIn2, pIn4, pOut6, pOut8;
static Xfer in[NIN], out[NOUT]; static uint8_t b1[64], b4[512], bl[8][2]; static int lightBusy[8], lightNext; static uint8_t shown[192]; static int inFlight, gone, stopping, answer;
static uint64_t inFrame, outFrame; static double lastIn, startedAt; static int alarmRun; static uint8_t c4[8][16]; static int have4[8];

static void fail(const char *w, IOReturn r) { atomic_store(&step, w); atomic_store(&st.error, (int)r); }
static uint64_t busFrame(void) { UInt64 f = 0; AbsoluteTime t; (*intf)->GetBusFrameNumber(intf, &f, &t); return f; }
static void readIn(Xfer *x); static void read1(void); static void read4(void);

static void press(int i, int down) { atomic_store(&buttons[i], (unsigned char)down); unsigned h = atomic_load(&evHead); if (h - atomic_load(&evTail) < 1024) { events[h & 1023] = (s4_event){ (uint8_t)i, (uint8_t)down }; atomic_store_explicit(&evHead, h + 1, memory_order_release); } }
static void parse4(const uint8_t *b, int n) { for (; n >= 16; b += 16, n -= 16) { int id = b[0] << 8 | b[1]; if (id > 7) return; uint8_t *o = c4[id]; int first = !have4[id];
        if (id == 0) { for (int i = 0; i < 96; i++) { int v = b[4 + i / 8] >> (i % 8) & 1, was = first ? 0 : o[4 + i / 8] >> (i % 8) & 1; if (v != was) press(i, v); } }
        else if (id == 1) { if (!first) { int A[2] = { o[9] | (o[8] & 3) << 8, o[13] | (o[12] & 3) << 8 }, B[2] = { b[9] | (b[8] & 3) << 8, b[13] | (b[12] & 3) << 8 }; for (int i = 0; i < 2; i++) atomic_fetch_add(&turns[i], ((B[i] - A[i] + 1536) & 1023) - 512);
                #define N9(x) { x[3] & 15, x[4] >> 4, x[4] & 15, x[5] >> 4, x[5] & 15, x[6] >> 4, x[6] & 15, x[7] >> 4, x[7] & 15 }
                int e[9] = N9(b), f[9] = N9(o); for (int i = 0; i < 9; i++) atomic_fetch_add(&turns[2 + i], ((e[i] - f[i] + 24) & 15) - 8); } }
        else for (int k = 1; k < 8; k++) atomic_store(&knobs[(id - 2) * 7 + k - 1], (unsigned short)((b[k * 2] << 8 | b[k * 2 + 1]) & 0xfff));
        memcpy(o, b, 16); have4[id] = 1; if (id == 7) atomic_store(&heard, 1); } }

static void lightDone(void *ref, IOReturn r, void *a) { inFlight--; lightBusy[(long)ref] = 0; if (r == kIOReturnSuccess) atomic_fetch_add(&st.lights, 1); else shown[bl[(long)ref][0]] = 255; }
static void pumpLights(void) { for (int s = 0; s < 8; s++) { if (lightBusy[s]) continue; int i = -1; for (int k = 0; k < 192; k++) { int j = (lightNext + k) % 192; if (shown[j] != atomic_load(&wish[j])) { i = j; break; } } if (i < 0) return;
        lightNext = i + 1; uint8_t v = atomic_load(&wish[i]); bl[s][0] = (uint8_t)i; bl[s][1] = v; shown[i] = v; lightBusy[s] = 1; inFlight++; if ((*intf)->WritePipeAsync(intf, pOut8, bl[s], 2, lightDone, (void *)(long)s)) { inFlight--; lightBusy[s] = 0; shown[i] = 255; return; } } }

static void outDone(void *ref, IOReturn r, void *a) { Xfer *x = ref; inFlight--; x->busy = 0; if (stopping || gone) return; for (int i = 0; i < SLOTS; i++) if (x->f[i].frReqCount) { if (x->f[i].frStatus && x->f[i].frStatus != kIOReturnUnderrun) atomic_fetch_add(&st.lost, 1); else atomic_fetch_add(&st.pout, 1); } }
static void send(int packets, int size) { // as much sound back as came in, in packets of the same size
    static const int at[SLOTS] = { 7, 5, 3, 1, 6, 2, 4, 0 }; Xfer *x = 0; for (int i = 0; i < NOUT; i++) if (!out[i].busy) { x = &out[i]; break; } if (!x) { atomic_fetch_add(&st.refused, 1); return; }
    for (int i = 0; i < SLOTS; i++) x->f[i] = (IOUSBIsocFrame){ 0, 0, 0 }; for (int i = 0; i < packets; i++) x->f[at[i]].frReqCount = (UInt16)size; // never an empty last slot: macOS refuses that
    int n = packets * size / 16; float s[SLOTS * SLOT / 16 * 4]; render(s, n);
    for (int i = 0; i < n * 4; i++) { float v = s[i]; v = v > 1 ? 1 : v < -1 ? -1 : v; int q = (int)(v * 8388607.0f); uint8_t *b = x->buf + i * 4; b[0] = (uint8_t)(q >> 16); b[1] = (uint8_t)(q >> 8); b[2] = (uint8_t)q; b[3] = i & 3; }
    uint64_t f = busFrame(); if (outFrame < f + 2) { if (outFrame) atomic_fetch_add(&st.late, 1); outFrame = f + AHEAD; }
    x->busy = 1; inFlight++; IOReturn r = (*intf)->WriteIsochPipeAsync(intf, pOut6, x->buf, outFrame, SLOTS, x->f, outDone, x); outFrame++; if (r) { inFlight--; x->busy = 0; atomic_fetch_add(&st.refused, 1); fail("sending sound", r); } }

static void inDone(void *ref, IOReturn r, void *a) { Xfer *x = ref; inFlight--; if (stopping || gone) return; if (r == kIOReturnNoDevice || r == kIOReturnNotResponding || r == kIOReturnAborted) { gone = 1; fail("sound coming in", r); return; }
    double t = now(), gap = (t - lastIn) * 1000; if (lastIn > 0 && t - startedAt > 0.5 && gap > atomic_load(&worst)) atomic_store(&worst, (float)gap); lastIn = t;
    int packets = 0, size = 0, settled = t - startedAt > 0.2, alarm = 0;
    for (int p = 0; p < SLOTS; p++) { int l = x->f[p].frActCount; if (x->f[p].frStatus && x->f[p].frStatus != kIOReturnUnderrun) { atomic_fetch_add(&st.lost, 1); continue; } if (!l) continue; const uint8_t *b = x->buf + p * SLOT; packets++; size = l; atomic_fetch_add(&st.pin, 1);
        if (l % 16) { atomic_fetch_add(&st.layout, 1); continue; } atomic_fetch_add(&st.frames, (unsigned)l / 16);
        int wrong = 0; for (int i = 0; i < l; i += 4) { int c = (i / 4) & 3; if ((b[i + 3] & 0x3f) != c) wrong = 1; if (b[i + 3] & 0x80) alarm = 1; } if (wrong) { if (settled) atomic_fetch_add(&st.layout, 1); continue; }
        for (int c = 0; c < 4; c++) { float pk = atomic_load(&inPeak[c]) * 0.9997f; for (int i = c * 4; i < l; i += 16) { float v = fabsf((float)((int8_t)b[i] * 65536 + b[i + 1] * 256 + b[i + 2]) / 8388608.0f); if (v > pk) pk = v; } atomic_store(&inPeak[c], pk); } }
    if (alarm) { if (settled && !alarmRun) atomic_fetch_add(&st.alarms, 1); alarmRun++; } else alarmRun = 0;
    if (packets) { int n = packets * size / 16; send(packets, size); tick(t, n); } pumpLights(); readIn(x); }
static void readIn(Xfer *x) { for (int i = 0; i < SLOTS; i++) x->f[i] = (IOUSBIsocFrame){ 0, SLOT, 0 };
    for (int tries = 0; tries < 2; tries++) { inFlight++; IOReturn r = (*intf)->ReadIsochPipeAsync(intf, pIn2, x->buf, inFrame, SLOTS, x->f, inDone, x); if (!r) { inFrame++; return; } inFlight--; if (r == kIOReturnIsoTooOld || r == kIOReturnIsoTooNew) { atomic_fetch_add(&st.late, 1); inFrame = busFrame() + 4; } else { fail("reading sound", r); gone = 1; return; } } gone = 1; }

static void done1(void *ref, IOReturn r, void *a) { inFlight--; if (stopping || gone) return; if (r) { gone = 1; fail("messages", r); return; } if ((long)a >= 2 && b1[0] == 9) answer = b1[1]; read1(); }
static void read1(void) { inFlight++; IOReturn r = (*intf)->ReadPipeAsync(intf, pIn1, b1, sizeof b1, done1, 0); if (r) { inFlight--; gone = 1; fail("messages", r); } }
static void done4(void *ref, IOReturn r, void *a) { inFlight--; if (stopping || gone) return; if (r) { gone = 1; fail("controls", r); return; } parse4(b4, (int)(long)a); atomic_fetch_add(&st.controls, 1); read4(); }
static void read4(void) { inFlight++; IOReturn r = (*intf)->ReadPipeAsync(intf, pIn4, b4, sizeof b4, done4, 0); if (r) { inFlight--; gone = 1; fail("controls", r); } }

static void spin(double s) { double e = now() + s; while (now() < e) CFRunLoopRunInMode(kCFRunLoopDefaultMode, e - now(), true); }
static void *plugin(io_service_t s, CFUUIDRef type, CFUUIDRef id) { IOCFPlugInInterface **p = 0; SInt32 score; void *o = 0; if (IOCreatePlugInInterfaceForService(s, type, kIOCFPlugInInterfaceID, &p, &score) || !p) return 0; (*p)->QueryInterface(p, CFUUIDGetUUIDBytes(id), (LPVOID *)&o); (*p)->Release(p); return o; }
static void shut(void) { stopping = 1; if (intf) { uint8_t p[] = { pIn1, pIn2, pIn4, pOut6, pOut8, pOut1 }; for (int i = 0; i < 6; i++) if (p[i]) (*intf)->AbortPipe(intf, p[i]); for (int i = 0; i < 100 && inFlight > 0; i++) spin(0.01);
        if (!gone) (*intf)->SetAlternateInterface(intf, 0); if (source) { CFRunLoopRemoveSource(CFRunLoopGetCurrent(), source, kCFRunLoopDefaultMode); CFRelease(source); source = 0; } (*intf)->USBInterfaceClose(intf); (*intf)->Release(intf); intf = 0; }
    if (dev) { (*dev)->Release(dev); dev = 0; } inFlight = 0; stopping = 0; for (int i = 0; i < 96; i++) if (atomic_load(&buttons[i])) press(i, 0); }

/// Nothing is written to the S4 but the start-up, lights and sound. 1 = running.
static int openS4(void) {
    CFMutableDictionaryRef m = IOServiceMatching(kIOUSBDeviceClassName); int v = 0x17cc, p = 0xbaff; CFNumberRef nv = CFNumberCreate(0, kCFNumberIntType, &v), np = CFNumberCreate(0, kCFNumberIntType, &p); CFDictionarySetValue(m, CFSTR(kUSBVendorID), nv); CFDictionarySetValue(m, CFSTR(kUSBProductID), np); CFRelease(nv); CFRelease(np);
    io_service_t s = IOServiceGetMatchingService(kIOMainPortDefault, m); if (!s) { atomic_store(&state, S4_NONE); return 0; } atomic_store(&state, S4_STARTING); IOReturn r;
    dev = plugin(s, kIOUSBDeviceUserClientTypeID, kIOUSBDeviceInterfaceID320); IOObjectRelease(s); if (!dev) { fail("opening", -1); return 0; }
    UInt8 cfg = 0; (*dev)->GetConfiguration(dev, &cfg); if (cfg != 1) { r = (*dev)->USBDeviceOpen(dev); if (r) { fail("opening", r); atomic_store(&state, r == kIOReturnExclusiveAccess ? S4_BUSY : S4_FAILED); return 0; } r = (*dev)->SetConfiguration(dev, 1); (*dev)->USBDeviceClose(dev); if (r) { fail("switching on", r); return 0; } }
    io_service_t is = 0; for (int i = 0; i < 40 && !is; i++) { IOUSBFindInterfaceRequest q = { kIOUSBFindInterfaceDontCare, kIOUSBFindInterfaceDontCare, kIOUSBFindInterfaceDontCare, kIOUSBFindInterfaceDontCare }; io_iterator_t it; if (!(*dev)->CreateInterfaceIterator(dev, &q, &it)) { is = IOIteratorNext(it); IOObjectRelease(it); } if (!is) usleep(25000); } if (!is) { fail("finding its interface", -1); return 0; }
    intf = plugin(is, kIOUSBInterfaceUserClientTypeID, kIOUSBInterfaceInterfaceID300); IOObjectRelease(is); if (!intf) { fail("its interface", -1); return 0; }
    r = (*intf)->USBInterfaceOpen(intf); if (r) { fail("claiming", r); atomic_store(&state, r == kIOReturnExclusiveAccess ? S4_BUSY : S4_FAILED); (*intf)->Release(intf); intf = 0; return 0; }
    gone = stopping = inFlight = alarmRun = 0; if ((r = (*intf)->SetAlternateInterface(intf, 1))) { fail("its sound mode", r); return 0; }
    UInt8 n = 0; pIn1 = pOut1 = pIn2 = pIn4 = pOut6 = pOut8 = 0; (*intf)->GetNumEndpoints(intf, &n); for (UInt8 i = 1; i <= n; i++) { UInt8 d, num, t, iv; UInt16 mx; if ((*intf)->GetPipeProperties(intf, i, &d, &num, &t, &mx, &iv)) continue; if (d == kUSBIn) { if (num == 1) pIn1 = i; if (num == 2) pIn2 = i; if (num == 4) pIn4 = i; } else { if (num == 1) pOut1 = i; if (num == 6) pOut6 = i; if (num == 8) pOut8 = i; } }
    if (!pIn1 || !pOut1 || !pIn2 || !pIn4 || !pOut6 || !pOut8) { fail("its connections", n); return 0; }
    if ((r = (*intf)->CreateInterfaceAsyncEventSource(intf, &source))) { fail("listening", r); return 0; } CFRunLoopAddSource(CFRunLoopGetCurrent(), source, kCFRunLoopDefaultMode);
    memset(have4, 0, sizeof have4); atomic_store(&heard, 0); memset(shown, 255, sizeof shown); memset(lightBusy, 0, sizeof lightBusy); for (int i = 0; i < NOUT; i++) out[i].busy = 0; read1(); read4();
    uint8_t c[8] = { 0x0b, 1, 10, 5 }; if ((r = (*intf)->WritePipeTO(intf, pOut1, c, 4, 300, 500))) { fail("asking for its controls", r); return 0; } spin(0.03);
    uint8_t a[6] = { 9, 0, 2, 160, 0, 1 }; /* 44.1 kHz, 24 bit, 160 bytes a packet, one packet at a time */ answer = -1; if ((r = (*intf)->WritePipeTO(intf, pOut1, a, 6, 300, 500))) { fail("setting the sound", r); return 0; }
    for (int i = 0; i < 100 && answer < 0 && !gone; i++) spin(0.01); if (answer != 1) { fail("setting the sound", answer); return 0; }
    atomic_store(&st.error, 0); atomic_store(&step, "");
    lastIn = 0; startedAt = now(); outFrame = 0; pos = 0; memset(&dll, 0, sizeof dll); memset(mem->ring, 0, sizeof mem->ring); atomic_store(&mem->written, 0); inFrame = busFrame() + 10; for (int i = 0; i < NIN && !gone; i++) readIn(&in[i]); if (gone) return 0;
    atomic_fetch_add(&st.opens, 1); atomic_store(&state, S4_RUNNING); return 1; }

static void *life(void *none) { pthread_setname_np("S4"); for (int i = 0; i < NIN; i++) if (!in[i].buf) in[i].buf = calloc(SLOTS, SLOT); for (int i = 0; i < NOUT; i++) if (!out[i].buf) out[i].buf = calloc(SLOTS, SLOT);
    thread_time_constraint_policy_data_t p = { (uint32_t)(0.001 / clockScale()), (uint32_t)(0.0003 / clockScale()), (uint32_t)(0.0009 / clockScale()), 1 }; thread_policy_set(mach_thread_self(), THREAD_TIME_CONSTRAINT_POLICY, (thread_policy_t)&p, THREAD_TIME_CONSTRAINT_POLICY_COUNT);
    while (atomic_load(&wanted)) { if (!openS4()) { gone = 1; shut(); for (int i = 0; i < 25 && atomic_load(&wanted); i++) usleep(20000); continue; }
        int why = 0; while (atomic_load(&wanted) && !gone) { CFRunLoopRunInMode(kCFRunLoopDefaultMode, 0.05, false); if (now() - (lastIn > 0 ? lastIn : startedAt) > 0.4) { fail("sound stopped", 0); why = 1; break; } if (alarmRun > 60) { fail("sound out of step", 0); why = 1; break; }
            if (atomic_exchange(&clearAsked, 0)) { atomic_ullong *z[] = { &st.frames, &st.pin, &st.pout, &st.lost, &st.refused, &st.late, &st.alarms, &st.layout, &st.restarts, &st.dry, &st.lights, &st.controls }; for (int i = 0; i < 12; i++) atomic_store(z[i], 0); atomic_store(&worst, 0); atomic_store(&since, now()); } }
        if (why == 1) atomic_fetch_add(&st.restarts, 1);
        if (!atomic_load(&wanted)) atomic_store(&mem->beat, 0); if (!atomic_load(&wanted) && !gone) { for (int i = 0; i < 192; i++) atomic_store(&wish[i], 0); spin(0.12); } atomic_store(&state, S4_STARTING); shut(); }
    atomic_store(&state, S4_NONE); return 0; }

int s4_start(void) { pthread_mutex_lock(&lifeLock); int ok = makeMem(); if (ok && !atomic_load(&alive)) { atomic_store(&wanted, 1); atomic_store(&alive, 1); atomic_store(&since, now()); pthread_create(&thread, 0, life, 0); } pthread_mutex_unlock(&lifeLock); return ok; }
void s4_stop(void) { pthread_mutex_lock(&lifeLock); if (atomic_load(&alive)) { atomic_store(&wanted, 0); pthread_join(thread, 0); atomic_store(&alive, 0); } pthread_mutex_unlock(&lifeLock); }
void s4_stats_clear(void) { atomic_store(&clearAsked, 1); }
void s4_stats_get(s4_stats *o) { memset(o, 0, sizeof *o); o->state = atomic_load(&state);  o->seconds = now() - atomic_load(&since); o->frames = atomic_load(&st.frames); o->packetsIn = atomic_load(&st.pin); o->packetsOut = atomic_load(&st.pout); o->lost = atomic_load(&st.lost); o->refused = atomic_load(&st.refused); o->late = atomic_load(&st.late); o->alarms = atomic_load(&st.alarms); o->layout = atomic_load(&st.layout); o->restarts = atomic_load(&st.restarts); o->dry = atomic_load(&st.dry); o->opens = atomic_load(&st.opens); o->lights = atomic_load(&st.lights); o->controls = atomic_load(&st.controls); o->worstGap = atomic_load(&worst); for (int i = 0; i < 4; i++) { o->inPeak[i] = atomic_load(&inPeak[i]); o->outPeak[i] = atomic_load(&outPeak[i]); } o->clock = atomic_load(&measured); if (mem) { o->users = atomic_load(&mem->users); o->loads = (int)atomic_load(&mem->loads); } o->error = atomic_load(&st.error); strlcpy(o->step, atomic_load(&step), sizeof o->step); }
int s4_event_next(s4_event *o) { unsigned t = atomic_load(&evTail); if (t == atomic_load_explicit(&evHead, memory_order_acquire)) return 0; *o = events[t & 1023]; atomic_store(&evTail, t + 1); return 1; }
int s4_heard(void) { return atomic_load(&heard); }
void s4_lights_get(uint8_t l[192]) { for (int i = 0; i < 192; i++) l[i] = atomic_load(&wish[i]); }
void s4_controls_get(uint8_t b[96], uint16_t k[48], int32_t t[11]) { for (int i = 0; i < 96; i++) b[i] = atomic_load(&buttons[i]); for (int i = 0; i < 48; i++) k[i] = atomic_load(&knobs[i]); for (int i = 0; i < 11; i++) t[i] = atomic_load(&turns[i]); }
void s4_light(int i, int v) { if (i >= 0 && i < 192) atomic_store(&wish[i], (unsigned char)(v < 0 ? 0 : v > 31 ? 31 : v)); }
void s4_lights_all(int v) { for (int i = 0; i < 192; i++) s4_light(i, v); }
