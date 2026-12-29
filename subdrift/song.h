/* SPDX-License-Identifier: MPL-2.0 */
#pragma once
#include "plat.h"

/* All three parts share one sparse timeline and one pool of events. No storage
 * is allocated for silent bars. Only the drums use repeating steps. */
enum {
    PARTS = 3, KIT = PARTS, TRACKS = PARTS + 1, VOICES = 16,
    PPQ = 96, STEP = PPQ/4, BAR = 4*PPQ, LAST_TICK = 9999*BAR - 1,
    CAPACITY = 8192, LANES = 6, PATTERNS = 16, CHAIN = 128, KNOBS = 4,
    MOTION = 128, WAVES = 7, PRESETS = 8
};
typedef struct {
    uint32_t when;                     /* 4 * tick + part */
    uint16_t length;                   /* ticks, 0 for a knob change */
    uint8_t key, value;                /* note + velocity, or MOTION + knob and its value */
} Event;
static inline uint32_t onset(Event e) { return e.when >> 2; }
static inline uint32_t part(Event e) { return e.when & 3u; }

typedef struct {
    uint8_t preset, wave, knob[KNOBS];
} Patch;
typedef struct {
    uint8_t level, send, mute;
    int8_t pan, low, high;
} Mix;
typedef struct { uint8_t pattern, bars; } Section;   /* 0 is a rest, 1..16 are A..P */
typedef struct {
    uint32_t magic, checksum;
    uint16_t count, bpm;
    uint8_t grid, click, count_in, comp;
    Patch patch[PARTS];
    Mix mix[TRACKS];
    uint8_t sections, repeat;
    Section chain[CHAIN];
    uint8_t drum[PATTERNS][LANES][16];
    Event event[CAPACITY];             /* ordered by onset */
} Song;

extern Song song, scratch;
extern const Patch presets[];
extern const char *const patch_names[];
extern const char *const wave_names[];
extern const uint8_t grids[];
extern const char *const grid_names[];
enum { GRID_COUNT = 7 };
uint32_t song_end(void);
int chain_bars(void);
int pattern_at(uint32_t bar);
void snapshot(void);
int finish_take(void);
