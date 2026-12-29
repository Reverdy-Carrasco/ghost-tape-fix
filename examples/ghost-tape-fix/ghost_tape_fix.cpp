// ghost tape fix: a tape plays only what its clips show.
//
// The unit keeps two lists for a tape: its clips (tapeNN.json, what the screen shows) and its block map
// (tapeNN_map.bin, which piece of storage each stretch of 16,384 frames of a track plays). The sound follows the map
// alone. OS 1.7.3 can leave stretches of an earlier tape in the map: a tape folder made on the disk takes a free place
// and keeps that place's old map, and only the tracks that are then sent get a new one. A track without a clip can so
// play a tape that was deleted long ago, and a lift, a drop or an export takes that sound along.
//
// 1. A tape is loaded (the end of the firmware's clips_load): every stretch of the map that no clip of its track
//    reaches is taken out, with the firmware's own function, the one its disk mode uses past the end of a sent track.
//    The map is saved by the firmware as after any edit. The recorded blocks themselves are not written to.
// 2. A tape folder is made on the disk: the place's map is emptied, as the unit's own NEW does.
//
// Nothing is taken out unless every clip of the tape's file was read: a file without a list of clips, or with a clip
// the firmware refused, leaves the map as it is.

#include "build_r6e_card.h"

typedef void (*DropFn)(void* value);
typedef unsigned (*SizeFn)(const void* value);
typedef void (*LockFn)(void* lock);
typedef int (*IndexFn)(void);
typedef unsigned (*MapGetFn)(unsigned track, unsigned chunk);
typedef void (*UnmapFn)(unsigned track, unsigned chunk);
typedef void (*StaleFn)(int from, int to);
typedef void (*FormatFn)(int place, int type, int empty);

#define JSON_DROP    ((DropFn)0x8c0844e0u)
#define JSON_SIZE    ((SizeFn)0x8c084c22u)
#define TAPE_LOCK    ((LockFn)0x8fca825au)
#define TAPE_UNLOCK  ((LockFn)0x8fca8272u)
#define TAPE_INDEX   ((IndexFn)0x8fc219a8u)                               // the open tape, -1 for none
#define MAP_GET      ((MapGetFn)0x8fc225bcu)
#define UNMAP        ((UnmapFn)0x8fc22750u)
#define CHUNKS_STALE ((StaleFn)0x8fc218f8u)
#define TAPE_FORMAT  ((FormatFn)0x8d4fb720u)

enum : unsigned {
    LOCK = 0x84c62214u,
    STORE = 0x8401ebe4u,                                                  // the live clips: 512 of 28 bytes, then a bit each
    HAS = 0x3800u,
    CLIPS = 512, CLIP_WORDS = 7, START = 5, STOP = 6,
    TRACKS = 4, CHUNKS = 969, CHUNK_SHIFT = 14, WORDS = 31,
    MARGIN = 1024,                                                        // frames kept around a clip, for its fades
    NONE = 0xffffu, JSON_ARRAY = 6,
};

static unsigned kept[TRACKS][WORDS];

static void repair(const unsigned char* list) {
    if (list[4] != JSON_ARRAY) return;
    const unsigned* store = *(const unsigned* const*)STORE;
    if (store == 0) return;
    const unsigned short* has = (const unsigned short*)((const unsigned char*)store + HAS);

    for (unsigned t = 0; t < TRACKS; ++t)
        for (unsigned w = 0; w < WORDS; ++w) kept[t][w] = 0;

    unsigned held = 0;
    for (unsigned id = 0; id < CLIPS; ++id) {
        if ((has[id >> 4] >> (id & 15u) & 1u) == 0) continue;
        ++held;
        const unsigned* clip = store + id * CLIP_WORDS;
        unsigned track = clip[0], from = clip[START], to = clip[STOP] + MARGIN;
        if (track >= TRACKS) return;
        from = from > MARGIN ? from - MARGIN : 0;
        unsigned last = to >> CHUNK_SHIFT;
        if (last >= CHUNKS) last = CHUNKS - 1;
        for (unsigned c = from >> CHUNK_SHIFT; c <= last; ++c) kept[track][c >> 5] |= 1u << (c & 31u);
    }
    if (held != JSON_SIZE(list)) return;

    unsigned taken = 0;
    TAPE_LOCK((void*)LOCK);
    if (TAPE_INDEX() >= 0) {
        for (unsigned t = 0; t < TRACKS; ++t)
            for (unsigned c = 0; c < CHUNKS; ++c) {
                if (kept[t][c >> 5] >> (c & 31u) & 1u) continue;
                if ((MAP_GET(t, c) & 0xffffu) == NONE) continue;
                UNMAP(t, c);
                ++taken;
            }
        if (taken) CHUNKS_STALE(0, (int)(CHUNKS << CHUNK_SHIFT));
    }
    TAPE_UNLOCK((void*)LOCK);
    if (taken) op1f_log(3, "ghost_tape_fix.cpp", __LINE__, "ghost tape fix: %d stretches without a clip taken out", taken);
}

// In the place of the last call of clips_load, which drops its copy of the document's "clips".
extern "C" void ghost_tape_fix_loaded(unsigned char* list) OP1F_NAMED("ghost_tape_fix_loaded");
extern "C" void ghost_tape_fix_loaded(unsigned char* list) {
    repair(list);
    JSON_DROP(list);
}

// In the place of the disk mode's call that makes the files of a new tape folder. The firmware passes 0 for `empty`:
// the old map stays. Emptying goes through the open tape's memory, so not while another tape is open: the load above
// then does the work.
extern "C" void ghost_tape_fix_folder(int place, int type) OP1F_NAMED("ghost_tape_fix_folder");
extern "C" void ghost_tape_fix_folder(int place, int type) {
    int open = TAPE_INDEX();
    TAPE_FORMAT(place, type, open < 0 || open == place);
}
