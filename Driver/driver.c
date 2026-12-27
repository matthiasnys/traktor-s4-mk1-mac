// "Traktor Kontrol S4" as a sound card: 4 outputs, 44.1 kHz. It only passes sound and time through shared memory; the S4 app does the USB work.
#include <CoreAudio/AudioServerPlugIn.h>
#include <dispatch/dispatch.h>
#include <fcntl.h>
#include <mach/mach_time.h>
#include <pthread.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>
#include "../Sources/CS4/include/s4_shared.h"

enum { PLUGIN = kAudioObjectPlugInObject, DEVICE = 2, STREAM = 3 };
#define UID CFSTR("com.nysstudio.s4.mk1")
static AudioServerPlugInHostRef host; static atomic_uint refs = 1; static atomic_int visible, running; static s4_shared *_Atomic mem; static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER; static dispatch_source_t timer; static double second;

static int fresh(s4_shared *m) { if (!m || m->magic != S4_MAGIC || m->bytes != sizeof *m) return 0; uint64_t b = atomic_load(&m->beat), n = mach_absolute_time(); return b && atomic_load(&m->seed) && (n < b || (double)(n - b) < 1.2 * second); }
static void look(void) { s4_shared *m = atomic_load(&mem); if (!fresh(m)) { int fd = shm_open(S4_SHM, O_RDWR, 0); if (fd >= 0) { struct stat s; if (!fstat(fd, &s) && s.st_size >= (off_t)sizeof(s4_shared)) { s4_shared *k = mmap(0, sizeof *k, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0); if (k != MAP_FAILED) { if (fresh(k)) { m = k; atomic_store(&mem, k); atomic_fetch_add(&k->loads, 1); atomic_store(&k->users, atomic_load(&running)); } else munmap(k, sizeof *k); } } close(fd); } } // an old one stays mapped: sound may still be in it
    int v = fresh(m); if (v != atomic_exchange(&visible, v) && host) { AudioObjectPropertyAddress a[2] = { { kAudioPlugInPropertyDeviceList, kAudioObjectPropertyScopeGlobal, 0 }, { kAudioObjectPropertyOwnedObjects, kAudioObjectPropertyScopeGlobal, 0 } }; host->PropertiesChanged(host, PLUGIN, 2, a); } }

static AudioStreamBasicDescription format(void) { return (AudioStreamBasicDescription){ S4_RATE, kAudioFormatLinearPCM, kAudioFormatFlagIsFloat | kAudioFormatFlagsNativeEndian | kAudioFormatFlagIsPacked, 4 * S4_CH, 1, 4 * S4_CH, S4_CH, 32, 0 }; }
#define GIVE(type, value) do { *size = sizeof(type); if (out) { if (max < sizeof(type)) return kAudioHardwareBadPropertySizeError; *(type *)out = (value); } return 0; } while (0)
#define LIST(type, count, ...) do { type l_[] = { __VA_ARGS__ }; UInt32 c_ = (count); if (out) { UInt32 f_ = max / sizeof(type); if (c_ > f_) c_ = f_; memcpy(out, l_, c_ * sizeof(type)); } *size = c_ * sizeof(type); return 0; } while (0)
/// One answer for has / size / get. `out` 0 = only the size.
static OSStatus answer(AudioObjectID o, const AudioObjectPropertyAddress *a, UInt32 qn, const void *q, UInt32 max, UInt32 *size, void *out) {
    int v = atomic_load(&visible), outs = a->mScope != kAudioObjectPropertyScopeInput;
    if (o == PLUGIN) switch (a->mSelector) {
        case kAudioObjectPropertyBaseClass: GIVE(AudioClassID, kAudioObjectClassID);
        case kAudioObjectPropertyClass: GIVE(AudioClassID, kAudioPlugInClassID);
        case kAudioObjectPropertyOwner: GIVE(AudioObjectID, kAudioObjectUnknown);
        case kAudioObjectPropertyManufacturer: GIVE(CFStringRef, CFSTR("NYS"));
        case kAudioObjectPropertyOwnedObjects: case kAudioPlugInPropertyDeviceList: LIST(AudioObjectID, v ? 1 : 0, DEVICE);
        case kAudioPlugInPropertyBoxList: *size = 0; return 0;
        case kAudioPlugInPropertyTranslateUIDToBox: GIVE(AudioObjectID, kAudioObjectUnknown);
        case kAudioPlugInPropertyTranslateUIDToDevice: GIVE(AudioObjectID, v && qn == sizeof(CFStringRef) && q && *(CFStringRef *)q && CFEqual(*(CFStringRef *)q, UID) ? DEVICE : kAudioObjectUnknown);
        case kAudioPlugInPropertyResourceBundle: GIVE(CFStringRef, CFSTR("")); }
    if (o == DEVICE) switch (a->mSelector) {
        case kAudioObjectPropertyBaseClass: GIVE(AudioClassID, kAudioObjectClassID);
        case kAudioObjectPropertyClass: GIVE(AudioClassID, kAudioDeviceClassID);
        case kAudioObjectPropertyOwner: GIVE(AudioObjectID, PLUGIN);
        case kAudioObjectPropertyName: GIVE(CFStringRef, CFSTR("Traktor Kontrol S4"));
        case kAudioObjectPropertyManufacturer: GIVE(CFStringRef, CFSTR("NYS"));
        case kAudioObjectPropertyOwnedObjects: case kAudioDevicePropertyStreams: LIST(AudioObjectID, outs ? 1 : 0, STREAM);
        case kAudioObjectPropertyControlList: *size = 0; return 0;
        case kAudioObjectPropertyElementName: if (a->mElement < 1 || a->mElement > S4_CH || !outs) return kAudioHardwareUnknownPropertyError; { CFStringRef n[] = { CFSTR("Main left"), CFSTR("Main right"), CFSTR("Headphone left"), CFSTR("Headphone right") }; GIVE(CFStringRef, n[a->mElement - 1]); }
        case kAudioDevicePropertyDeviceUID: GIVE(CFStringRef, UID);
        case kAudioDevicePropertyModelUID: GIVE(CFStringRef, CFSTR("com.nysstudio.s4.mk1.model"));
        case kAudioDevicePropertyTransportType: GIVE(UInt32, kAudioDeviceTransportTypeVirtual);
        case kAudioDevicePropertyRelatedDevices: LIST(AudioObjectID, 1, DEVICE);
        case kAudioDevicePropertyClockDomain: GIVE(UInt32, 0);
        case kAudioDevicePropertyDeviceIsAlive: GIVE(UInt32, v ? 1 : 0);
        case kAudioDevicePropertyDeviceIsRunning: GIVE(UInt32, atomic_load(&running) > 0);
        case kAudioDevicePropertyDeviceCanBeDefaultDevice: case kAudioDevicePropertyDeviceCanBeDefaultSystemDevice: GIVE(UInt32, outs ? 1 : 0);
        case kAudioDevicePropertyLatency: GIVE(UInt32, outs ? 330 : 0);     // the queue to the S4
        case kAudioDevicePropertySafetyOffset: GIVE(UInt32, outs ? 132 : 0); // the app reads up to 3 ms ahead of the plan at worst
        case kAudioDevicePropertyNominalSampleRate: GIVE(Float64, S4_RATE);
        case kAudioDevicePropertyAvailableNominalSampleRates: LIST(AudioValueRange, 1, { S4_RATE, S4_RATE });
        case kAudioDevicePropertyIsHidden: GIVE(UInt32, 0);
        case kAudioDevicePropertyZeroTimeStampPeriod: GIVE(UInt32, S4_PERIOD);
        case kAudioDevicePropertyPreferredChannelsForStereo: LIST(UInt32, 2, 1, 2);
        case kAudioDevicePropertyPreferredChannelLayout: { UInt32 n = offsetof(AudioChannelLayout, mChannelDescriptions) + S4_CH * sizeof(AudioChannelDescription); *size = n; if (!out) return 0; if (max < n) return kAudioHardwareBadPropertySizeError; AudioChannelLayout *l = out; memset(l, 0, n); l->mChannelLayoutTag = kAudioChannelLayoutTag_UseChannelDescriptions; l->mNumberChannelDescriptions = S4_CH;
            AudioChannelLabel b[] = { kAudioChannelLabel_Left, kAudioChannelLabel_Right, kAudioChannelLabel_Discrete_2, kAudioChannelLabel_Discrete_3 }; for (int i = 0; i < S4_CH; i++) l->mChannelDescriptions[i].mChannelLabel = b[i]; return 0; } }
    if (o == STREAM) switch (a->mSelector) {
        case kAudioObjectPropertyBaseClass: GIVE(AudioClassID, kAudioObjectClassID);
        case kAudioObjectPropertyClass: GIVE(AudioClassID, kAudioStreamClassID);
        case kAudioObjectPropertyOwner: GIVE(AudioObjectID, DEVICE);
        case kAudioObjectPropertyOwnedObjects: *size = 0; return 0;
        case kAudioObjectPropertyName: GIVE(CFStringRef, CFSTR("Main and headphone"));
        case kAudioStreamPropertyIsActive: GIVE(UInt32, 1);
        case kAudioStreamPropertyDirection: GIVE(UInt32, 0);
        case kAudioStreamPropertyTerminalType: GIVE(UInt32, kAudioStreamTerminalTypeLine);
        case kAudioStreamPropertyStartingChannel: GIVE(UInt32, 1);
        case kAudioStreamPropertyLatency: GIVE(UInt32, 0);
        case kAudioStreamPropertyVirtualFormat: case kAudioStreamPropertyPhysicalFormat: GIVE(AudioStreamBasicDescription, format());
        case kAudioStreamPropertyAvailableVirtualFormats: case kAudioStreamPropertyAvailablePhysicalFormats: LIST(AudioStreamRangedDescription, 1, { format(), { S4_RATE, S4_RATE } }); }
    return o == PLUGIN || o == DEVICE || o == STREAM ? kAudioHardwareUnknownPropertyError : kAudioHardwareBadObjectError; }

static AudioServerPlugInDriverInterface face, *facePtr = &face; static AudioServerPlugInDriverRef driver = &facePtr;
static HRESULT query(void *d, REFIID id, LPVOID *out) { CFUUIDRef u = CFUUIDCreateFromUUIDBytes(0, id); int ok = CFEqual(u, IUnknownUUID) || CFEqual(u, kAudioServerPlugInDriverInterfaceUUID); CFRelease(u); if (!out) return kAudioHardwareIllegalOperationError; if (!ok) { *out = 0; return E_NOINTERFACE; } atomic_fetch_add(&refs, 1); *out = driver; return 0; }
static ULONG addRef(void *d) { return atomic_fetch_add(&refs, 1) + 1; }
static ULONG release(void *d) { unsigned r = atomic_load(&refs); if (r > 0) r = atomic_fetch_sub(&refs, 1) - 1; return r; }
static OSStatus initialize(AudioServerPlugInDriverRef d, AudioServerPlugInHostRef h) { host = h; mach_timebase_info_data_t t; mach_timebase_info(&t); second = 1e9 * t.denom / t.numer;
    dispatch_queue_t q = dispatch_queue_create("s4.look", DISPATCH_QUEUE_SERIAL); timer = dispatch_source_create(DISPATCH_SOURCE_TYPE_TIMER, 0, 0, q); dispatch_source_set_timer(timer, DISPATCH_TIME_NOW, NSEC_PER_SEC / 4, NSEC_PER_SEC / 20); dispatch_source_set_event_handler(timer, ^{ look(); }); dispatch_resume(timer); return 0; }
static OSStatus create(AudioServerPlugInDriverRef d, CFDictionaryRef x, const AudioServerPlugInClientInfo *c, AudioObjectID *o) { return kAudioHardwareUnsupportedOperationError; }
static OSStatus destroy(AudioServerPlugInDriverRef d, AudioObjectID o) { return kAudioHardwareUnsupportedOperationError; }
static OSStatus client(AudioServerPlugInDriverRef d, AudioObjectID o, const AudioServerPlugInClientInfo *c) { return o == DEVICE ? 0 : kAudioHardwareBadObjectError; }
static OSStatus change(AudioServerPlugInDriverRef d, AudioObjectID o, UInt64 a, void *i) { return o == DEVICE ? 0 : kAudioHardwareBadObjectError; }
static Boolean has(AudioServerPlugInDriverRef d, AudioObjectID o, pid_t p, const AudioObjectPropertyAddress *a) { UInt32 n = 0; return a && answer(o, a, 0, 0, 0, &n, 0) == 0; }
static OSStatus settable(AudioServerPlugInDriverRef d, AudioObjectID o, pid_t p, const AudioObjectPropertyAddress *a, Boolean *s) { UInt32 n = 0; if (!a || !s) return kAudioHardwareIllegalOperationError; OSStatus r = answer(o, a, 0, 0, 0, &n, 0); *s = !r && ((o == DEVICE && a->mSelector == kAudioDevicePropertyNominalSampleRate) || (o == STREAM && (a->mSelector == kAudioStreamPropertyVirtualFormat || a->mSelector == kAudioStreamPropertyPhysicalFormat || a->mSelector == kAudioStreamPropertyIsActive))); return r; }
static OSStatus getSize(AudioServerPlugInDriverRef d, AudioObjectID o, pid_t p, const AudioObjectPropertyAddress *a, UInt32 qn, const void *q, UInt32 *n) { return a && n ? answer(o, a, qn, q, 0, n, 0) : kAudioHardwareIllegalOperationError; }
static OSStatus get(AudioServerPlugInDriverRef d, AudioObjectID o, pid_t p, const AudioObjectPropertyAddress *a, UInt32 qn, const void *q, UInt32 max, UInt32 *n, void *out) { return a && n && out ? answer(o, a, qn, q, max, n, out) : kAudioHardwareIllegalOperationError; }
static OSStatus set(AudioServerPlugInDriverRef d, AudioObjectID o, pid_t p, const AudioObjectPropertyAddress *a, UInt32 qn, const void *q, UInt32 n, const void *in) { Boolean s = 0; OSStatus r = settable(d, o, p, a, &s); if (r) return r; if (!s) return kAudioHardwareUnsupportedOperationError; // there is one rate and one format
    if (o == DEVICE) return n == sizeof(Float64) && *(const Float64 *)in == S4_RATE ? 0 : kAudioHardwareIllegalOperationError; if (a->mSelector == kAudioStreamPropertyIsActive) return 0;
    const AudioStreamBasicDescription *f = in; return n == sizeof *f && f->mSampleRate == S4_RATE && f->mFormatID == kAudioFormatLinearPCM && f->mChannelsPerFrame == S4_CH && f->mBitsPerChannel == 32 ? 0 : kAudioDeviceUnsupportedFormatError; }
static void users(int by) { pthread_mutex_lock(&lock); int n = atomic_load(&running) + by; if (n < 0) n = 0; atomic_store(&running, n); s4_shared *m = atomic_load(&mem); if (m) atomic_store(&m->users, n); pthread_mutex_unlock(&lock); }
static OSStatus start(AudioServerPlugInDriverRef d, AudioObjectID o, UInt32 c) { if (o != DEVICE) return kAudioHardwareBadObjectError; if (!fresh(atomic_load(&mem))) return kAudioHardwareNotRunningError; users(1); return 0; }
static OSStatus stop(AudioServerPlugInDriverRef d, AudioObjectID o, UInt32 c) { if (o != DEVICE) return kAudioHardwareBadObjectError; users(-1); return 0; }
static OSStatus zero(AudioServerPlugInDriverRef d, AudioObjectID o, UInt32 c, Float64 *frame, UInt64 *time, UInt64 *seed) { s4_shared *m = atomic_load(&mem); if (o != DEVICE || !m) return kAudioHardwareBadObjectError;
    for (int i = 0; i < 1000; i++) { uint32_t a = atomic_load(&m->lock); if (a & 1) continue; uint64_t f = atomic_load(&m->zeroFrame), t = atomic_load(&m->zeroTime); uint32_t s = atomic_load(&m->seed); if (atomic_load(&m->lock) == a) { *frame = (Float64)f; *time = t; *seed = s; return 0; } } return kAudioHardwareNotRunningError; }
static OSStatus will(AudioServerPlugInDriverRef d, AudioObjectID o, UInt32 c, UInt32 op, Boolean *w, Boolean *place) { *w = op == kAudioServerPlugInIOOperationWriteMix; *place = 1; return o == DEVICE ? 0 : kAudioHardwareBadObjectError; }
static OSStatus around(AudioServerPlugInDriverRef d, AudioObjectID o, UInt32 c, UInt32 op, UInt32 n, const AudioServerPlugInIOCycleInfo *i) { return 0; }
static OSStatus io(AudioServerPlugInDriverRef d, AudioObjectID o, AudioObjectID st, UInt32 c, UInt32 op, UInt32 n, const AudioServerPlugInIOCycleInfo *i, void *buf, void *second_) { s4_shared *m = atomic_load(&mem); if (op != kAudioServerPlugInIOOperationWriteMix || !m || !buf || n > S4_RING / 2) return 0;
    uint64_t f = (uint64_t)i->mOutputTime.mSampleTime; UInt32 at = f % S4_RING, first = S4_RING - at < n ? S4_RING - at : n; memcpy(m->ring[at], buf, first * sizeof m->ring[0]); if (n > first) memcpy(m->ring[0], (float *)buf + first * S4_CH, (n - first) * sizeof m->ring[0]); atomic_store_explicit(&m->written, f + n, memory_order_release); return 0; }
static AudioServerPlugInDriverInterface face = { 0, query, addRef, release, initialize, create, destroy, client, client, change, change, has, settable, getSize, get, set, start, stop, zero, will, around, io, around };
__attribute__((visibility("default"))) void *S4DriverFactory(CFAllocatorRef a, CFUUIDRef type) { return CFEqual(type, kAudioServerPlugInTypeUUID) ? driver : 0; }
