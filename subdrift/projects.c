/* SPDX-License-Identifier: MPL-2.0
 * Two song files. The platform writes the inactive copy, checks it, and
 * commits its header last. The last selected slot is a separate A/B object.
 * Only occupied events travel to flash or over USB. No writes during play. */
/* The companion implementation is included after app.c on the simulator. */
static uint32_t cp_crc(uint32_t c, const uint8_t *p, uint32_t n);
#define SONG_MAGIC 0x31524453u                 /* "SDR1", little endian */
#define PREF_MAGIC 0x31504453u
enum { FILE_ROOM = 17 * 4096, SLOT_COUNT = 2 };
static const plat_file_t slots[] = {
    {0x97000u, 0xA8000u, FILE_ROOM}, {0xB9000u, 0xCA000u, FILE_ROOM}
};
_Static_assert(sizeof(Event) == 8 && sizeof(Song) == 67388, "SDR1 layout changed");
_Static_assert(sizeof(Song) + PLAT_FILE_HEAD <= FILE_ROOM, "Song must fit in one slot copy");
_Static_assert(PLAT_DATA_LO <= 0x97000u && PLAT_DATA_HI >= 0xDB000u, "Project area overlaps code");

static int valid_song(const Song *s, uint32_t size)
{
    if (!s || size < sizeof(Song) - CAPACITY*sizeof(Event) || size > sizeof(Song) ||
        s->magic != SONG_MAGIC || s->count > CAPACITY || size != song_bytes(s) ||
        s->checksum != cp_crc(0, (const uint8_t *)s+8, size-8) ||
        s->bpm < 40 || s->bpm > 240 || s->grid >= GRID_COUNT ||
        s->click > 2 || s->count_in > 2 || s->comp > 100 || s->sections > CHAIN || s->repeat > 1)
        return 0;
    for (int t = 0; t < TRACKS; ++t) {
        const Mix *m = s->mix+t;
        if (m->level > 100 || m->send > 100 || m->mute > 1 || m->pan < -50 || m->pan > 50 ||
            m->low < -12 || m->low > 12 || m->high < -12 || m->high > 12)
            return 0;
        if (t == KIT)
            break;
        if (s->patch[t].preset >= PRESETS || s->patch[t].wave >= WAVES)
            return 0;
        for (int k = 0; k < KNOBS; ++k)
            if (s->patch[t].knob[k] > 100)
                return 0;
    }
    for (int j = 0; j < s->sections; ++j)
        if (s->chain[j].pattern > PATTERNS || !s->chain[j].bars || s->chain[j].bars > 64)
            return 0;
    for (int i = 0; i < PATTERNS; ++i)
        for (int k = 0; k < LANES; ++k)
            for (int j = 0; j < 16; ++j)
                if (s->drum[i][k][j] > 127)
                    return 0;
    for (int i = 0; i < s->count; ++i) {
        Event e = s->event[i];
        if (part(e) >= PARTS || onset(e) > LAST_TICK || (i && onset(e) < onset(s->event[i-1])))
            return 0;
        if (e.key < MOTION ? (!e.length || !e.value || e.value > 127) :
            (e.key >= MOTION+KNOBS || e.length || e.value > 100))
            return 0;
    }
    return 1;
}

/* The platform checks a copy's header on read. Check its contents too.
 * Cache the validated flash pointer so USB downloads don't scan the entire
 * song for every packet. Never modify flash just because a read failed. */
static const Song *saved[SLOT_COUNT];
static uint32_t damaged[SLOT_COUNT];

static void check_slot(int slot)
{
    const plat_file_t *f = slots + slot;
    int n = plat_file_size(f);
    const Song *s = (const Song *)plat_file_data(f);
    damaged[slot] = 0;
    if (n >= 0 && !valid_song(s, n)) {
        int a = (const uint8_t *)s == plat_data(f->a + PLAT_FILE_HEAD);
        uint32_t other = a ? f->b : f->a;
        damaged[slot] = a ? f->a : f->b;
        /* A read-only view with just the alternate copy. */
        plat_file_t fallback = {other, other, FILE_ROOM};
        s = (const Song *)plat_file_data(&fallback);
        n = plat_file_size(&fallback);
        if (n < 0 || !valid_song(s, n))
            s = 0;
    }
    saved[slot] = s;
}

static int store_project(int slot, const Song *s, uint32_t size)
{
    const plat_file_t *f = &slots[slot];
    const uint8_t *p = (const uint8_t *)s;
    /* After recovery, make sure begin writes over the damaged copy. Only
     * invalidate its head on an explicit save, keeping the good one intact. */
    if (damaged[slot] && saved[slot]) {
        const uint32_t zero = 0;
        if (plat_data_write(damaged[slot], &zero, sizeof zero) ||
            memcmp(plat_data(damaged[slot]), &zero, sizeof zero))
            return 0;
        damaged[slot] = 0;
    }
    if (plat_file_begin(f, size))
        return 0;
    for (uint32_t off = 0; off < size; off += 2048) {
        uint32_t n = size-off < 2048 ? size-off : 2048;
        if (plat_file_write(f, off, p+off, n))
            return 0;
    }
    if (plat_file_commit(f, size, cp_crc(0, p, size)))
        return 0;
    check_slot(slot);
    return saved[slot] && !damaged[slot];
}

static int remember(int slot)
{
    if (slot != ui.slot) {
        uint32_t pref[2] = {PREF_MAGIC, (uint32_t)slot};
        if (plat_store_save(OBJ_SETTINGS, pref, sizeof pref))
            return 0;
        ui.slot = slot;
    }
    return 1;
}

static void save_project(int slot)
{
    if (player.playing || ui.keys || live_notes()) {
        app_say(player.playing ? "Stop to save" : "Release keys to save", "");
        return;
    }
    uint32_t size = song_bytes(&song);
    song.magic = SONG_MAGIC;
    song.checksum = cp_crc(0, (const uint8_t *)&song + 8, size-8);
    if (!store_project(slot, &song, size) || !remember(slot))
        app_say("Save failed", "");
    else {
        player.dirty = 0;
        app_say("Saved", slot ? "Song 2" : "Song 1");
    }
}

/* Suspend only the reader of the song while replacing its large arrays.
 * No flash access or bulk copy happens under the interrupt lock. */
static void use_project(const Song *s)
{
    player.suspended = 1;
    app_panic();
    if (s)
        memcpy(&song, s, song_bytes(s));
    else
        new_song();
    can_undo = 0;
    player.tick = player.cue = player.track = player.pattern = player.motion = player.dirty = 0;
    ui.step = ui.lane = ui.section = ui.melodic = ui.moving = ui.confirm = ui.octave = 0;
    ui.page = SONG;
    player.suspended = 0;
}

static int load_project(int slot)
{
    if (damaged[slot] && !saved[slot]) {
        app_say("Invalid song", "");
        return 0;
    }
    if (!remember(slot)) {
        app_say("Load failed", "");
        return 0;
    }
    use_project(saved[slot]);
    if (damaged[slot])
        app_say("Recovered previous save", "");
    return 1;
}

static void boot_project(void)
{
    uint32_t pref[2];
    for (int i = 0; i < SLOT_COUNT; ++i)
        check_slot(i);
    if (plat_store_load(OBJ_SETTINGS, pref, sizeof pref) == (int)sizeof pref &&
        pref[0] == PREF_MAGIC && pref[1] < SLOT_COUNT)
        ui.slot = pref[1];
    load_project(ui.slot);
}

enum { UNDO, LOAD, SAVE_AS, NEW_SONG, CLEAR_TRACK, CLEAR_MOTION, CLEAR_PATTERN, CLEAR_CHAIN, ACTIONS };
static const char *const actions[] = {"Undo", "Load", "Save as", "New song", "Clear track",
                                      "Clear motion", "Clear pattern", "Clear chain"};

static void project_turn(int enc, int d)
{
    if (enc == EN_ALGO)
        ui.action = clamp(ui.action + d, 0, ACTIONS-1);
    else if (enc == EN_PRESET)
        ui.target = clamp(ui.target + d, 0, SLOT_COUNT-1);
}

static void project_action(void)
{
    if (player.playing) {
        app_say("Stop first", "");
        return;
    }
    if (ui.action == UNDO) {
        if (!can_undo) {
            app_say("Nothing to undo", "");
            return;
        }
        player.suspended = 1;
        app_panic();
        copy_music(&scratch, &song);
        copy_music(&song, &previous);
        copy_music(&previous, &scratch);
        ui.section = 0;
        player.suspended = 0;
        player.dirty = 1;
        app_say(can_undo == 1 ? "Undone" : "Redone", "");
        can_undo = 3 - can_undo;
        return;
    }
    if (!ui.confirm) {
        ui.confirm = 1;
        ui.confirm_at = plat_ms();
        return;
    }
    ui.confirm = 0;
    if (ui.action == LOAD) {
        if (load_project(ui.target) && !damaged[ui.target])
            app_say("Loaded", ui.slot ? "Song 2" : "Song 1");
        return;
    }
    if (ui.action == SAVE_AS) {
        save_project(ui.target);
        ui.page = SONG;
        return;
    }
    if (ui.action == NEW_SONG)
        use_project(0);
    else {
        snapshot();
        if (ui.action == CLEAR_CHAIN || (ui.action == CLEAR_TRACK && player.track == KIT)) {
            song.sections = 0;
            ui.section = 0;
        } else if (ui.action == CLEAR_PATTERN)
            memset(song.drum[player.pattern], 0, sizeof song.drum[0]);
        else {
            int keep = 0;
            for (int i = 0; i < song.count; ++i) {
                Event e = song.event[i];
                if (part(e) != player.track || (ui.action == CLEAR_MOTION && e.key < MOTION))
                    song.event[keep++] = e;
            }
            song.count = keep;
        }
    }
    player.dirty = 1;
    ui.page = SONG;
    app_say(ui.action == NEW_SONG ? "New song" : "Cleared", "");
}

/* The companion reads saved projects, not live edits. A transfer is staged
 * in idle take memory. Check both the wire CRC and the file schema before
 * touching either flash copy, even after a cable disconnect or a new take. */
int app_file_busy(void) { return player.playing || player.taken || player.dirty || ui.keys || live_notes(); }
int app_file(uint32_t i, plat_file_info_t *f)
{
    if (i >= SLOT_COUNT)
        return -1;
    f->name = i ? "song2.sdr" : "song1.sdr";
    f->kind = PLAT_FK_PROJECT;
    f->flags = PLAT_FF_READ | PLAT_FF_WRITE;
    f->size = saved[i] ? song_bytes(saved[i]) : 0;
    f->room = sizeof(Song);
    return 0;
}
int app_file_read(uint32_t i, uint32_t off, uint8_t *dst, uint32_t n)
{
    if (i >= SLOT_COUNT || !saved[i])
        return -1;
    uint32_t size = song_bytes(saved[i]);
    if (off > size || n > size - off)
        return -1;
    memcpy(dst, (const uint8_t *)saved[i]+off, n);
    return 0;
}
int app_file_begin(uint32_t i, uint32_t size)
{
    return i < SLOT_COUNT && size <= sizeof scratch && !app_file_busy() ? 0 : -1;
}
int app_file_write(uint32_t i, uint32_t off, const uint8_t *src, uint32_t n)
{
    if (i >= SLOT_COUNT || off > sizeof scratch || n > sizeof scratch - off || app_file_busy())
        return -1;
    memcpy((uint8_t *)&scratch + off, src, n);
    return 0;
}
int app_file_commit(uint32_t i, uint32_t size, uint32_t crc)
{
    if (i >= SLOT_COUNT || app_file_busy() || !valid_song(&scratch, size) ||
        cp_crc(0, (const uint8_t *)&scratch, size) != crc || !store_project(i, &scratch, size))
        return -1;
    if (i == (uint32_t)ui.slot)
        use_project(&scratch);
    app_say("Imported", i ? "Song 2" : "Song 1");
    return 0;
}
int app_file_delete(uint32_t i) { return -1; }
