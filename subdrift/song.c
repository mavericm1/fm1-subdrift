/* SPDX-License-Identifier: MPL-2.0 */
#include "player.h"

Song song PLAT_POOL, scratch PLAT_POOL;
static Song previous PLAT_POOL;
static int can_undo;
const char *const patch_names[] = {"Keys", "Bass", "Strings", "Reed", "Chime", "Organ", "Pluck", "Pure"};
const char *const wave_names[] = {"Tines", "Triangle", "Saw", "Hollow", "Glass", "Organ", "Sine"};
/* Preset, wave, then tone, attack, body and release. */
const Patch presets[] = {
    {0, 0, {59,  5, 41, 36}}, {1, 1, {42,  3, 68, 18}},
    {2, 2, {50, 48, 82, 65}}, {3, 3, {45, 18, 79, 24}},
    {4, 4, {80,  3,  8, 71}}, {5, 5, {77,  6, 99, 14}},
    {6, 2, {32,  0,  3, 27}}, {7, 6, {92, 11, 99, 30}}
};
const uint8_t grids[] = {0, 96, 48, 32, 24, 16, 12};
const char *const grid_names[] = {"Free", "1/4", "1/8", "1/8T", "1/16", "1/16T", "1/32"};

static void new_song(void)
{
    int i;
    memset(&song, 0, sizeof song);
    song.bpm = 120;
    song.click = song.count_in = 1;
    song.comp = 38;
    for (i = 0; i < PARTS; ++i)
        song.patch[i] = presets[i];
    for (i = 0; i < TRACKS; ++i) {
        song.mix[i].level = 80;
        song.mix[i].send = i == 1 ? 4 : 19;
    }
    can_undo = 0;
}

/* Copy only the occupied part, even when a project has thousands of empty bars. */
static uint32_t song_bytes(const Song *s)
{
    return (uint32_t)((const uint8_t *)(s->event + s->count) - (const uint8_t *)s);
}

/* Undo the performance edit and leave the current sound, mixer and
 * transport settings alone. The checksum is recalculated at save time. */
static void copy_music(Song *dst, const Song *src)
{
    dst->count = src->count;
    dst->sections = src->sections;
    dst->repeat = src->repeat;
    memcpy(dst->chain, src->chain, src->sections * sizeof(Section));
    memcpy(dst->drum, src->drum, sizeof dst->drum);
    memcpy(dst->event, src->event, src->count * sizeof(Event));
}

void snapshot(void)
{
    copy_music(&previous, &song);
    can_undo = 1;
}

int chain_bars(void)
{
    int bars = 0;
    for (int i = 0; i < song.sections; ++i)
        bars += song.chain[i].bars;
    return bars;
}

int pattern_at(uint32_t bar)
{
    int bars = chain_bars();
    if (!bars)
        return -1;
    if (song.repeat)
        bar %= (uint32_t)bars;
    for (int i = 0; i < song.sections; ++i) {
        if (bar < song.chain[i].bars)
            return song.chain[i].pattern - 1;
        bar -= song.chain[i].bars;
    }
    return -1;
}

uint32_t song_end(void)
{
    uint32_t i, end = chain_bars()*BAR;
    for (i = 0; i < song.count; ++i) {
        Event e = song.event[i];
        uint32_t off = onset(e) + (e.length ? e.length : 1u);
        if (off > end)
            end = off;
    }
    return end;
}

/* New notes append on press, close on release, then merge once, off the
 * interrupt path. A long overdub never shifts the existing performance. */
int finish_take(void)
{
    int i, j, k;
    if (player.playing || !player.taken)
        return 0;
    snapshot();
    i = song.count;
    j = player.taken;
    if (song.grid) {
        uint32_t step = grids[song.grid];
        for (k = 0; k < j; ++k) {
            Event e = scratch.event[k];
            int z = k;
            if (e.key < MOTION) {
                uint32_t t = (onset(e) + step/2) / step * step;
                e.when = (t > LAST_TICK ? LAST_TICK : t)*4 + part(e);
            }
            /* Notes can cross nearby automation points when snapped. */
            while (z && onset(scratch.event[z-1]) > onset(e)) {
                scratch.event[z] = scratch.event[z-1];
                --z;
            }
            scratch.event[z] = e;
        }
    }
    k = i + j;
    song.count = (uint16_t)k;
    while (j) {
        if (i && onset(song.event[i - 1]) > onset(scratch.event[j - 1]))
            song.event[--k] = song.event[--i];
        else
            song.event[--k] = scratch.event[--j];
    }
    player.taken = 0;
    player.dirty = 1;
    return 1;
}
