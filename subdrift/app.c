/* SPDX-License-Identifier: MPL-2.0 */
#include "player.h"
#include "song.c"

enum { SONG, ROLL, SYNTH, MIXER, DRUMS, ORDER, FILES };
static struct {
    uint32_t buttons, keys;
    int octave, page, melodic;
    int step, velocity, lane, section;
    int pitch, zoom, note_vel, length, moving;
    int slot, target, action, confirm;
    uint32_t confirm_at;
    uint32_t sel_at;
    int sel_held;
    uint32_t home_at, last_frame, message_at;
    int home_down, help, redraw, was_playing, speak;
    char message[48];
} ui;

#include "drums.c"
#include "roll.c"
#include "projects.c"
#include "display.c"

static void collect_take(void)
{
    if (finish_take()) {
        if (ui.page == ROLL)
            roll_select();
        ui.redraw = 1;
    }
}

static void halt(void)
{
    uint32_t lock = plat_lock();
    stop_song();
    plat_unlock(lock);
    collect_take();
}

static void select_track(int t)
{
    if (player.loop && t != KIT)
        halt();
    if (player.recording && t != player.track) {
        app_say("Stop to change track", "");
        return;
    }
    player.track = t;
    ui.moving = 0;
    if (t < PARTS) {
        ui.melodic = t;
        if (ui.page == ROLL)
            roll_select();
        if (ui.page == DRUMS || ui.page == ORDER)
            ui.page = SONG;
    } else if (ui.page == SYNTH || ui.page == ROLL)
        ui.page = SONG;
}

static void transport(int record)
{
    ui.moving = 0;
    if (record && !player.recording && player.track < PARTS && song.count == CAPACITY) {
        app_say("Song full", "GLO to clear or undo");
        return;
    }
    if (player.playing) {
        if (record && !player.recording && (player.loop || player.track != KIT)) {
            if (player.loop)
                snapshot();
            uint32_t lock = plat_lock();
            punch_in();
            plat_unlock(lock);
        } else
            halt();
    } else if (ui.page == DRUMS || (record && player.track == KIT)) {
        ui.page = DRUMS;
        if (record)
            snapshot();
        start_loop(record);
    } else {
        start_song(record);
        if (!player.playing)
            app_say(player.cue ? "No music after cue" : "REC or EDIT to begin", "");
    }
}

static void synth_turn(int enc, int d)
{
    Patch *p = &song.patch[player.track];
    uint32_t lock = plat_lock();
    if (enc == EN_PRESET)
        *p = presets[clamp(p->preset + d, 0, PRESETS-1)];
    else if (enc == EN_ALGO)
        p->wave = clamp(p->wave + d, 0, WAVES-1);
    else {
        int k = enc - EN_K1;
        int value = clamp(knob_value(player.track, k) + d, 0, 100);
        if (player.recording && player.motion) {
            if (!player.lead)
                record_knob(k, value);
            plat_unlock(lock);
            return;
        }
        p->knob[k] = value;
        player.mod[player.track][k] = 255;
    }
    player.dirty = 1;
    plat_unlock(lock);
}

static void mix_turn(int enc, int d)
{
    Mix *m = song.mix + player.track;
    switch (enc) {
    case EN_ALGO: m->pan = clamp(m->pan + d, -50, 50); break;
    case EN_PRESET: song.comp = clamp(song.comp + d, 0, 100); break;
    case EN_K1: m->level = clamp(m->level + d, 0, 100); break;
    case EN_K2: m->low = clamp(m->low + d, -12, 12); break;
    case EN_K3: m->high = clamp(m->high + d, -12, 12); break;
    case EN_K4: m->send = clamp(m->send + d, 0, 100); break;
    }
    player.dirty = 1;
}

static void song_turn(int enc, int d)
{
    if (enc == EN_ALGO) {
        if (!player.playing)
            player.cue = player.tick = clamp((int)(player.cue/BAR) + d, 0, LAST_TICK/BAR)*BAR;
        return;
    }
    if (enc == EN_PRESET) {
        if (player.track < PARTS)
            synth_turn(enc, d);
        return;
    }
    if (enc == EN_K1)
        song.bpm = clamp(song.bpm + d, 40, 240);
    if (enc == EN_K2 && !player.recording)
        song.grid = clamp(song.grid + d, 0, GRID_COUNT - 1);
    if (enc == EN_K3)
        song.click = clamp(song.click + d, 0, 2);
    if (enc == EN_K4)
        song.count_in = clamp(song.count_in + d, 0, 2);
    player.dirty = 1;
}

void app_init(void)
{
    memset(&ui, 0, sizeof ui);
    ui.velocity = 100;
    ui.pitch = 60;
    ui.note_vel = 100;
    ui.length = STEP;
    ui.zoom = 3;
    new_song();
    player_init();
    boot_project();
}

static void sd_input(void)
{
    uint32_t buttons = plat_buttons(), down = buttons & ~ui.buttons, keys, lock;
    int i, d;
    if (down) {
        ui.redraw = ui.speak = 1;
        ui.message[0] = 0;
    }
    ui.buttons = buttons;
    collect_take();
    if (ui.confirm && (plat_ms() - ui.confirm_at > 3500 || (down & ~(1u << B_SEL)))) {
        ui.redraw = 1;
        ui.confirm = 0;
    }
    if (down >> B_SAVE & 1u)
        save_project(ui.slot);
    if (down >> B_GLO & 1u) {
        ui.page = FILES;
        ui.action = 0;
        ui.target = ui.slot;
    }
    if (down & ((1u << B_PLAY) | (1u << B_REC)))
        transport((down >> B_REC) & 1);
    if (player.loop && (down & ((1u << B_ARP) | (1u << B_GLO) | (1u << B_ENV) | (1u << B_FX) | (1u << B_EDIT))))
        halt();
    if (down & ((1u << B_ARP) | (1u << B_SEQ))) {
        select_track(KIT);
        if (player.track == KIT)
            ui.page = down >> B_ARP & 1u ? ORDER : DRUMS;
    }
    if (down >> B_FX & 1u)
        ui.page = MIXER;
    if (down >> B_ENV & 1u) {
        select_track(ui.melodic);
        if (player.track != KIT)
            ui.page = SYNTH;
    }
    if (down >> B_LFO & 1u) {
        player.motion ^= 1;
        app_say("Motion", player.motion ? "armed" : "off");
    }
    if (down >> B_EDIT & 1u) {
        if (ui.page == ROLL) {
            if (player.playing)
                app_say("Stop to edit", "");
            else if (roll_index() < 0)
                roll_find();
            else
                ui.moving ^= 1;
        } else {
            select_track(ui.melodic);
            if (player.track < PARTS) {
                ui.page = ROLL;
                roll_select();
            }
        }
    }
    if (ui.page != ORDER)
        ui.sel_held = 0;
    if ((down >> B_SEL & 1u) && ui.page == FILES)
        project_action();
    else if (ui.page == ORDER) {
        if (down >> B_SEL & 1u) {
            ui.sel_at = plat_ms();
            ui.sel_held = 1;
        }
        if (ui.sel_held && (plat_ms() - ui.sel_at >= 650 || !(buttons >> B_SEL & 1u))) {
            change_chain(plat_ms() - ui.sel_at >= 650);
            ui.sel_held = 0;
            ui.redraw = ui.speak = 1;
        }
    } else if ((down >> B_SEL & 1u) && ui.page == DRUMS)
        step_toggle(ui.step);
    else if ((down >> B_SEL & 1u) && ui.page == ROLL)
        roll_note(ui.pitch, ui.note_vel, 1);
    else if (down >> B_SEL & 1u) {
        song.mix[player.track].mute ^= 1;
        player.dirty = 1;
    }
    if (down >> B_OCTUP & 1u)
        ui.octave = clamp(ui.octave + 1, -4, 4);
    if (down >> B_OCTDN & 1u)
        ui.octave = clamp(ui.octave - 1, -4, 4);
    if (down & ((1u << B_OCTUP) | (1u << B_OCTDN)))
        app_say("Octave", decimal(ui.octave));
    if (down >> B_HOME & 1u) {
        ui.home_at = plat_ms();
        ui.home_down = 1;
    }
    if (ui.home_down && !ui.help && plat_ms() - ui.home_at >= 500)
        ui.help = ui.redraw = 1;
    if (ui.home_down && !(buttons >> B_HOME & 1u)) {
        if (!ui.help) {
            if (player.loop)
                halt();
            if (ui.page == SONG && !player.playing)
                player.cue = player.tick = 0;
            ui.page = SONG;
        }
        ui.home_down = ui.help = 0;
        ui.redraw = ui.speak = 1;
    }
    for (i = 0; i < NE; ++i) {
        if (!(d = plat_enc(i)))
            continue;
        d = clamp(d, -10000, 10000);
        ui.redraw = ui.speak = 1;
        ui.message[0] = 0;
        ui.confirm = 0;
        if (i == EN_SELECT)
            select_track(clamp(player.track + d, 0, KIT));
        else if (ui.page == SYNTH)
            synth_turn(i, d);
        else if (ui.page == MIXER)
            mix_turn(i, d);
        else if (ui.page == DRUMS)
            drum_turn(i, d);
        else if (ui.page == ORDER)
            chain_turn(i, d);
        else if (ui.page == ROLL)
            roll_turn(i, d);
        else if (ui.page == FILES)
            project_turn(i, d);
        else
            song_turn(i, d);
    }
    touch_poll();
    keys = touch_keys();
    if (keys != ui.keys) {
        ui.redraw = 1;
        for (i = 0; i < NKEYS; ++i) {
            uint32_t bit = 1u << i;
            if (!((keys ^ ui.keys) & bit))
                continue;
            if ((keys & bit) && ui.page == DRUMS) {
                pattern_key(i, touch_vel(i));
                continue;
            }
            if ((keys & bit) && ui.page == ROLL && !player.playing)
                roll_note(53 + i + ui.octave*12, touch_vel(i), 0);
            lock = plat_lock();
            if (keys & bit)
                key_down(i, 53 + i + ui.octave*12, touch_vel(i));
            else
                key_up(i);
            plat_unlock(lock);
        }
        ui.keys = keys;
    }
    static const uint8_t page_button[] = {B_HOME, B_EDIT, B_ENV, B_FX, B_SEQ, B_ARP, B_GLO};
    uint32_t leds = (1u << page_button[ui.page]) | (player.motion << B_LFO) |
                    (player.recording << B_REC) | (player.playing << B_PLAY) |
                    ((player.dirty || player.taken) << B_SAVE);
    uint32_t dim = 0;
    if (ui.page == DRUMS) {
        for (i = 0; i < 16; ++i)
            if (*step_at(i))
                dim |= 1u << whites[i];
        keys |= (1u << blacks[ui.lane]) | (1u << whites[player.playing ? (int)(player.tick/STEP%16) : ui.step]);
    } else if (player.track < PARTS) {
        keys |= sounding_keys(53 + ui.octave*12);
        int k = ui.pitch-53-ui.octave*12;
        if (ui.page == ROLL && (unsigned)k < NKEYS)
            dim |= 1u << k;
    }
    plat_play_red(player.recording);
    plat_leds(leds, keys);
    plat_lights_mid(0, dim);
}

void app_ui_init(void)
{
    touch_on(1);
    ui.redraw = 1;
}

static void announce_page(void)
{
    char line[180] = "";
    append(line, sizeof line, pages[ui.page]);
    if (ui.page == SONG || ui.page == FILES)
        append(line, sizeof line, number(" ", ui.slot+1, ". "));
    else
        append(line, sizeof line, ". ");
    append(line, sizeof line, number("Track ", player.track+1, ". "));
    append(line, sizeof line, track_name(player.track));
    append(line, sizeof line, number(". Bar ", player.tick/BAR + 1, ". "));
    if (ui.page == ROLL) {
        append(line, sizeof line, note_text(ui.pitch));
        append(line, sizeof line, number(" length ", ui.length, " ticks"));
        append(line, sizeof line, number(" velocity ", ui.note_vel, ". "));
    } else if (ui.page == DRUMS) {
        append(line, sizeof line, pattern_text(player.pattern));
        append(line, sizeof line, number(" step ", ui.step+1, ". "));
        append(line, sizeof line, lanes[ui.lane]);
    } else if (ui.page == ORDER)
        append(line, sizeof line, number("Chain bars ", chain_bars(), ". "));
    else if (ui.page == FILES)
        append(line, sizeof line, action_name(ui.action));
    else if (ui.page == SYNTH)
        append(line, sizeof line, wave_names[song.patch[player.track].wave]);
    else if (ui.page == MIXER)
        append(line, sizeof line, number("Level ", song.mix[player.track].level, ". "));
    else
        append(line, sizeof line, number("", song.bpm, " bpm. "));
    if (player.playing)
        append(line, sizeof line, player.recording ? " Recording." : " Playing.");
    ann_say(line, 0, ANN_NOW);
}

void app_frame(void)
{
    sd_input();
    uint32_t now = plat_ms();
    if (ui.message[0] && now - ui.message_at > 1350) {
        ui.message[0] = 0;
        ui.redraw = 1;
    }
    if (ann_where() || (ui.speak && ann_on() && !ui.message[0]))
        announce_page();
    ann_tick(now);
    ui.speak = 0;
    if (ui.redraw || ui.was_playing != player.playing ||
        (player.playing && now - ui.last_frame >= 45)) {
        ui.redraw = 0;
        ui.last_frame = now;
        ui.was_playing = player.playing;
        draw_display();
    }
}
void app_input_only(void) { sd_input(); }
int app_sysex(const uint8_t *p, uint32_t n)
{
    (void)p;
    (void)n;
    return 0; /* leave project transfers to the platform companion */
}
void app_say(const char *a, const char *b)
{
    ui.message[0] = 0;
    append(ui.message, sizeof ui.message, a);
    if (b && *b) {
        append(ui.message, sizeof ui.message, " ");
        append(ui.message, sizeof ui.message, b);
    }
    ui.redraw = 1;
    ui.message_at = plat_ms();
    ann_say(ui.message, 0, ANN_NOW);
}

#ifdef PLAT_HOST
int app_expect(const char *what, int *got)
{
    if (!strcmp(what, "recording")) *got = player.recording;
    else if (!strcmp(what, "lead")) *got = !!player.lead;
    else if (!strcmp(what, "bpm")) *got = song.bpm;
    else if (!strcmp(what, "slot")) *got = ui.slot+1;
    else if (!strcmp(what, "armed")) *got = player.motion;
    else if (!strcmp(what, "tone")) *got = player.track == KIT ? -1 : knob_value(player.track, 0);
    else if (!strcmp(what, "moves")) {
        *got = 0;
        for (int i = 0; i < song.count; ++i)
            if (part(song.event[i]) == player.track && song.event[i].key >= MOTION)
                ++*got;
    }
    else if (!strcmp(what, "playing")) *got = player.playing;
    else if (!strcmp(what, "bar")) *got = player.tick/BAR + 1;
    else if (!strcmp(what, "track")) *got = player.track + 1;
    else if (!strcmp(what, "moving")) *got = ui.moving;
    else if (!strcmp(what, "pitch")) *got = ui.pitch;
    else if (!strcmp(what, "velocity")) *got = ui.note_vel;
    else if (!strcmp(what, "length")) *got = ui.length;
    else if (!strcmp(what, "onset")) *got = roll_index() < 0 ? -1 : (int)onset(song.event[roll_index()]);
    else if (!strcmp(what, "preset")) *got = player.track == KIT ? -1 : song.patch[player.track].preset;
    else if (!strcmp(what, "muted")) *got = song.mix[player.track].mute;
    else if (!strcmp(what, "pattern")) *got = player.pattern + 1;
    else if (!strcmp(what, "sections")) *got = song.sections;
    else if (!strcmp(what, "bars")) *got = chain_bars();
    else if (!strcmp(what, "hits")) {
        *got = 0;
        for (int k = 0; k < LANES; ++k)
            for (int j = 0; j < 16; ++j)
                *got += !!song.drum[player.pattern][k][j];
    }
    else if (!strcmp(what, "dirty")) *got = player.dirty;
    else if (!strcmp(what, "events")) *got = song.count;
    else if (!strcmp(what, "notes")) {
        *got = 0;
        for (int i = 0; i < song.count; ++i)
            if (part(song.event[i]) == player.track && song.event[i].key < MOTION)
                ++*got;
    } else return 0;
    return 1;
}
#endif
