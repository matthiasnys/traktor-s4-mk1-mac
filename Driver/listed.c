// Did macOS load the sound card? Prints yes or no.   clang -framework CoreAudio -framework CoreFoundation -o listed listed.c
#include <CoreAudio/CoreAudio.h>
#include <stdio.h>
#include <stdlib.h>
int main(void) { AudioObjectPropertyAddress a = { kAudioHardwarePropertyPlugInList, kAudioObjectPropertyScopeGlobal, kAudioObjectPropertyElementMain }; UInt32 n = 0;
    if (AudioObjectGetPropertyDataSize(kAudioObjectSystemObject, &a, 0, 0, &n)) { puts("macOS does not answer"); return 2; }
    AudioObjectID *p = malloc(n + 4); AudioObjectGetPropertyData(kAudioObjectSystemObject, &a, 0, 0, &n, p); int found = 0;
    for (UInt32 i = 0; i < n / sizeof *p; i++) { AudioObjectPropertyAddress b = { kAudioPlugInPropertyBundleID, kAudioObjectPropertyScopeGlobal, kAudioObjectPropertyElementMain }; CFStringRef s = 0; UInt32 z = sizeof s;
        if (!AudioObjectGetPropertyData(p[i], &b, 0, 0, &z, &s) && s) { if (CFEqual(s, CFSTR("com.nysstudio.s4.sound"))) found = 1; CFRelease(s); } }
    puts(found ? "yes, the sound card is loaded" : "no, the sound card is not loaded"); return !found; }
