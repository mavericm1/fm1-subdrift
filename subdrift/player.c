/* SPDX-License-Identifier: MPL-2.0 */
#include "app.h"
#include "player.h"

volatile Player player;
enum { SEQUENCED = 1, PANEL = 32, MIDI_BASE = 128 };
typedef struct {
    uint32_t due, age;
    uint16_t source, take;             /* take index + 1, 0 if not being recorded */
    uint8_t track, key, velocity, sent, pedalled;
} Gate;
static Gate gate[VOICES];
static uint8_t pedal[NPORTS*16];
static uint32_t phase, serial, next_event;
static uint32_t usb_session;
static int dispatch, start_capture;
static Event chase[VOICES];
static int chasing;
static const uint8_t drum_note[LANES] = {36, 38, 42, 46, 45, 39};
static uint16_t drum_off[LANES];
static uint8_t played_live[LANES];  /* pattern + 1 if this hit rounds up to the next step */

static void drum_release(int lane)
{
    if (drum_off[lane])
        plat_midi_send(0x8908u | ((uint32_t)drum_note[lane] << 16), TO_USB);
    drum_off[lane] = 0;
}

void hit_drum(int lane, int vel, int live, int send)
{
    if (live && player.recording && player.loop && !player.lead) {
        uint32_t now = player.tick, step = (now + STEP/2)/STEP;
        song.drum[player.pattern][lane][step%16] = vel;
        if (step*STEP > now || (step*STEP == now && dispatch))
            played_live[lane] = player.pattern + 1;
        player.dirty = 1;
    }
    sound_drum(lane, vel);
    drum_release(lane);
    if (send && !song.mix[KIT].mute && plat_midi_out_room(TO_USB) > VOICES + LANES) {
        plat_midi_send(0x9909u | ((uint32_t)drum_note[lane] << 16) | ((uint32_t)vel << 24), TO_USB);
        drum_off[lane] = 1544;
    }
}

static void send_key(Gate *g, int on)
{
    uint32_t status = (on ? 0x90u : 0x80u) + g->track, v = on ? g->velocity : 0u;
    plat_midi_send((status >> 4) | (status << 8) | ((uint32_t)g->key << 16) | (v << 24), TO_USB);
    g->sent = on;
}

static void close_gate(int v)
{
    Gate *g = gate + v;
    if (!g->source)
        return;
    if (g->take) {
        Event *e = &scratch.event[g->take - 1];
        e->length = (uint16_t)clamp((int)player.tick - (int)onset(*e), 1, 65535);
        g->take = 0;
    }
    if (g->sent)
        send_key(g, 0);
    sound_release(v);
    g->source = g->pedalled = 0;
}

static void release_source(int src)
{
    int v;
    for (v = 0; v < VOICES; ++v)
        if (gate[v].source == src)
            close_gate(v);
}

static void capture(Gate *g)
{
    Event *e;
    if (player.taken + song.count >= CAPACITY || player.tick > LAST_TICK)
        return;
    e = &scratch.event[player.taken++];
    e->when = player.tick*4u + g->track;
    e->key = g->key;
    e->value = g->velocity;
    e->length = 0;                     /* grows on screen until close_gate */
    g->take = player.taken;
}

static void reset_mod(void)
{
    for (int t = 0; t < PARTS; ++t)
        for (int k = 0; k < KNOBS; ++k)
            player.mod[t][k] = 255;
}

void record_knob(int knob, int value)
{
    /* Keep the latest detent within a short burst on the same control. */
    int n = player.taken;
    Event *last = n ? scratch.event + n - 1 : 0;
    if (last && last->key == MOTION + knob && player.tick - onset(*last) < 4)
        last->value = value;
    else if (n + song.count < CAPACITY) {
        scratch.event[n] = (Event){player.tick*4 + player.track, 0, MOTION + knob, value};
        player.taken = n+1;
    } else
        return;
    player.mod[player.track][knob] = value;
}

/* A voice stolen from a live note also closes the note in the take. Keep
 * the player's fingers ahead of even a full chord in the accompaniment. */
static int priority(const Gate *g)
{
    if (!g->source)
        return 0;
    if (g->source == SEQUENCED)
        return song.mix[g->track].mute ? 1 : 2;
    return 3;
}

static void trigger(int src, int track, int key, int vel, uint32_t due)
{
    int v, pick = 0;
    Gate *g;
    if (track >= PARTS)
        return;
    if (src != SEQUENCED)
        release_source(src);
    for (v = 1; v < VOICES; ++v) {
        int a = priority(&gate[v]), b = priority(&gate[pick]);
        if (a < b || (a == b && gate[v].age < gate[pick].age))
            pick = v;
    }
    if (src == SEQUENCED && priority(&gate[pick]) > (song.mix[track].mute ? 1 : 2))
        return;
    close_gate(pick);
    g = gate + pick;
    g->source = src;
    g->age = ++serial;
    g->track = track;
    g->key = key;
    g->velocity = vel;
    g->due = due;
    if (src != SEQUENCED && player.recording && !player.lead && !start_capture)
        capture(g);
    sound_start(pick, track, key, vel);
    if (src < MIDI_BASE && !song.mix[track].mute && plat_midi_out_room(TO_USB) > VOICES + LANES)
        send_key(g, 1);
}

void key_down(int key, int pitch, int velocity)
{
    if (player.track == KIT)
        hit_drum(key % LANES, velocity, 1, 1);
    else
        trigger(PANEL + key, player.track, pitch, velocity, 0);
}
void key_up(int key) { release_source(PANEL + key); }

int live_notes(void)
{
    int active = 0;
    uint32_t lock = plat_lock();
    for (int i = 0; i < VOICES; ++i)
        active |= gate[i].source >= PANEL;
    plat_unlock(lock);
    return active;
}

uint32_t sounding_keys(int base)
{
    uint32_t mask = 0;
    for (int i = 0; i < VOICES; ++i) {
        int k = gate[i].key - base;
        if (gate[i].source && gate[i].track == player.track && (unsigned)k < NKEYS)
            mask |= 1u << k;
    }
    return mask;
}

static void receive_midi(void)
{
    uint32_t pkt;
    int port;
    uint32_t session = plat_usb_alive() ? plat_usb_session() : 0;
    if (session != usb_session) {
        usb_session = session;
        for (int v = 0; v < VOICES; ++v)
            if (gate[v].source >= MIDI_BASE && (gate[v].source - MIDI_BASE)/(16*128) == PORT_USB)
                close_gate(v);
        for (int ch = 0; ch < 16; ++ch)
            pedal[PORT_USB*16 + ch] = 0;
    }
    while (plat_midi_in(&pkt, &port)) {
        int st = (pkt >> 8) & 255, key = (pkt >> 16) & 127, vel = (pkt >> 24) & 127;
        int channel = port * 16 + (st & 15), src = MIDI_BASE + channel*128 + key, v;
        if ((st & 240) == 144 && vel && (player.track == KIT || (st & 15) == 9)) {
            for (v = 0; v < LANES; ++v)
                if (drum_note[v] == key)
                    hit_drum(v, vel, 1, 0);
        } else if ((st & 240) == 144 && vel)
            trigger(src, player.track, key, vel, 0);
        else if ((st & 240) == 128 || (st & 240) == 144) {
            for (v = 0; v < VOICES; ++v)
                if (gate[v].source == src) {
                    if (pedal[channel])
                        gate[v].pedalled = 1;
                    else
                        close_gate(v);
                }
        } else if ((st & 240) == 176 && (key == 64 || key == 120 || key == 123)) {
            pedal[channel] = key == 64 && vel >= 64;
            if (!pedal[channel])
                for (v = 0; v < VOICES; ++v)
                    if (gate[v].source >= MIDI_BASE && (gate[v].source - MIDI_BASE)/128 == channel &&
                        (key != 64 || gate[v].pedalled))
                        close_gate(v);
        }
    }
}

void player_init(void)
{
    int i;
    player = (Player){0};
    reset_mod();
    for (i = 0; i < VOICES; ++i)
        gate[i] = (Gate){0};
    dispatch = start_capture = chasing = 0;
    for (i = 0; i < NPORTS*16; ++i)
        pedal[i] = 0;
    for (i = 0; i < LANES; ++i)
        played_live[i] = drum_off[i] = 0;
    usb_session = 0;
    serial = 0;
    sound_init();
}

void stop_song(void)
{
    int v;
    for (v = 0; v < VOICES; ++v)
        close_gate(v);
    for (v = 0; v < LANES; ++v) {
        played_live[v] = 0;
        drum_release(v);
    }
    player.lead = player.playing = player.recording = player.loop = 0;
    start_capture = 0;
    chasing = 0;
    player.tick = player.cue;
    reset_mod();
}

void punch_in(void)
{
    player.recording = 1;
    start_capture = !player.loop;
}

void start_loop(int record)
{
    uint32_t lock = plat_lock();
    player.tick = 0;
    player.lead = record ? song.count_in*BAR : 0;
    player.loop = player.playing = 1;
    player.recording = record;
    phase = 0;
    dispatch = 1;
    plat_unlock(lock);
}

void start_song(int record)
{
    uint32_t i = 0, end = song_end(), lock;
    if (!record && player.cue >= end)
        return;
    /* Find notes crossing the cue here, outside the audio interrupt. */
    chasing = 0;
    while (i < song.count && onset(song.event[i]) < player.cue) {
        Event e = song.event[i++];
        if (e.key >= MOTION)
            player.mod[part(e)][e.key-MOTION] = e.value;
        else if (onset(e) + e.length > player.cue && chasing < VOICES)
            chase[chasing++] = e;
    }
    lock = plat_lock();
    next_event = i;
    player.end = end;
    player.tick = player.cue;
    player.recording = start_capture = record;
    player.lead = record ? song.count_in*BAR : 0;
    player.playing = 1;
    phase = 0;
    dispatch = 1;
    plat_unlock(lock);
}

static void play_tick(void)
{
    int v;
    if (player.lead) {
        if (!(player.lead % PPQ))
            sound_click(!(player.lead % BAR));
        return;
    }
    if (start_capture) {
        start_capture = 0;
        for (v = 0; v < VOICES; ++v)
            if (gate[v].source >= PANEL && gate[v].track == player.track && !gate[v].take)
                capture(&gate[v]);
    }
    for (v = 0; v < VOICES; ++v)
        if (gate[v].source == SEQUENCED && gate[v].due <= player.tick)
            close_gate(v);
    if ((!player.loop && !player.recording && player.tick >= player.end) || player.tick > LAST_TICK) {
        stop_song();
        return;
    }
    if ((song.click == 2 || (song.click == 1 && player.recording)) && !(player.tick % PPQ))
        sound_click(!(player.tick % BAR));
    if (!(player.tick % STEP)) {
        int pattern = player.loop ? player.pattern : pattern_at(player.tick/BAR);
        int step = player.tick/STEP % 16;
        if (pattern >= 0)
            for (int k = 0; k < LANES; ++k) {
                int vel = song.drum[pattern][k][step];
                if (vel && played_live[k] != pattern+1)
                    hit_drum(k, vel, 0, 1);
                played_live[k] = 0;
            }
    }
    if (player.loop)
        return;
    for (v = 0; v < chasing; ++v) {
        Event e = chase[v];
        trigger(SEQUENCED, part(e), e.key, e.value, onset(e) + e.length);
    }
    chasing = 0;
    int starts = 0;
    while (next_event < song.count && onset(song.event[next_event]) <= player.tick) {
        Event e = song.event[next_event++];
        if (e.key >= MOTION)
            player.mod[part(e)][e.key - MOTION] = e.value;
        else if (++starts <= VOICES)
            trigger(SEQUENCED, part(e), e.key, e.value, onset(e) + e.length);
    }
}

/* Integral phase preserves the fractional sample across every beat and tempo
 * change. Split the block at a tick so the downbeat does not walk across it. */
void app_render(int32_t *lr, uint32_t n, uint32_t master)
{
    const uint32_t period = 60u * 44100u;
    uint32_t inc;
    if (player.suspended) {
        while (n--) { *lr++ = 0; *lr++ = 0; }
        return;
    }
    receive_midi();
    inc = song.bpm * PPQ;
    while (n) {
        uint32_t frames = n;
        if (player.playing && dispatch) {
            dispatch = 0;
            play_tick();
        }
        if (player.playing) {
            uint32_t until = (period - phase + inc - 1u)/inc;
            if (frames > until)
                frames = until;
        }
        sound_render(lr, frames, master);
        for (int k = 0; k < LANES; ++k)
            if (drum_off[k]) {
                if (drum_off[k] <= frames)
                    drum_release(k);
                else
                    drum_off[k] -= frames;
            }
        lr += 2*frames;
        n -= frames;
        if (player.playing && (phase += frames*inc) >= period) {
            phase -= period;
            if (player.lead)
                --player.lead;
            else if (player.loop && player.tick == BAR-1)
                player.tick = 0;
            else
                ++player.tick;
            dispatch = 1;
        }
    }
}

void app_panic(void)
{
    stop_song();
    for (int i = 0; i < NPORTS*16; ++i)
        pedal[i] = 0;
    sound_reset();
}
