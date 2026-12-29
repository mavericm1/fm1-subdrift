/* SPDX-License-Identifier: MPL-2.0
 * The cursor is the song cue. Selecting a cell never quantizes its contents.
 * Zoom to a single tick to reach very close starts of the same pitch. */
static const uint8_t roll_step[] = {96, 48, 32, 24, 16, 12, 6, 1};
static const char *const roll_zoom[] = {"1/4", "1/8", "1/8T", "1/16", "1/16T", "1/32", "1/64", "1 tick"};

static int note_at(uint32_t tick, int pitch, int ignore)
{
    int res = roll_step[ui.zoom];
    uint32_t first = (tick/res)*res;
    int lo = 0, hi = song.count, found = -1;
    while (lo < hi) {
        int mid = (lo+hi)/2;
        if (onset(song.event[mid]) < first)
            lo = mid+1;
        else
            hi = mid;
    }
    for (int i = lo; i < song.count; ++i) {
        Event e = song.event[i];
        if (onset(e) >= first + res)
            break;
        if (i != ignore && part(e) == player.track && e.key == pitch) {
            if (onset(e) == tick)
                return i;
            if (found < 0)
                found = i;
        }
    }
    return found;
}
static int roll_index(void) { return note_at(player.cue, ui.pitch, -1); }

static void cut_event(int index)
{
    --song.count;
    for (int i = index; i < song.count; ++i)
        song.event[i] = song.event[i+1];
}

static void insert_event(Event e)
{
    int i = song.count++;
    while (i && onset(song.event[i-1]) > onset(e)) {
        song.event[i] = song.event[i-1];
        --i;
    }
    song.event[i] = e;
}

static void roll_select(void)
{
    int i = roll_index();
    if (i >= 0) {
        ui.length = song.event[i].length;
        ui.note_vel = song.event[i].value;
    }
}

/* On an empty cell, EDIT finds the next note, skipping as many empty bars
 * as necessary. Leave the onset intact even at a coarse zoom level. */
static void roll_find(void)
{
    int first = -1, next = -1;
    for (int i = 0; i < song.count; ++i) {
        Event e = song.event[i];
        if (part(e) != player.track || e.key >= MOTION)
            continue;
        if (first < 0)
            first = i;
        if (onset(e) >= player.cue) {
            next = i;
            break;
        }
    }
    if (first < 0) {
        app_say("Play a key or press SEL", "");
        return;
    }
    Event e = song.event[next < 0 ? first : next];
    player.cue = player.tick = onset(e);
    ui.pitch = e.key;
    roll_select();
}

/* White and black keys insert tones into a chord or focus one already
 * present. Only an explicit SEL can remove a note. */
static void roll_note(int pitch, int vel, int toggle)
{
    if (player.playing) {
        app_say("Stop to edit", "");
        return;
    }
    ui.moving = 0;
    ui.pitch = pitch;
    int i = roll_index();
    if (i >= 0 && !toggle) {
        roll_select();
        return;
    }
    if (i < 0 && song.count == CAPACITY) {
        app_say("Song full", "");
        return;
    }
    snapshot();
    if (i >= 0) {
        cut_event(i);
        roll_select();
    } else {
        ui.note_vel = vel;
        insert_event((Event){player.cue*4 + player.track, ui.length, pitch, vel});
    }
    player.dirty = 1;
}

static void roll_turn(int enc, int d)
{
    if (player.playing) {
        app_say("Stop to edit", "");
        return;
    }
    int i = roll_index(), step = roll_step[ui.zoom];
    if (enc == EN_K4) {
        ui.zoom = clamp(ui.zoom + d, 0, 7);
        if (i >= 0)
            player.cue = player.tick = onset(song.event[i]);
        roll_select();
        return;
    }
    if (enc == EN_K2 || enc == EN_K3) {
        /* A take may have put a new note under a stationary cursor. */
        roll_select();
        if (enc == EN_K2)
            ui.length = clamp(ui.length + step*d, 1, 65535);
        else
            ui.note_vel = clamp(ui.note_vel + d, 1, 127);
        if (i >= 0) {
            snapshot();
            if (enc == EN_K2)
                song.event[i].length = ui.length;
            else
                song.event[i].value = ui.note_vel;
            player.dirty = 1;
        }
        return;
    }
    int pitch = ui.pitch;
    int tick = ui.moving && i >= 0 ? (int)onset(song.event[i]) : (int)player.cue;
    if (enc == EN_K1)
        pitch = clamp(pitch + d, 0, 127);
    else
        tick = clamp(tick + (enc == EN_PRESET ? BAR : step)*d, 0, LAST_TICK);
    if (ui.moving && i >= 0) {
        Event e = song.event[i];
        if (note_at(tick, pitch, i) >= 0) {
            app_say("Occupied", "Zoom in or move elsewhere");
            return;
        }
        if (e.key == pitch && onset(e) == (uint32_t)tick)
            return;
        snapshot();
        cut_event(i);
        e.when = tick*4 + player.track;
        e.key = pitch;
        insert_event(e);
        player.dirty = 1;
    }
    player.cue = player.tick = tick;
    ui.pitch = pitch;
    roll_select();
}
