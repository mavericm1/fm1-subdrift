/* SPDX-License-Identifier: MPL-2.0
 * One keyboard engine, six percussion voices, four channel strips and a stereo
 * return. Oscillator tables and note increments are made once at boot. */
#ifdef PLAT_HOST
#include <string.h>
#else
void *memset(void *, int, unsigned);  /* felucca-bsp, chip/libc.c */
#endif
#include "app.h"
#include "player.h"
#include "fastmath.h"

enum { BANDS = 6, TABLE = 256 };
static float waves[WAVES][BANDS][TABLE + 1] PLAT_POOL;
static uint32_t pitch_inc[128];
static uint8_t pitch_band[128];

static float harmonic(int wave, int h)
{
    float r = 1.0f / h;
    if (h == 1)
        return 1;
    switch (wave) {
    case 0: return h == 2 ? .38f : h == 3 ? .19f : h == 5 ? .115f : h == 7 ? .064f : 0;
    case 1: return (h & 1) ? ((h & 2) ? -r*r : r*r) : 0;
    case 2: return r;
    case 3: return (h & 1) ? r : 0;
    case 4: return h == 3 ? .3f : h == 6 ? .37f : h == 9 ? .16f : h == 14 ? .18f : 0;
    case 5: return h == 2 ? .67f : h == 3 ? .38f : h == 4 ? .27f : h == 8 ? .15f : 0;
    default: return 0;
    }
}

static void tables(void)
{
    int w, b, i, h;
    static float sine[TABLE];
    for (i = 0; i < TABLE; ++i)
        sine[i] = fm_sinf(i * (FM_TWO_PI/TABLE));
    for (i = 0; i < 128; ++i) {
        float hz = 440.0f * fm_exp2f((i - 69)/12.0f);
        pitch_inc[i] = (uint32_t)(hz * (4294967296.0f/44100.0f));
        for (b = 0; b + 1 < BANDS && hz*(2 << b) < 20900.0f; ++b) {}
        pitch_band[i] = (uint8_t)b;
    }
    /* At each octave boundary drop partials that could fold above Nyquist. */
    for (w = 0; w < WAVES; ++w) {
        for (b = 0; b < BANDS; ++b) {
            float *p = waves[w][b], energy = 0;
            for (i = 0; i < TABLE; ++i)
                p[i] = 0;
            for (h = 1; h <= (1 << b); ++h) {
                float a = harmonic(w, h);
                if (a != 0)
                    for (i = 0; i < TABLE; ++i)
                        p[i] += a * sine[(i*h) & (TABLE - 1)];
                energy += a*a;
            }
            float norm = 1.0f/fm_sqrtf(energy);
            for (i = 0; i < TABLE; ++i)
                p[i] *= norm;
            p[TABLE] = p[0];
        }
    }
}

static inline float osc(const float *p, uint32_t phase)
{
    uint32_t i = phase >> 24;
    return p[i] + (p[i+1] - p[i]) * ((phase & 0xFFFFFFu) * (1.0f/16777216.0f));
}

enum { OFF, ATTACK, BODY, RELEASE };
typedef struct {
    uint32_t phase, second, inc;
    float gain, velocity, last, fade;
    uint8_t track, key, stage;
} Voice;
static Voice voices[VOICES];
static float bus[TRACKS][APP_BLOCK];
static float click_level;
static uint32_t click_phase, click_freq;

void sound_click(int strong)
{
    click_phase = 0;
    click_freq = strong ? pitch_inc[93] : pitch_inc[86];
    click_level = strong ? .14f : .10f;
}

void sound_start(int voice, int track, int key, int vel)
{
    Voice *v = voices + voice;
    v->stage = ATTACK;
    v->inc = pitch_inc[key];
    v->key = key;
    v->track = track;
    v->phase = v->second = 0;
    v->gain = 0;
    v->velocity = vel * (1.0f/127.0f);
    v->fade = v->last;                       /* soften a stolen voice */
}
void sound_release(int voice)
{
    if (voices[voice].stage)
        voices[voice].stage = RELEASE;
}

typedef struct {
    uint32_t phase, age;
    float amp, attack, drop, low, band;
} Drum;
static Drum drums[LANES];
static uint32_t rng;

void sound_drum(int lane, int velocity)
{
    static const float level[] = {.51f, .40f, .16f, .16f, .36f, .31f};
    if (lane == 2)
        drums[3].amp = 0;                 /* closed hat chokes the open hat */
    drums[lane] = (Drum){.amp = level[lane]*(velocity/127.0f), .attack = 1, .drop = 1};
}

static void percussion(uint32_t n)
{
    static const float decay[LANES] = {.99967f, .9995f, .99832f, .99966f, .99958f, .99948f};
    for (int k = 0; k < LANES; ++k) {
        Drum *v = drums + k;
        for (uint32_t i = 0; i < n && v->amp > .00001f; ++i) {
            rng = rng * 1664525u + 1013904223u;
            float noise = (rng >> 8)*(2.0f/16777216.0f) - 1.0f, z;
            if (k == 0 || k == 4) {
                float hz = k == 0 ? 51.0f + 132.0f*v->drop : 107.0f + 64.0f*v->drop;
                v->drop *= k == 0 ? .9976f : .9992f;
                v->phase += (uint32_t)(hz*(4294967296.0f/44100.0f));
                z = osc(waves[6][0], v->phase) + .16f*noise*v->drop*v->drop;
            } else if (k == 1) {
                v->phase += pitch_inc[54];
                v->low += .16f*(noise - v->low);
                z = .56f*v->drop*osc(waves[6][0], v->phase) + .82f*(noise - v->low);
                v->drop *= .9994f;
            } else if (k == 5) {
                v->low += .52f*(noise - v->low);
                v->band += .11f*(v->low - v->band);
                if (v->age == 480 || v->age == 971 || v->age == 1423)
                    v->drop = 1;
                z = 2.2f*(v->low - v->band)*v->drop;
                v->drop *= v->age < 1423 ? .994f : .99985f;
            } else {
                v->low += .63f*(noise - v->low);
                v->phase += pitch_inc[112];
                z = 1.45f*(noise - v->low) + .085f*osc(waves[3][1], v->phase);
            }
            bus[KIT][i] += z*v->amp*(1-v->attack);
            v->amp *= decay[k];
            v->attack *= .86f;
            ++v->age;
        }
    }
}

static void synth(uint32_t n)
{
    for (int j = 0; j < VOICES; ++j) {
        Voice *v = voices + j;
        if (!v->stage)
            continue;
        int t = v->track, w = song.patch[t].wave;
        const float *p = waves[w][pitch_band[v->key]];
        float a = knob_value(t, 1)*.01f, s = knob_value(t, 2)*.01f, r = knob_value(t, 3)*.01f;
        float attack = 1.0f / (80.0f + 66150.0f*a*a*a);       /* 1.8 ms .. 1.5 s */
        float decay = 1.0f / (2800.0f + 14000.0f*s);
        float release = 6.9f / (1323.0f + 131000.0f*r*r);    /* -60 dB in 30 ms .. 3 s */
        uint32_t spread = w == 2 ? v->inc/340 : w == 4 ? v->inc/750 : 0;
        for (uint32_t i = 0; i < n; ++i) {
            if (v->stage == ATTACK) {
                v->gain += attack;
                if (v->gain >= 1.0f) {
                    v->gain = 1.0f;
                    v->stage = BODY;
                }
            } else if (v->stage == BODY)
                v->gain += (s - v->gain)*decay;
            else {
                v->gain -= v->gain*release;
                if (v->gain < .00003f) {
                    v->stage = OFF;
                    v->last = 0;
                    break;
                }
            }
            float z = osc(p, v->phase);
            v->phase += v->inc;
            if (spread) {
                z = .63f*z + .37f*osc(p, v->second);
                v->second += v->inc + spread;
            }
            v->last = z * v->gain * v->velocity * .225f + v->fade;
            v->fade *= .96875f;
            bus[t][i] += v->last;
        }
    }
}

typedef struct {
    float tone, filter, bass, treble, gain, pan, send, low, high;
} Strip;
static Strip strip[TRACKS];
static float left[APP_BLOCK], right[APP_BLOCK], send[APP_BLOCK];

static void channels(uint32_t n)
{
    for (uint32_t i = 0; i < n; ++i)
        left[i] = right[i] = send[i] = 0;
    for (int t = 0; t < TRACKS; ++t) {
        const Mix *m = song.mix + t;
        Strip *c = strip + t;
        float gain = m->mute ? 0 : m->level*.01f;
        float low = fm_exp2f(m->low/6.0206f) - 1.0f, high = fm_exp2f(m->high/6.0206f) - 1.0f;
        float tone = t == KIT ? 1.0f : 1.0f - fm_expf(-.019f*fm_exp2f(knob_value(t, 0)*.071f));
        for (uint32_t i = 0; i < n; ++i) {
            c->tone += (tone - c->tone)*.009f;
            c->gain += (gain - c->gain)*.006f;
            c->pan += (m->pan*.02f - c->pan)*.006f;
            c->send += (m->send*.01f - c->send)*.006f;
            c->low += (low - c->low)*.006f;
            c->high += (high - c->high)*.006f;
            c->filter += (bus[t][i] - c->filter)*c->tone;
            float x = c->filter;
            c->bass += (x - c->bass)*.038f;         /* low shelf near 270 Hz */
            c->treble += (x - c->treble)*.385f;     /* high shelf near 3.4 kHz */
            x = (x + c->low*c->bass + c->high*(x - c->treble)) * c->gain;
            left[i] += x*(1 - fm_maxf(0, c->pan));
            right[i] += x*(1 + fm_minf(0, c->pan));
            send[i] += x*c->send;
        }
    }
}

/* Four unequal delay lines, an orthogonal feedback matrix and damping.
 * Each track has a post-fader send. The return feeds the stereo compressor. */
static float room[4][2053] PLAT_POOL, damp[4];
static int pos[4];
static float gain_now, envelope, reduction;

static inline void reverb(float x, float *l, float *r)
{
    static const int length[4] = {1327, 1559, 1867, 2053};
    float a = room[0][pos[0]], b = room[1][pos[1]], c = room[2][pos[2]], d = room[3][pos[3]];
    *l += .125f*(a + c - d);
    *r -= .125f*(b + c + d);
    float mix[4] = {a+b+c+d, a-b+c-d, a+b-c-d, a-b-c+d};
    for (int k = 0; k < 4; ++k) {
        damp[k] += .48f*(mix[k] - damp[k]);
        room[k][pos[k]] = x + .401f*damp[k];
        if (++pos[k] == length[k])
            pos[k] = 0;
    }
}

static inline int32_t output(float x)
{
    float a = fm_fabsf(x);
    if (a > .82f) {
        a = .82f + .17f * (a - .82f) / (a - .65f);
        x = x < 0 ? -a : a;
    }
    return (int32_t)(x * 8388607.0f);
}

void sound_init(void)
{
    tables();
    sound_reset();
}

void sound_reset(void)
{
    memset(voices, 0, sizeof voices);
    memset(drums, 0, sizeof drums);
    rng = 1;
    memset(strip, 0, sizeof strip);
    memset(room, 0, sizeof room);
    memset(damp, 0, sizeof damp);
    memset(pos, 0, sizeof pos);
    click_level = envelope = gain_now = 0;
    reduction = 1;
}

void sound_render(int32_t *lr, uint32_t n, uint32_t master)
{
    float gain = master / 4096.0f;
    float threshold = fm_exp2f(-.041f*song.comp);
    for (int t = 0; t < TRACKS; ++t)
        for (uint32_t i = 0; i < n; ++i)
            bus[t][i] = 0;
    synth(n);
    percussion(n);
    channels(n);
    for (uint32_t i = 0; i < n; ++i) {
        float l = left[i], r = right[i], click = 0;
        reverb(send[i], &l, &r);
        float peak = fm_maxf(fm_fabsf(l), fm_fabsf(r));
        envelope += (peak - envelope)*(peak > envelope ? .018f : .00018f);
        float target = (song.comp && envelope > threshold) ? .25f + .75f*threshold/envelope : 1.0f;
        reduction += (target - reduction)*.009f;
        if (click_level > .00001f) {
            click = click_level * osc(waves[6][0], click_phase);
            click_phase += click_freq;
            click_level *= .993f;
        }
        gain_now += (gain - gain_now)*.004f;
        lr[2*i] = output((l*reduction + click)*gain_now);
        lr[2*i+1] = output((r*reduction + click)*gain_now);
    }
}
