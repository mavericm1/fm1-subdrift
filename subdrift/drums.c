/* SPDX-License-Identifier: MPL-2.0
 * SEQ edits a single bar. ARP orders those bars under the linear tracks. */
static const uint8_t whites[16] = PLAT_WHITE_KEYS, blacks[11] = PLAT_BLACK_KEYS;
static const char *const lanes[] = {"Kick", "Snare", "Hat", "Open", "Tom", "Clap"};
static uint8_t *step_at(int index)
{
    return &song.drum[player.pattern][ui.lane][index];
}

static void drum_select(int k)
{
    ui.step = k;
    if (*step_at(k))
        ui.velocity = *step_at(k);
}

static void step_toggle(int k)
{
    uint32_t lock;
    if (!player.recording)
        snapshot();
    ui.step = k;
    lock = plat_lock();
    uint8_t *cell = step_at(k);
    *cell = *cell ? 0 : ui.velocity;
    if (!player.playing && *cell)
        hit_drum(ui.lane, *cell, 0, 1);
    player.dirty = 1;
    plat_unlock(lock);
}

static void pattern_key(int key, int velocity)
{
    for (int i = 0; i < 16; ++i)
        if (whites[i] == key) {
            step_toggle(i);
            return;
        }
    for (int i = 0; i < LANES; ++i)
        if (blacks[i] == key) {
            ui.lane = i;
            drum_select(ui.step);
            uint32_t lock = plat_lock();
            hit_drum(i, velocity, 1, 1);
            plat_unlock(lock);
            return;
        }
}

static void drum_turn(int enc, int d)
{
    switch (enc) {
    case EN_PRESET: player.pattern = clamp(player.pattern + d, 0, PATTERNS-1); break;
    case EN_ALGO: ui.step = clamp(ui.step + d, 0, 15); break;
    case EN_K1: ui.lane = clamp(ui.lane + d, 0, LANES-1); break;
    case EN_K2:
        ui.velocity = clamp(ui.velocity + d, 1, 127);
        if (*step_at(ui.step)) {
            if (!player.recording)
                snapshot();
            *step_at(ui.step) = ui.velocity;
            player.dirty = 1;
        }
        break;
    }
    drum_select(ui.step);
}

static void change_chain(int remove)
{
    if (player.playing) {
        app_say("Stop to edit", "");
        return;
    }
    if (remove) {
        if (!song.sections)
            return;
        snapshot();
        --song.sections;
        for (int i = ui.section; i < song.sections; ++i)
            song.chain[i] = song.chain[i+1];
        if (ui.section && ui.section == song.sections)
            --ui.section;
    } else {
        if (song.sections == CHAIN) {
            app_say("Chain full", "");
            return;
        }
        snapshot();
        if (song.sections)
            ++ui.section;
        for (int i = song.sections; i > ui.section; --i)
            song.chain[i] = song.chain[i-1];
        ++song.sections;
        song.chain[ui.section] = (Section){player.pattern + 1, 1};
    }
    player.dirty = 1;
}

static void chain_turn(int enc, int d)
{
    Section *s = song.chain + ui.section;
    if (enc == EN_ALGO && song.sections)
        ui.section = clamp(ui.section + d, 0, song.sections-1);
    else if (enc == EN_PRESET && !song.sections)
        player.pattern = clamp(player.pattern + d, 0, PATTERNS-1);
    else if (player.playing)
        app_say("Stop to edit", "");
    else if (enc == EN_K2) {
        if (song.repeat == (d > 0))
            return;
        snapshot();
        song.repeat = d > 0;
        player.dirty = 1;
    } else if (song.sections && (enc == EN_PRESET || enc == EN_K1)) {
        snapshot();
        if (enc == EN_PRESET) {
            s->pattern = clamp(s->pattern + d, 0, PATTERNS);
            if (s->pattern)
                player.pattern = s->pattern - 1;
        } else
            s->bars = clamp(s->bars + d, 1, 64);
        player.dirty = 1;
    }
}
