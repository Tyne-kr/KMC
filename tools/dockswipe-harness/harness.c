// DockSwipe macOS 27 verification harness (KMC patch investigation)
// Modes:
//   info                  - AX trust + Spaces layout (no input posted)
//   roundtrip             - build HID-path events, copy back, verify fields (no input posted)
//   legacy <left|right>   - post KMC's current (CGEventField) swipe sequence, report Space change
//   new <left|right>      - post HID-payload swipe sequence (MMF f92d2d53a + PR #1936/#2077), report Space change

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <dlfcn.h>
#include <CoreFoundation/CoreFoundation.h>
#include <CoreGraphics/CoreGraphics.h>
#include <ApplicationServices/ApplicationServices.h>

typedef struct __IOHIDEvent *IOHIDEventRef;
typedef uint32_t IOHIDEventType;
typedef uint32_t IOHIDEventField;
typedef uint16_t IOHIDEventPhaseBits;

extern IOHIDEventRef IOHIDEventCreate(CFAllocatorRef, IOHIDEventType, uint64_t, uint32_t);
extern void IOHIDEventSetIntegerValue(IOHIDEventRef, IOHIDEventField, CFIndex);
extern CFIndex IOHIDEventGetIntegerValue(IOHIDEventRef, IOHIDEventField);
extern void IOHIDEventSetDoubleValue(IOHIDEventRef, IOHIDEventField, double);
extern double IOHIDEventGetDoubleValue(IOHIDEventRef, IOHIDEventField);
extern void IOHIDEventAppendEvent(IOHIDEventRef, IOHIDEventRef, uint32_t);
extern IOHIDEventPhaseBits IOHIDEventGetPhase(IOHIDEventRef);
extern IOHIDEventType IOHIDEventGetType(IOHIDEventRef);
extern CFArrayRef IOHIDEventGetChildren(IOHIDEventRef);

// Values verified against IOHIDEventTypes.h / IOHIDEventFieldDefs.h (enum positions counted)
enum { kTypeVelocity = 9, kTypeDockSwipe = 23 };
enum {
    kFieldVelX = (9 << 16) | 0, kFieldVelY = (9 << 16) | 1, kFieldVelZ = (9 << 16) | 2,
    kFieldDSMotion = (23 << 16) | 1, kFieldDSProgress = (23 << 16) | 2, kFieldDSFlavor = (23 << 16) | 5,
};
enum { kMotionHorizontalX = 1, kFlavorDockPrimary = 3 };
enum { kPhaseBegan = 1, kPhaseChanged = 2, kPhaseEnded = 4, kPhaseCancelled = 8 };
enum { kPhaseShift = 24 };

typedef void (*SLEventSetIOHIDEvent_t)(CGEventRef, IOHIDEventRef);
typedef IOHIDEventRef (*SLEventCopyIOHIDEvent_t)(CGEventRef);
typedef int (*SLSMainConnectionID_t)(void);
typedef uint64_t (*SLSGetActiveSpace_t)(int);
typedef CFArrayRef (*SLSCopyManagedDisplaySpaces_t)(int);

static SLEventSetIOHIDEvent_t pSet;
static SLEventCopyIOHIDEvent_t pCopy;
static SLSMainConnectionID_t pConn;
static SLSGetActiveSpace_t pActive;
static SLSCopyManagedDisplaySpaces_t pSpaces;

static int load_skylight(void) {
    void *h = dlopen("/System/Library/PrivateFrameworks/SkyLight.framework/SkyLight", RTLD_LAZY);
    if (!h) { printf("dlopen SkyLight FAILED: %s\n", dlerror()); return 0; }
    pSet = (SLEventSetIOHIDEvent_t)dlsym(h, "SLEventSetIOHIDEvent");
    pCopy = (SLEventCopyIOHIDEvent_t)dlsym(h, "SLEventCopyIOHIDEvent");
    pConn = (SLSMainConnectionID_t)dlsym(h, "SLSMainConnectionID");
    pActive = (SLSGetActiveSpace_t)dlsym(h, "SLSGetActiveSpace");
    pSpaces = (SLSCopyManagedDisplaySpaces_t)dlsym(h, "SLSCopyManagedDisplaySpaces");
    printf("SkyLight symbols: Set=%s Copy=%s Conn=%s Active=%s Spaces=%s\n",
           pSet ? "ok" : "MISSING", pCopy ? "ok" : "MISSING", pConn ? "ok" : "MISSING",
           pActive ? "ok" : "MISSING", pSpaces ? "ok" : "MISSING");
    return pSet && pCopy && pConn && pActive && pSpaces;
}

static int64_t num(CFDictionaryRef d, const char *key) {
    CFStringRef k = CFStringCreateWithCString(NULL, key, kCFStringEncodingUTF8);
    CFNumberRef n = (CFNumberRef)CFDictionaryGetValue(d, k);
    CFRelease(k);
    int64_t v = -1;
    if (n && CFGetTypeID(n) == CFNumberGetTypeID()) CFNumberGetValue(n, kCFNumberSInt64Type, &v);
    return v;
}

// Prints spaces of the main display; returns index of current space (or -1); sets *count.
static int dump_spaces(int quiet, int *count) {
    int cid = pConn();
    CFArrayRef displays = pSpaces(cid);
    int curIdx = -1;
    *count = 0;
    if (!displays) { printf("SLSCopyManagedDisplaySpaces returned NULL\n"); return -1; }
    CFIndex nd = CFArrayGetCount(displays);
    for (CFIndex i = 0; i < nd && i < 1; i++) {  // main display only
        CFDictionaryRef disp = CFArrayGetValueAtIndex(displays, i);
        CFDictionaryRef cur = CFDictionaryGetValue(disp, CFSTR("Current Space"));
        CFArrayRef spaces = CFDictionaryGetValue(disp, CFSTR("Spaces"));
        int64_t curId = cur ? num(cur, "id64") : -1;
        CFIndex ns = spaces ? CFArrayGetCount(spaces) : 0;
        *count = (int)ns;
        if (!quiet) printf("Display[0] spaces (%ld): ", (long)ns);
        for (CFIndex j = 0; j < ns; j++) {
            CFDictionaryRef sp = CFArrayGetValueAtIndex(spaces, j);
            int64_t id = num(sp, "id64"), type = num(sp, "type");
            if (id == curId) curIdx = (int)j;
            if (!quiet) printf("%s[%ld] id=%lld type=%lld%s", j ? ", " : "", (long)j, id, type, id == curId ? " <CURRENT>" : "");
        }
        if (!quiet) printf("\n");
    }
    CFRelease(displays);
    return curIdx;
}

// ---- HID-payload path (port of MMF f92d2d53a macOS 27 branch + PR #1936/#2077 sign normalization)
static CGEventRef create_hid_dockswipe(uint16_t phase, double progress, double velocity) {
    IOHIDEventRef hid = IOHIDEventCreate(kCFAllocatorDefault, kTypeDockSwipe, 0, ((uint32_t)phase) << kPhaseShift);
    if (!hid) return NULL;
    IOHIDEventSetIntegerValue(hid, kFieldDSMotion, kMotionHorizontalX);
    IOHIDEventSetIntegerValue(hid, kFieldDSFlavor, kFlavorDockPrimary);
    IOHIDEventSetDoubleValue(hid, kFieldDSProgress, progress);
    if (phase == kPhaseEnded || phase == kPhaseCancelled) {
        IOHIDEventRef child = IOHIDEventCreate(kCFAllocatorDefault, kTypeVelocity, 0, 0);
        if (child) {
            IOHIDEventSetDoubleValue(child, kFieldVelX, velocity);
            IOHIDEventSetDoubleValue(child, kFieldVelY, velocity);
            IOHIDEventSetDoubleValue(child, kFieldVelZ, 0.0);
            IOHIDEventAppendEvent(hid, child, 0);
            CFRelease(child);
        }
    }
    CGEventRef e = CGEventCreate(NULL);
    if (!e) { CFRelease(hid); return NULL; }
    CGEventSetType(e, (CGEventType)30);
    pSet(e, hid);   // copies payload; does not retain input (PR #1936 validation)
    CFRelease(hid);
    return e;
}

// ---- Legacy path (exact port of KMC v2.0.0 ActionExecutor.postDockSwipeEvent)
static void post_legacy(int64_t phase, double offset) {
    float f = 0; uint32_t one = 1; memcpy(&f, &one, 4);
    double weird = (double)f;
    CGEventRef e30 = CGEventCreate(NULL);
    CGEventSetIntegerValueField(e30, 55, 30);
    CGEventSetDoubleValueField(e30, 110, 23);
    CGEventSetDoubleValueField(e30, 132, (double)phase);
    CGEventSetDoubleValueField(e30, 134, (double)phase);
    CGEventSetDoubleValueField(e30, 124, offset);
    CGEventSetDoubleValueField(e30, 41, 33231.0);
    CGEventSetDoubleValueField(e30, 123, 1);
    CGEventSetDoubleValueField(e30, 165, 1);
    CGEventSetDoubleValueField(e30, 119, weird);
    CGEventSetDoubleValueField(e30, 139, weird);
    float of = (float)offset; uint32_t oi = 0; memcpy(&oi, &of, 4);
    CGEventSetIntegerValueField(e30, 135, (int64_t)oi);
    CGEventSetIntegerValueField(e30, 136, 1);
    if (phase == kPhaseEnded) {
        CGEventSetDoubleValueField(e30, 129, offset * 100.0);
        CGEventSetDoubleValueField(e30, 130, offset * 100.0);
    }
    CGEventRef e29 = CGEventCreate(NULL);
    CGEventSetIntegerValueField(e29, 55, 29);
    CGEventSetDoubleValueField(e29, 41, 33231.0);
    CGEventPost(kCGSessionEventTap, e30);
    CGEventPost(kCGSessionEventTap, e29);
    CFRelease(e30); CFRelease(e29);
}

static void post_hid(uint16_t phase, double offset) {
    // KMC legacy always flagged invertedFromDevice=1 -> normalize progress AND velocity together.
    double progress = -offset;
    double velocity = (phase == kPhaseEnded || phase == kPhaseCancelled) ? -(offset * 100.0) : 0.0;
    CGEventRef e = create_hid_dockswipe(phase, progress, velocity);
    if (!e) { printf("create_hid_dockswipe FAILED\n"); return; }
    CGEventPost(kCGSessionEventTap, e);
    CFRelease(e);
}

static void run_sequence(int useHID, int right) {
    double sign = right ? -1.0 : 1.0;  // same convention as KMC ActionExecutor
    double steps[4] = {0.1, 0.4, 0.8, 1.2};
    int64_t phases[4] = {kPhaseBegan, kPhaseChanged, kPhaseChanged, kPhaseChanged};
    for (int i = 0; i < 4; i++) {
        if (useHID) post_hid((uint16_t)phases[i], sign * steps[i]); else post_legacy(phases[i], sign * steps[i]);
        usleep(15000);
    }
    double fin = sign * 1.5;
    if (useHID) post_hid(kPhaseEnded, fin); else post_legacy(kPhaseEnded, fin);
    usleep(200000);
    if (useHID) post_hid(kPhaseEnded, fin); else post_legacy(kPhaseEnded, fin);
    usleep(300000);
    if (useHID) post_hid(kPhaseEnded, fin); else post_legacy(kPhaseEnded, fin);
}

static int roundtrip(void) {
    int ok = 1;
    uint16_t phases[3] = {kPhaseBegan, kPhaseChanged, kPhaseEnded};
    double prog[3] = {0.1, 0.4, 1.5};
    for (int i = 0; i < 3; i++) {
        double vel = phases[i] == kPhaseEnded ? 150.0 : 0.0;
        CGEventRef e = create_hid_dockswipe(phases[i], prog[i], vel);
        if (!e) { printf("phase %u: create FAILED\n", phases[i]); ok = 0; continue; }
        IOHIDEventRef c = pCopy(e);
        if (!c) { printf("phase %u: SLEventCopyIOHIDEvent returned NULL\n", phases[i]); CFRelease(e); ok = 0; continue; }
        IOHIDEventType t = IOHIDEventGetType(c);
        IOHIDEventPhaseBits ph = IOHIDEventGetPhase(c);
        CFIndex mo = IOHIDEventGetIntegerValue(c, kFieldDSMotion);
        CFIndex fl = IOHIDEventGetIntegerValue(c, kFieldDSFlavor);
        double pr = IOHIDEventGetDoubleValue(c, kFieldDSProgress);
        CFArrayRef ch = IOHIDEventGetChildren(c);
        CFIndex nch = ch ? CFArrayGetCount(ch) : 0;
        printf("phase=%u -> type=%u phase=%u motion=%ld flavor=%ld progress=%.3f children=%ld cgType=%u",
               phases[i], t, ph, (long)mo, (long)fl, pr, (long)nch, CGEventGetType(e));
        // Progress is stored fixed-point internally (0.1 -> 0.0999908...), so compare with 1e-3 tolerance.
        printf(" (exact progress=%.7f)", pr);
        int good = (t == kTypeDockSwipe && ph == phases[i] && mo == 1 && fl == 3 && pr > prog[i] - 1e-3 && pr < prog[i] + 1e-3 && CGEventGetType(e) == 30);
        if (phases[i] == kPhaseEnded) {
            if (nch == 1) {
                IOHIDEventRef v = (IOHIDEventRef)CFArrayGetValueAtIndex(ch, 0);
                double vx = IOHIDEventGetDoubleValue(v, kFieldVelX), vy = IOHIDEventGetDoubleValue(v, kFieldVelY);
                printf(" velType=%u vx=%.1f vy=%.1f", IOHIDEventGetType(v), vx, vy);
                good = good && IOHIDEventGetType(v) == kTypeVelocity && vx == 150.0 && vy == 150.0;
            } else good = 0;
        } else good = good && nch == 0;
        printf("  => %s\n", good ? "OK" : "MISMATCH");
        if (!good) ok = 0;
        if (phases[i] == kPhaseEnded) {
            CFStringRef desc = CFCopyDescription(c);
            char buf[4096] = {0};
            if (desc) { CFStringGetCString(desc, buf, sizeof buf, kCFStringEncodingUTF8); CFRelease(desc); }
            printf("--- ended payload description ---\n%s\n---------------------------------\n", buf);
        }
        CFRelease(c);
        CFRelease(e);
    }
    return ok;
}

int main(int argc, char **argv) {
    if (argc < 2) { printf("usage: %s info|roundtrip|legacy <left|right>|new <left|right>\n", argv[0]); return 2; }
    if (!load_skylight()) return 1;
    printf("AXIsProcessTrusted=%d  CGPreflightPostEventAccess=%d\n", AXIsProcessTrusted(), CGPreflightPostEventAccess());
    int count = 0;
    if (!strcmp(argv[1], "info")) { dump_spaces(0, &count); return 0; }
    if (!strcmp(argv[1], "roundtrip")) { int ok = roundtrip(); printf("ROUNDTRIP: %s\n", ok ? "PASS" : "FAIL"); return ok ? 0 : 1; }
    if ((!strcmp(argv[1], "legacy") || !strcmp(argv[1], "new")) && argc >= 3) {
        int useHID = !strcmp(argv[1], "new");
        int right = !strcmp(argv[2], "right");
        int before = dump_spaces(0, &count);
        uint64_t aBefore = pActive(pConn());
        printf(">>> posting %s swipe toward %s\n", useHID ? "HID-payload" : "LEGACY", right ? "RIGHT" : "LEFT");
        run_sequence(useHID, right);
        usleep(900000);
        uint64_t aAfter = pActive(pConn());
        int after = dump_spaces(1, &count);
        printf("activeSpace %llu -> %llu | index %d -> %d | %s\n", aBefore, aAfter, before, after,
               aBefore == aAfter ? "NO CHANGE" : "SWITCHED");
        return 0;
    }
    printf("bad args\n");
    return 2;
}
