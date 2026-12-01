// Host-side regression for the geometry-ring eviction rules used by image_utils.m.
// Build: cc -std=c11 -O0 -Wall -Werror -o /tmp/geometry_ring_test tools/geometry_ring_test.c
// Run:   /tmp/geometry_ring_test

#include <assert.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#define VCAM_MAX_GEOMETRIES 3
#define VCAM_GEOMETRY_IDLE_SECONDS 5.0

typedef struct {
    int active;
    size_t width;
    size_t height;
    uint32_t format;
    double lastSeenAt;
} VCamGeometry;

static VCamGeometry sGeometries[VCAM_MAX_GEOMETRIES];
static unsigned sGeometryRefused = 0;
static double gNow = 0.0;

static int find_locked(size_t width, size_t height, uint32_t format) {
    for (int i = 0; i < VCAM_MAX_GEOMETRIES; i++) {
        if (sGeometries[i].active &&
            sGeometries[i].width == width &&
            sGeometries[i].height == height &&
            sGeometries[i].format == format) {
            return i;
        }
    }
    return -1;
}

static int register_locked(size_t width, size_t height, uint32_t format) {
    int existing = find_locked(width, height, format);
    if (existing >= 0) {
        sGeometries[existing].lastSeenAt = gNow;
        return existing;
    }

    int index = -1;
    for (int i = 0; i < VCAM_MAX_GEOMETRIES; i++) {
        if (!sGeometries[i].active) { index = i; break; }
    }
    if (index < 0) {
        double oldest = 1e300;
        for (int i = 0; i < VCAM_MAX_GEOMETRIES; i++) {
            if (!sGeometries[i].active) continue;
            double idle = gNow - sGeometries[i].lastSeenAt;
            if (idle < VCAM_GEOMETRY_IDLE_SECONDS) continue;
            if (sGeometries[i].lastSeenAt < oldest) {
                oldest = sGeometries[i].lastSeenAt;
                index = i;
            }
        }
        if (index < 0) {
            sGeometryRefused++;
            return -1;
        }
    }

    memset(&sGeometries[index], 0, sizeof(sGeometries[index]));
    sGeometries[index].active = 1;
    sGeometries[index].width = width;
    sGeometries[index].height = height;
    sGeometries[index].format = format;
    sGeometries[index].lastSeenAt = gNow;
    return index;
}

static void reset(void) {
    memset(sGeometries, 0, sizeof(sGeometries));
    sGeometryRefused = 0;
    gNow = 1000.0;
}

int main(void) {
    reset();

    int a = register_locked(1920, 1080, 1);
    int b = register_locked(1280, 720, 1);
    assert(a == 0 && b == 1);

    // Alternating two hot geometries must keep stable indices and never refuse.
    for (int i = 0; i < 20; i++) {
        gNow += 0.033;
        int againA = register_locked(1920, 1080, 1);
        gNow += 0.033;
        int againB = register_locked(1280, 720, 1);
        assert(againA == a);
        assert(againB == b);
    }
    assert(sGeometryRefused == 0);

    // A third hot geometry fits.
    gNow += 0.033;
    int c = register_locked(640, 480, 1);
    assert(c == 2);
    assert(sGeometryRefused == 0);

    // A fourth hot geometry must be refused — do not evict an active ring.
    gNow += 0.033;
    int d = register_locked(320, 240, 1);
    assert(d < 0);
    assert(sGeometryRefused == 1);
    assert(find_locked(1920, 1080, 1) == a);
    assert(find_locked(1280, 720, 1) == b);
    assert(find_locked(640, 480, 1) == c);

    // After 5s of silence on C, the fourth geometry may recycle that slot.
    sGeometries[c].lastSeenAt = gNow - VCAM_GEOMETRY_IDLE_SECONDS - 0.01;
    gNow += 0.033;
    int e = register_locked(320, 240, 1);
    assert(e == c);
    assert(find_locked(640, 480, 1) < 0);
    assert(find_locked(320, 240, 1) == e);

    printf("geometry_ring_test: all assertions passed\n");
    return 0;
}
