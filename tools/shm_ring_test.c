// Host-side regression for the lock-free double-buffered mmap seqlock protocol
// used by vcam_shm.m.
// Build: cc -std=c11 -O2 -Wall -Werror -pthread -o /tmp/shm_ring_test tools/shm_ring_test.c
// Run:   /tmp/shm_ring_test

#include <assert.h>
#include <fcntl.h>
#include <stdatomic.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>

#define VCAM_SHM_MAGIC         0x5643414Du
#define VCAM_SHM_VERSION       1u
#define VCAM_SHM_SLOT_COUNT    2u
#define VCAM_SHM_HEADER_BYTES  4096u
#define TEST_SLOT_CAPACITY     (64u * 1024u)
#define TEST_TOTAL_BYTES       (VCAM_SHM_HEADER_BYTES + VCAM_SHM_SLOT_COUNT * TEST_SLOT_CAPACITY)

typedef struct {
    _Atomic uint32_t seqStart;
    uint32_t width;
    uint32_t height;
    uint32_t bytesPerRow;
    uint32_t pixelFormat;
    uint32_t byteLength;
    uint32_t reserved;
    uint64_t timestampNs;
    _Atomic uint32_t seqEnd;
} VCamShmSlotMeta;

typedef struct {
    uint32_t magic;
    uint32_t version;
    uint32_t slotCount;
    uint32_t slotCapacity;
    _Atomic uint32_t activeSlot;
    _Atomic uint32_t sequence;
    VCamShmSlotMeta slots[VCAM_SHM_SLOT_COUNT];
} VCamShmHeader;

static uint8_t *slot_ptr(uint8_t *base, uint32_t slot) {
    return base + VCAM_SHM_HEADER_BYTES + ((size_t)(slot % VCAM_SHM_SLOT_COUNT) * TEST_SLOT_CAPACITY);
}

int main(void) {
    char path[] = "/tmp/vcam_shm_test_XXXXXX";
    int fd = mkstemp(path);
    assert(fd >= 0);
    assert(ftruncate(fd, TEST_TOTAL_BYTES) == 0);

    uint8_t *writer = mmap(NULL, TEST_TOTAL_BYTES, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    uint8_t *reader = mmap(NULL, TEST_TOTAL_BYTES, PROT_READ, MAP_SHARED, fd, 0);
    assert(writer != MAP_FAILED && reader != MAP_FAILED);

    VCamShmHeader *whdr = (VCamShmHeader *)writer;
    VCamShmHeader *rhdr = (VCamShmHeader *)reader;
    memset(whdr, 0, sizeof(*whdr));
    whdr->magic = VCAM_SHM_MAGIC;
    whdr->version = VCAM_SHM_VERSION;
    whdr->slotCount = VCAM_SHM_SLOT_COUNT;
    whdr->slotCapacity = TEST_SLOT_CAPACITY;

    // Publish 20 frames alternating slots and verify exact tear-free reads.
    uint32_t lastSeq = 0;
    for (uint32_t seq = 1; seq <= 20; seq++) {
        uint32_t prevSlot = atomic_load_explicit(&whdr->activeSlot, memory_order_relaxed) % VCAM_SHM_SLOT_COUNT;
        uint32_t nextSlot = (prevSlot + 1u) % VCAM_SHM_SLOT_COUNT;
        VCamShmSlotMeta *wm = &whdr->slots[nextSlot];
        uint8_t *wbuf = slot_ptr(writer, nextSlot);

        atomic_store_explicit(&wm->seqStart, seq, memory_order_release);
        memset(wbuf, (int)(seq & 0xFFu), 4096);
        wm->width = 32;
        wm->height = 32;
        wm->bytesPerRow = 128;
        wm->byteLength = 4096;
        atomic_store_explicit(&wm->seqEnd, seq, memory_order_release);
        atomic_store_explicit(&whdr->activeSlot, nextSlot, memory_order_release);
        atomic_store_explicit(&whdr->sequence, seq, memory_order_release);

        uint32_t rSlot = atomic_load_explicit(&rhdr->activeSlot, memory_order_acquire) % VCAM_SHM_SLOT_COUNT;
        VCamShmSlotMeta *rm = &rhdr->slots[rSlot];
        uint32_t s1 = atomic_load_explicit(&rm->seqEnd, memory_order_acquire);
        assert(s1 == seq && s1 != lastSeq);
        uint8_t copy[4096];
        memcpy(copy, slot_ptr(reader, rSlot), rm->byteLength);
        uint32_t s2 = atomic_load_explicit(&rm->seqStart, memory_order_acquire);
        assert(s1 == s2);
        assert(copy[0] == (uint8_t)(seq & 0xFFu) && copy[4095] == (uint8_t)(seq & 0xFFu));
        lastSeq = s1;
    }

    // Verify tear detection when writer starts overwriting the active slot.
    uint32_t curSlot = atomic_load_explicit(&whdr->activeSlot, memory_order_acquire) % VCAM_SHM_SLOT_COUNT;
    atomic_store_explicit(&whdr->slots[curSlot].seqStart, 999u, memory_order_release);
    uint32_t s1 = atomic_load_explicit(&rhdr->slots[curSlot].seqEnd, memory_order_acquire);
    uint32_t s2 = atomic_load_explicit(&rhdr->slots[curSlot].seqStart, memory_order_acquire);
    assert(s1 != s2);

    munmap(reader, TEST_TOTAL_BYTES);
    munmap(writer, TEST_TOTAL_BYTES);
    close(fd);
    unlink(path);
    printf("shm_ring_test: all assertions passed\n");
    return 0;
}
