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
// 2. That is done once a tape. The tape's document (tapeNN.json) then carries our mark, and a load of a marked tape
//    changes nothing: sound without a clip can also be a take cut by a power loss (the unit saves the map while it
//    records, the clip once you stop), and a lift's undo needs the silent blocks the lift left in the map.
// 3. The mark goes when a computer writes to the tape: a track opened for writing, or a tape.json sent. The next load
//    repairs the tape again. A copy made on the unit keeps the mark with the document.
// 4. A tape folder is made on the disk: the place's map is emptied, as the unit's own NEW does. Its document is new,
//    without a mark.
//
// Nothing is taken out unless every clip of the tape's file was read: a file without a list of clips, or with a clip
// the firmware refused, leaves the map as it is. Such a tape is marked too: the firmware drops a refused clip from the
// file at its next change of the list, and a later load would take that clip's sound for an old one.
//
// 5. A file cut short (a damaged disk, half a tape.json sent) is neither repaired nor marked. The firmware keeps what it
//    could read of it, and a cut inside the last clip read can leave a list that looks whole. It writes a document with
//    its members in the order of their names, so "tape_type" stands behind "clips", and never adds that member itself:
//    a document without it is not a whole one, also once the firmware has saved what was left of it.

#include "build_r6e_card.h"

typedef void (*DropFn)(void* value);
typedef unsigned (*SizeFn)(const void* value);
typedef void (*LockFn)(void* lock);
typedef int (*IndexFn)(void);
typedef unsigned (*MapGetFn)(unsigned track, unsigned chunk);
typedef void (*UnmapFn)(unsigned track, unsigned chunk);
typedef void (*StaleFn)(int from, int to);
typedef void (*FormatFn)(int place, int type, int empty);
typedef const void* (*DocFn)(void);
typedef int (*DocSetFn)(int db, const char* key, const void* value);
typedef void (*JsonMakeFn)(void* value, int kind);
typedef int (*JsonReadFn)(const char* path, void* value);
typedef int (*JsonWriteFn)(const void* path, const void* value);
typedef int (*JsonHasFn)(const void* value, const char* key);
typedef const void* (*JsonGetFn)(const void* value, const char* key);
typedef void* (*JsonAtFn)(void* value, const char* key);
typedef void* (*JsonSetFn)(void* to, const void* from);
typedef int (*JsonIntFn)(const void* value);
typedef void (*TextMakeFn)(void* text, const char* from);
typedef void (*FreeFn)(void* memory);
typedef void* (*NewFn)(unsigned bytes);
typedef int (*CloseFn)(void* file);

#define JSON_DROP    ((DropFn)0x8c0844e0u)
#define JSON_SIZE    ((SizeFn)0x8c084c22u)
#define TAPE_LOCK    ((LockFn)0x8fca825au)
#define TAPE_UNLOCK  ((LockFn)0x8fca8272u)
#define TAPE_INDEX   ((IndexFn)0x8fc219a8u)                               // the open tape, -1 for none
#define MAP_GET      ((MapGetFn)0x8fc225bcu)
#define UNMAP        ((UnmapFn)0x8fc22750u)
#define CHUNKS_STALE ((StaleFn)0x8fc218f8u)
#define TAPE_FORMAT  ((FormatFn)0x8d4fb720u)
#define TAPE_DOC     ((DocFn)0x8d4f2b80u)                                 // the open tape's document
#define DOC_SET      ((DocSetFn)0x8d4f24dcu)                              // (2, ..): that document's member, then saved
#define JSON_MAKE    ((JsonMakeFn)0x8c085ba8u)
#define JSON_NUMBER  ((JsonMakeFn)0x8c083b1cu)
#define JSON_READ    ((JsonReadFn)0x8c0534d0u)
#define JSON_WRITE   ((JsonWriteFn)0x8c053168u)
#define JSON_HAS     ((JsonHasFn)0x8c085068u)
#define JSON_GET     ((JsonGetFn)0x8c084f74u)
#define JSON_AT      ((JsonAtFn)0x8c085e84u)
#define JSON_SET     ((JsonSetFn)0x8c0845b8u)
#define JSON_INT     ((JsonIntFn)0x8c084840u)
#define TEXT_MAKE    ((TextMakeFn)0x8c03e434u)
#define FREE         ((FreeFn)0x8d4e63ccu)
#define NEW          ((NewFn)0x8d4e63bcu)

enum : unsigned {
    LOCK = 0x84c62214u,
    STORE = 0x8401ebe4u,                                                  // the live clips: 512 of 28 bytes, then a bit each
    HAS = 0x3800u,
    CLIPS = 512, CLIP_WORDS = 7, START = 5, STOP = 6,
    TRACKS = 4, CHUNKS = 969, CHUNK_SHIFT = 14, WORDS = 31,
    MARGIN = 1024,                                                        // frames kept around a clip, for its fades
    NONE = 0xffffu, JSON_WHOLE = 1, JSON_ARRAY = 6, JSON_OBJECT = 7,
    PLACES = 8, TAPE_DB = 2,
    FILE_CALLS = 12, FILE_CLOSE = 5, INSIDE = 16,                         // the disk mode's file class: its calls, and a text's room
};
static const unsigned* const FILE_STOCK = (const unsigned*)0x8491a28cu;

static const char MARK[] = "ghost_tape_fix";                              // the member of tapeNN.json: 1 once repaired
static const char LAST[] = "tape_type";                                   // a member every whole document has, behind "clips"
static const char LOG[] = "ghost_tape_fix.cpp";

struct Json { unsigned words[4]; };
struct Text { unsigned head; union { char inside[16]; char* block; } chars; unsigned length, room, more[5]; };

// A document with the mark at 1. The mark's kind is looked at first: the firmware's reads of a member of another kind
// only write a line, but a computer can send anything.
static int marked(const void* doc) {
    if (((const unsigned char*)doc)[4] != JSON_OBJECT || !JSON_HAS(doc, MARK)) return 0;
    const void* mark = JSON_GET(doc, MARK);
    return ((const unsigned char*)mark)[4] == JSON_WHOLE && JSON_INT(mark) == 1;
}

// A document that was read past its clips.
static int whole(const void* doc) {
    return ((const unsigned char*)doc)[4] == JSON_OBJECT && JSON_HAS(doc, LAST);
}

static unsigned kept[TRACKS][WORDS];

// Answers 1 when the tape is done with, 0 when it was not there to be looked at.
static int repair(const unsigned char* list) {
    const unsigned* store = *(const unsigned* const*)STORE;
    if (store == 0 || TAPE_INDEX() < 0) return 0;
    if (list[4] != JSON_ARRAY) return 1;
    const unsigned short* has = (const unsigned short*)((const unsigned char*)store + HAS);

    for (unsigned t = 0; t < TRACKS; ++t)
        for (unsigned w = 0; w < WORDS; ++w) kept[t][w] = 0;

    unsigned held = 0;
    for (unsigned id = 0; id < CLIPS; ++id) {
        if ((has[id >> 4] >> (id & 15u) & 1u) == 0) continue;
        ++held;
        const unsigned* clip = store + id * CLIP_WORDS;
        unsigned track = clip[0], from = clip[START], to = clip[STOP] + MARGIN;
        if (track >= TRACKS) return 1;
        from = from > MARGIN ? from - MARGIN : 0;
        unsigned last = to >> CHUNK_SHIFT;
        if (last >= CHUNKS) last = CHUNKS - 1;
        for (unsigned c = from >> CHUNK_SHIFT; c <= last; ++c) kept[track][c >> 5] |= 1u << (c & 31u);
    }
    if (held != JSON_SIZE(list)) return 1;

    unsigned taken = 0, open = 0;
    TAPE_LOCK((void*)LOCK);
    if (TAPE_INDEX() >= 0) {
        open = 1;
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
    if (taken) op1f_log(3, LOG, 1, "ghost tape fix: %d stretches without a clip taken out", taken);
    return (int)open;
}

// In the place of the last call of clips_load, which drops its copy of the document's "clips".
extern "C" void ghost_tape_fix_loaded(unsigned char* list) OP1F_NAMED("ghost_tape_fix_loaded");
extern "C" void ghost_tape_fix_loaded(unsigned char* list) {
    const void* doc = TAPE_DOC();
    if (!whole(doc)) {
        op1f_log(2, LOG, 3, "ghost tape fix: the tape's file is cut short, left as it is");
    } else if (!marked(doc) && repair(list)) {
        Json one;
        JSON_NUMBER(&one, 1);
        DOC_SET(TAPE_DB, MARK, &one);
        JSON_DROP(&one);
    }
    JSON_DROP(list);
}

// The computer writes to a tape: its mark goes, in its file. The disk mode has no document open, and reads and writes
// the same file itself behind a track.
static void unmark(const char* path) {
    Json doc;
    JSON_MAKE(&doc, 0);
    if (JSON_READ(path, &doc) && marked(&doc)) {
        Json none;
        JSON_NUMBER(&none, 0);
        JSON_SET(JSON_AT(&doc, MARK), &none);
        JSON_DROP(&none);
        Text name;
        for (unsigned i = 0; i < sizeof name / 4u; ++i) ((volatile unsigned*)&name)[i] = 0;
        TEXT_MAKE(&name, path);
        if (!JSON_WRITE(&name, &doc)) op1f_log(1, LOG, 2, "ghost tape fix: %s could not be written", path);
        if (name.room >= INSIDE) FREE(name.chars.block);
    }
    JSON_DROP(&doc);
}

// In the place of the disk mode's call that makes the writer of a track (`bytes`), once the tape of `place` is open.
extern "C" void* ghost_tape_fix_track(unsigned bytes, unsigned place) OP1F_NAMED("ghost_tape_fix_track");
extern "C" void* ghost_tape_fix_track(unsigned bytes, unsigned place) {
    if (place < PLACES) {
        char path[] = "user/tape01.json";
        path[10] = (char)('1' + place);
        unmark(path);
    }
    return NEW(bytes);
}

// The file object of a tape.json, with a close of ours: a file sent is written beside the old one, and the close renames
// it. The spare's name (its length at +0x34) stands only while a file is written.
static unsigned calls[FILE_CALLS];

static int json_closed(void* file) {
    unsigned written = ((const unsigned*)file)[13];
    int answer = ((CloseFn)FILE_STOCK[FILE_CLOSE])(file);
    if (written) {
        const Text* path = (const Text*)((const unsigned*)file + 1);
        unmark(path->room < INSIDE ? path->chars.inside : path->chars.block);
    }
    return answer;
}

extern "C" void* ghost_tape_fix_json_stock(void* folder) OP1F_NAMED("ghost_tape_fix_json_stock");
extern "C" void* ghost_tape_fix_json(void* folder) OP1F_NAMED("ghost_tape_fix_json");
extern "C" void* ghost_tape_fix_json(void* folder) {
    unsigned* file = (unsigned*)ghost_tape_fix_json_stock(folder);
    if (file && file[0] == (unsigned)FILE_STOCK) {
        for (unsigned i = 0; i < FILE_CALLS; ++i) calls[i] = FILE_STOCK[i];
        calls[FILE_CLOSE] = (unsigned)&json_closed;
        file[0] = (unsigned)calls;
    }
    return file;
}

// In the place of the disk mode's call that makes the files of a new tape folder. The firmware passes 0 for `empty`:
// the old map stays. Emptying goes through the open tape's memory, so not while another tape is open: the load above
// then does the work.
extern "C" void ghost_tape_fix_folder(int place, int type) OP1F_NAMED("ghost_tape_fix_folder");
extern "C" void ghost_tape_fix_folder(int place, int type) {
    int open = TAPE_INDEX();
    TAPE_FORMAT(place, type, open < 0 || open == place);
}
