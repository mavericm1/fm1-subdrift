/* SPDX-License-Identifier: MPL-2.0 */
#pragma once
#include "song.h"

/* The render interrupt advances time. The panel changes transport, notes and
 * synth settings with short plat_lock sections. Bulk edits run stopped. */
typedef struct {
    uint32_t cue, tick, lead, end;
    uint8_t playing, recording, loop, track, pattern, motion, dirty, suspended;
    uint16_t taken;
    uint8_t mod[PARTS][KNOBS];          /* 0..100, or 255 for the patch setting */
} Player;
extern volatile Player player;
static inline int knob_value(int track, int knob)
{
    int v = player.mod[track][knob];
    return v == 255 ? song.patch[track].knob[knob] : v;
}
void player_init(void);
void start_song(int record);
void start_loop(int record);
void hit_drum(int lane, int vel, int live, int send);
void punch_in(void);
void record_knob(int knob, int value);
void stop_song(void);
void key_down(int key, int pitch, int velocity);
void key_up(int key);
uint32_t sounding_keys(int base);
int live_notes(void);
void sound_init(void);
void sound_reset(void);
void sound_start(int voice, int track, int pitch, int velocity);
void sound_release(int voice);
void sound_click(int strong);
void sound_drum(int lane, int velocity);
void sound_render(int32_t *lr, uint32_t n, uint32_t master);
