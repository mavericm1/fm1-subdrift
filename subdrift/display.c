/* SPDX-License-Identifier: MPL-2.0
 * 240 x 240. Draw in three bands from a single position snapshot. The
 * center changes by page, the transport and bottom four controls stay put. */
#define INK RGB(13, 20, 28)
#define TILE RGB(25, 36, 47)
#define HIGH RGB(37, 53, 67)
#define RULE RGB(53, 70, 84)
#define SOFT RGB(158, 177, 193)
#define PAPER RGB(240, 246, 247)
#define MINT RGB(103, 229, 199)
#define CORAL RGB(255, 135, 111)
#define GOLD RGB(255, 202, 110)
static const uint16_t colors[] = {MINT, GOLD, RGB(187, 169, 255), CORAL};
static const char *const pages[] = {"Song", "Roll", "Synth", "Mix", "Beat", "Chain", "Songs"};
static const char *const knob_names[] = {"Tone", "Attack", "Body", "Release"};
static const char *const click_names[] = {"Off", "Rec", "On"};
static const char *const tracks[] = {"1", "2", "3", "D"};
static uint32_t frame_tick;

static void append(char *out, int room, const char *value)
{
    int i = 0;
    while (i < room-1 && out[i])
        ++i;
    while (i < room-1 && value && *value)
        out[i++] = *value++;
    out[i] = 0;
}

/* Small display strings are consumed as they are drawn. No printf or heap
 * on the device, and never called from an interrupt. */
static const char *number(const char *before, int v, const char *after)
{
    static char buf[12][32];
    static int index;
    char digits[12], *b = buf[index];
    int n = 0;
    index = (index + 1) % 12;
    b[0] = 0;
    append(b, 32, before);
    if (v < 0) {
        append(b, 32, "-");
        v = -v;
    }
    do {
        digits[n++] = '0' + v%10;
        v /= 10;
    } while (v);
    while (n)
        append(b, 32, (char[]){digits[--n], 0});
    append(b, 32, after);
    return b;
}
static const char *decimal(int v) { return number("", v, ""); }
static const char *note_text(int note)
{
    static const char *const names[] = {"C","C#","D","D#","E","F","F#","G","G#","A","A#","B"};
    return number(names[note%12], note/12-1, "");
}
static const char *pattern_text(int pattern)
{
    static const char *const names[] = {"A","B","C","D","E","F","G","H","I","J","K","L","M","N","O","P"};
    return pattern < 0 ? "Rest" : names[pattern];
}
static const char *track_name(int t) { return t == KIT ? "Drums" : patch_names[song.patch[t].preset]; }
static const char *pan_text(int v)
{
    return v == 0 ? "Mid" : number(v < 0 ? "L " : "R ", v < 0 ? -v : v, "");
}
static const char *db_text(int v) { return number(v > 0 ? "+" : "", v, " dB"); }

static void mid(int x, int y, const felucca_font_t *f, const char *s, uint16_t c)
{
    cv_text(x - text_w(f, s)/2, y, f, s, c);
}
static void end_text(int x, int y, const felucca_font_t *f, const char *s, uint16_t c)
{
    cv_text(x - text_w(f, s), y, f, s, c);
}
static void outline(int x, int y, int w, int h, uint16_t c)
{
    cv_rect(x, y, w, 1, c);
    cv_rect(x, y+h-1, w, 1, c);
    cv_rect(x, y, 1, h, c);
    cv_rect(x+w-1, y, 1, h, c);
}
static void control(int col, const char *label, const char *v, uint16_t color)
{
    int x = 30+col*60;
    if (col)
        cv_rect(x-30, 7, 1, 29, RULE);
    mid(x, 3, &FONT_XS, label, SOFT);
    mid(x, 19, &FONT_B, v, color);
}
static void hint(const char *s)
{
    cv_rect(0, 41, 240, 21, INK);
    int left = CAPACITY - song.count - player.taken;
    int warn = player.recording && !player.loop && left <= 128;
    if (ui.message[0])
        s = ui.message;
    else if (warn)
        s = left > 0 ? number("Room for ", left, " more events") : "Song full   PLAY to stop";
    mid(120, 44, &FONT_XS, s, ui.message[0] || warn ? GOLD : SOFT);
}

static void header(void)
{
    int t = player.track;
    const char *name = ui.help ? "Controls" : ui.page == ROLL && ui.moving ? "Move" : pages[ui.page];
    const char *suffix = ui.page == SONG ? tracks[ui.slot] : ui.page == DRUMS ? pattern_text(player.pattern) : tracks[t];
    uint16_t color = ui.help || ui.page == FILES ? PAPER : colors[t];
    int x = cv_text(8, 5, &FONT_M, name, PAPER);
    if (!ui.help && ui.page != FILES && ui.page != ORDER)
        x = cv_text(x+5, 5, &FONT_M, suffix, color);
    if (player.dirty || player.taken)
        cv_rect(x+4, 8, 4, 4, GOLD);
    if (ui.help) {
        end_text(231, 10, &FONT_XS, "Release HOME to close", MINT);
    } else {
        int lead = player.lead;
        char place[16] = "";
        if (lead)
            append(place, 16, number("In ", (lead+PPQ-1)/PPQ, ""));
        else {
            append(place, 16, decimal(frame_tick/BAR + 1));
            append(place, 16, number(".", (frame_tick/PPQ)%4 + 1, ""));
        }
        int a = 164 - text_w(&FONT_B, place);
        if (player.recording) {
            cv_rect(a-16, 13, 10, 6, CORAL);
            cv_rect(a-14, 11, 6, 10, CORAL);
        } else if (player.playing) {
            for (int i = 0; i < 6; ++i)
                cv_rect(a-15, 11+i, i*2+1, 11-i*2, MINT);
        } else
            cv_rect(a-14, 12, 9, 9, SOFT);
        cv_text(a, 8, &FONT_B, place, player.recording ? CORAL : PAPER);
        cv_rect(173, 9, 1, 15, RULE);
        end_text(232, 8, &FONT_B, number("", song.bpm, " bpm"), SOFT);
    }
    cv_rect(8, 32, 224, 1, RULE);
}

static void track_row(int t, int y)
{
    uint16_t color = song.mix[t].mute ? SOFT : colors[t];
    int selected = t == player.track;
    cv_rect(6, y, 228, 24, selected ? HIGH : TILE);
    cv_rect(8, y+2, 19, 20, selected ? color : INK);
    mid(17, y+4, &FONT_B, song.mix[t].mute ? "M" : tracks[t], selected ? INK : color);
    cv_text(32, y+4, &FONT_B, track_name(t), selected ? PAPER : color);
}

static void song_notes(const Event *ev, int count, int start, int current)
{
    for (int i = 0; i < count; ++i) {
        Event e = ev[i];
        int on = (int)onset(e) - start, t = part(e);
        int off = e.length ? on + e.length : (int)frame_tick - start + 1;
        if (on >= 8*BAR)
            break;
        if (off <= 0 || e.key >= MOTION)
            continue;
        int x0 = 88 + clamp(on*18/BAR, 0, 143);
        int x1 = 88 + clamp((off*18+BAR-1)/BAR, 0, 144);
        int y = 22 + t*26 + clamp((78 - (int)e.key)/2, 0, 16);
        cv_rect(x0, y, clamp(x1 - x0, 2, 232-x0), 3, current ? PAPER : song.mix[t].mute ? SOFT : colors[t]);
    }
}

static void overview(void)
{
    int start = frame_tick/(8*BAR)*8;
    cv_text(9, 1, &FONT_XS, "SELECT  Track", SOFT);
    for (int t = 0; t < TRACKS; ++t)
        track_row(t, 19 + t*26);
    for (int j = 0; j < 8; ++j) {
        int x = 88 + j*18;
        if (j % (start >= 996 ? 2 : 1) == 0 && start+j < 9999)
            mid(x+8, 1, &FONT_XS, decimal(start+j+1), (int)(frame_tick/BAR) == start+j ? PAPER : SOFT);
        for (int t = 0; t < TRACKS; ++t)
            cv_rect(x, 19 + t*26, 1, 24, j%4 == 0 ? RULE : INK);
        int p = pattern_at(start+j);
        if (p >= 0) {
            cv_rect(x+2, 100, 15, 18, song.mix[KIT].mute ? SOFT : CORAL);
            mid(x+9, 101, &FONT_B, pattern_text(p), INK);
        }
    }
    song_notes(song.event, song.count, start*BAR, 0);
    if (player.taken)
        song_notes(scratch.event, player.taken, start*BAR, 1);
    if (!song.count && !song.sections && !player.playing) {
        int y = 19 + 26*player.track;
        cv_rect(93, y+2, 137, 20, HIGH);
        mid(161, y+4, &FONT_B, player.track == KIT ? "SEQ  Edit a beat" : "REC  Start a take", PAPER);
    }
    int x = 88 + (frame_tick % (8*BAR))*18/BAR;
    cv_rect(x, 18, 2, 104, player.recording ? CORAL : PAPER);
    cv_text(9, 125, &FONT_XS, "ALGO  Bar", SOFT);
    mid(120, 125, &FONT_XS, "SEL  Mute", SOFT);
    end_text(231, 125, &FONT_XS, number(ui.octave >= 0 ? "OCT +" : "OCT ", ui.octave, ""), SOFT);
}

static void roll_notes(const Event *ev, int count, int start, int step, int low, int selected)
{
    for (int i = 0; i < count; ++i) {
        Event e = ev[i];
        int on = (int)onset(e) - start;
        int off = e.length ? on + e.length : (int)frame_tick - start + 1;
        if (on >= 16*step)
            break;
        if (off <= 0 || part(e) != player.track || e.key < low || e.key >= low+12)
            continue;
        int x = 38 + clamp(on*12/step, 0, 191), y = 19+(low+11-e.key)*10;
        int right = 38 + clamp((off*12 + step-1)/step, 0, 192);
        int w = clamp(right-x-1, 2, 230-x);
        uint16_t color = i == selected ? PAPER : colors[player.track];
        cv_rect(x, y, w, 8, color);
        if (w > 4) {
            cv_rect(x+1, y+5, w-2, 2, HIGH);
            cv_rect(x+1, y+5, (w-2)*e.value/127, 2, color);
        }
    }
}

static void piano_roll(void)
{
    int step = roll_step[ui.zoom], start = frame_tick/(step*16)*(step*16);
    int low = clamp(ui.pitch-5, 0, 116);
    int cursor = 38 + (frame_tick - start)*12/step;
    uint16_t accent = ui.moving ? GOLD : colors[player.track];
    cv_text(8, 0, &FONT_XS, "TIME", SOFT);
    for (int j = 0; j < 12; ++j) {
        int key = low+11-j, y = 18+j*10;
        int black = (0x54A >> (key%12)) & 1;
        cv_rect(7, y, 28, 9, key == ui.pitch ? accent : black ? RULE : SOFT);
        if (!(key%12) || key == ui.pitch)
            mid(21, y-1, &FONT_T, note_text(key), INK);
        cv_rect(38, y, 192, 9, key == ui.pitch ? HIGH : black ? INK : TILE);
    }
    for (int j = 0; j < 16; ++j) {
        int at = start + j*step, x = 38 + 12*j;
        if (j % 4 == 0 && at <= LAST_TICK)
            cv_text(x+2, 0, &FONT_XS, at%PPQ ? number("+", at%PPQ, "t") :
                    number("", at/BAR+1, number(".", at/PPQ%4+1, "")), SOFT);
        cv_rect(x, 17, 1, 121, j%4 == 0 ? RULE : HIGH);
    }
    roll_notes(song.event, song.count, start, step, low, player.playing ? -1 : roll_index());
    if (player.taken)
        roll_notes(scratch.event, player.taken, start, step, low, -1);
    if (player.playing)
        cv_rect(cursor, 17, 2, 121, player.recording ? CORAL : PAPER);
    else {
        int x = 38 + ((int)frame_tick-start)/step*12, y = 18+(low+11-ui.pitch)*10;
        cv_rect(x, 14, 12, 3, accent);
        outline(x-1, y-1, 14, 12, ui.moving ? GOLD : PAPER);
    }
}

static void synth_page(void)
{
    int t = player.track;
    const Patch *p = song.patch+t;
    cv_text(9, 2, &FONT_XS, "PRESET", SOFT);
    cv_text(9, 16, &FONT_M, patch_names[p->preset], colors[t]);
    if (memcmp(p, presets+p->preset, sizeof(Patch)))
        cv_rect(105, 22, 4, 4, colors[t]);
    cv_text(125, 2, &FONT_XS, "ALGO   Wave", SOFT);
    cv_text(125, 16, &FONT_M, wave_names[p->wave], PAPER);
    for (int k = 0; k < KNOBS; ++k) {
        int y = 45 + 24*k, v = knob_value(t, k);
        cv_text(9, y+2, &FONT_XS, number("K", k+1, ""), SOFT);
        cv_text(31, y+1, &FONT_B, knob_names[k], PAPER);
        cv_rect(91, y+7, 100, 5, HIGH);
        cv_rect(91, y+7, v, 5, player.mod[t][k] == 255 ? colors[t] : CORAL);
        end_text(231, y+1, &FONT_B, decimal(v), PAPER);
    }
}

static void mix_page(void)
{
    cv_text(9, 1, &FONT_XS, "Track", SOFT);
    cv_text(89, 1, &FONT_XS, "Level", SOFT);
    mid(174, 1, &FONT_XS, "Pan", SOFT);
    end_text(231, 1, &FONT_XS, "Send", SOFT);
    for (int t = 0; t < TRACKS; ++t) {
        int y = 19 + 26*t;
        const Mix *m = song.mix+t;
        track_row(t, y);
        cv_rect(89, y+9, 58, 6, INK);
        if (m->mute)
            cv_text(95, y+4, &FONT_XS, "Muted", SOFT);
        else
            cv_rect(89, y+9, 58*m->level/100, 6, colors[t]);
        mid(174, y+4, &FONT_B, pan_text(m->pan), PAPER);
        end_text(230, y+4, &FONT_B, decimal(m->send), PAPER);
    }
    cv_text(9, 125, &FONT_XS, "ALGO  Pan", SOFT);
    end_text(231, 125, &FONT_XS, number("PRESET  Master comp  ", song.comp, ""), MINT);
}

static void drums_page(void)
{
    cv_text(9, 1, &FONT_XS, "Step", SOFT);
    for (int j = 0; j < LANES; ++j) {
        int y = 19 + j*20;
        if (j == ui.lane)
            cv_rect(6, y, 228, 19, HIGH);
        cv_text(9, y+1, &FONT_B, lanes[j], j == ui.lane ? CORAL : SOFT);
    }
    for (int k = 0; k < 16; ++k) {
        int x = 55 + k*11;
        int active = player.playing && !player.lead && frame_tick/STEP%16 == (unsigned)k;
        if (k%4 == 0)
            mid(x+4, 1, &FONT_XS, decimal(k/4+1), PAPER);
        for (int j = 0; j < LANES; ++j) {
            int y = 21 + j*20;
            int vel = song.drum[player.pattern][j][k];
            cv_rect(x, y, 9, 15, active ? SOFT : k%4 == 0 ? RULE : TILE);
            if (vel) {
                int height = 2+vel*13/127;
                cv_rect(x, y+15-height, 9, height, active ? PAPER : CORAL);
            }
            if (j == ui.lane && k == ui.step)
                outline(x-1, y-1, 11, 17, PAPER);
        }
        if (active)
            cv_rect(x, 15, 9, 2, MINT);
    }
}

static void order_page(void)
{
    int n = song.sections;
    if (!n) {
        mid(120, 16, &FONT_M, "Drum chain", PAPER);
        mid(120, 54, &FONT_B, "SEQ   Make a beat", SOFT);
        mid(120, 78, &FONT_B, "PRESET   Choose a beat", SOFT);
        mid(120, 102, &FONT_B, "SEL   Add it here", CORAL);
        return;
    }
    int first = clamp(ui.section-2, 0, n > 5 ? n-5 : 0);
    cv_text(12, 1, &FONT_XS, "Slot", SOFT);
    cv_text(62, 1, &FONT_XS, "Beat", SOFT);
    cv_text(133, 1, &FONT_XS, "Bars", SOFT);
    end_text(228, 1, &FONT_XS, "Starts", SOFT);
    int bar = 0;
    for (int i = 0; i < n && i < first+5; ++i) {
        Section s = song.chain[i];
        if (i >= first) {
            int y = 19 + (i-first)*24;
            int current = (int)(frame_tick/BAR);
            if (song.repeat)
                current %= chain_bars();
            cv_rect(7, y, 226, 22, i == ui.section ? HIGH : TILE);
            if (i == ui.section)
                cv_rect(7, y, 3, 22, CORAL);
            if (player.playing && current >= bar && current < bar+s.bars)
                cv_rect(230, y, 3, 22, MINT);
            cv_text(15, y+3, &FONT_B, decimal(i+1), i == ui.section ? PAPER : SOFT);
            cv_text(64, y+3, &FONT_B, pattern_text(s.pattern-1), s.pattern ? CORAL : SOFT);
            cv_text(134, y+3, &FONT_B, decimal(s.bars), PAPER);
            end_text(226, y+3, &FONT_B, decimal(bar+1), SOFT);
        }
        bar += s.bars;
    }
}

static const char *action_name(int action)
{
    if (action == UNDO && can_undo == 2)
        return "Redo";
    if (action == CLEAR_TRACK && player.track == KIT)
        return "Clear drum chain";
    return actions[action];
}
static const char *action_target(int action)
{
    if (action == LOAD || action == SAVE_AS)
        return number("Song ", ui.target+1, "");
    if (action == CLEAR_TRACK || action == CLEAR_MOTION)
        return track_name(player.track);
    if (action == CLEAR_PATTERN)
        return pattern_text(player.pattern);
    if (action == UNDO)
        return can_undo ? "Last edit" : "Empty";
    return "";
}
static void project_page(void)
{
    cv_text(9, 1, &FONT_XS, number("Song ", ui.slot+1, player.dirty ? "   Unsaved" : "   In memory"), SOFT);
    end_text(231, 1, &FONT_XS, number("", song.count, " / 8192 events"), SOFT);
    if (ui.confirm) {
        mid(120, 32, &FONT_M, action_name(ui.action), PAPER);
        mid(120, 62, &FONT_B, action_target(ui.action), GOLD);
        const char *warning = ui.action == SAVE_AS ? "Replaces the destination" :
            ui.action == NEW_SONG || ui.action == LOAD ? "Leaves the current song" : "Removes these events";
        mid(120, 99, &FONT_B, warning, CORAL);
        return;
    }
    int first = clamp(ui.action-2, 0, ACTIONS-5);
    for (int i = first; i < first+5; ++i) {
        int y = 20 + 24*(i-first);
        cv_rect(7, y, 226, 22, i == ui.action ? HIGH : TILE);
        if (i == ui.action)
            cv_rect(7, y, 3, 22, MINT);
        cv_text(15, y+3, &FONT_B, action_name(i), i == ui.action ? PAPER : SOFT);
        end_text(225, y+3, &FONT_B, action_target(i), i == ui.action ? MINT : SOFT);
    }
}

static void help_page(void)
{
    static const char *const label[] = {"SELECT", "ALGO", "EDIT", "ENV  /  LFO", "SEQ  /  ARP", "FX", "GLO"};
    static const char *const use[] = {"Change track", "Cue bar on Song", "Piano roll", "Synth  /  Motion",
                                       "Beat  /  Chain", "Mixer", "Undo and songs"};
    for (int i = 0; i < 7; ++i) {
        cv_text(9, 3+i*20, &FONT_B, label[i], MINT);
        cv_text(100, 3+i*20, &FONT_S, use[i], PAPER);
    }
}

static void footer(void)
{
    int t = player.track;
    uint16_t color = colors[t];
    if (ui.help) {
        mid(120, 4, &FONT_B, "REC  Record     PLAY  Start or stop", PAPER);
        mid(120, 23, &FONT_XS, "SAVE  Store song     HOME  Song or rewind", MINT);
        hint("OCT - / +   Change keyboard range");
    } else if (ui.page == SONG) {
        control(0, "K1  Tempo", decimal(song.bpm), color);
        control(1, "K2  Snap", grid_names[song.grid], color);
        control(2, "K3  Click", click_names[song.click], color);
        control(3, "K4  Count", song.count_in ? number("", song.count_in, song.count_in == 1 ? " bar" : " bars") : "Off", color);
        hint(player.recording ? "PLAY  Stop take     SELECT  Track when stopped" : "EDIT  Roll     ENV  Synth     Hold HOME  Help");
    } else if (ui.page == ROLL) {
        control(0, "K1  Pitch", note_text(ui.pitch), color);
        control(1, "K2  Gate", number("", ui.length, "t"), color);
        control(2, "K3  Vel", decimal(ui.note_vel), color);
        control(3, "K4  Grid", roll_zoom[ui.zoom], color);
        hint(player.playing ? "PLAY  Stop to edit" :
             ui.moving ? "ALGO  Move     K1  Pitch     EDIT  Done" :
             roll_index() >= 0 ? "SEL  Delete     EDIT  Move     ALGO  Time" : "SEL  Add    EDIT  Find    PRESET  Bar");
    } else if (ui.page == SYNTH) {
        cv_text(9, 4, &FONT_XS, "LFO   Motion", SOFT);
        cv_text(9, 19, &FONT_B, player.motion ? "Armed" : "Off", player.motion ? CORAL : PAPER);
        end_text(231, 4, &FONT_XS, "SELECT   Track", SOFT);
        end_text(231, 19, &FONT_B, song.mix[t].mute ? "Muted" : track_name(t), color);
        hint("REC  Take     SEL  Mute     FX  Mixer");
    } else if (ui.page == MIXER) {
        Mix m = song.mix[t];
        control(0, "K1  Level", decimal(m.level), color);
        control(1, "K2  Low", db_text(m.low), color);
        control(2, "K3  High", db_text(m.high), color);
        control(3, "K4  Reverb", decimal(m.send), color);
        hint("SELECT  Track      SEL  Mute      HOME  Song");
    } else if (ui.page == DRUMS) {
        control(0, "K1  Drum", lanes[ui.lane], color);
        control(1, "K2  Vel", decimal(ui.velocity), color);
        control(2, "ALGO  Step", decimal(ui.step+1), color);
        control(3, "PRESET", pattern_text(player.pattern), color);
        hint("White  Steps    Black  Drums    ARP  Chain");
    } else if (ui.page == ORDER) {
        Section section = song.chain[ui.section];
        control(0, "ALGO  Slot", song.sections ? decimal(ui.section+1) : "-", color);
        control(1, "PRESET", pattern_text(song.sections ? section.pattern-1 : player.pattern), color);
        control(2, "K1  Bars", song.sections ? decimal(section.bars) : "-", color);
        control(3, "K2  End", song.repeat ? "Repeat" : "Once", color);
        char b[48] = "SEL  Add ";
        append(b, 48, pattern_text(player.pattern));
        append(b, 48, "      Hold SEL  Remove");
        hint(b);
    } else {
        mid(120, 4, &FONT_B, ui.confirm ? "SEL   Confirm" : "ALGO   Choose an action", ui.confirm ? CORAL : PAPER);
        mid(120, 23, &FONT_XS, ui.confirm ? "HOME   Cancel" : "PRESET   Choose song 1 or 2", MINT);
        hint(ui.confirm ? "Turn any knob to cancel" : "SEL  Choose     SAVE  Save active song");
    }
}

static void draw_display(void)
{
    frame_tick = player.tick;
    cv_begin(240, 34, INK);
    header();
    cv_blit(0, 0);
    cv_begin(240, 144, INK);
    if (ui.help)
        help_page();
    else switch (ui.page) {
    case SONG: overview(); break;
    case ROLL: piano_roll(); break;
    case SYNTH: synth_page(); break;
    case MIXER: mix_page(); break;
    case DRUMS: drums_page(); break;
    case ORDER: order_page(); break;
    case FILES: project_page(); break;
    }
    cv_blit(0, 34);
    cv_begin(240, 62, TILE);
    footer();
    cv_blit(0, 178);
}

void app_splash(void)
{
    lcd_fill(0, 0, 240, 240, INK);
    cv_begin(240, 86, INK);
    mid(120, 1, &FONT_L, "Subdrift", PAPER);
    for (int j = 0; j < TRACKS; ++j)
        cv_rect(66+j*28, 44, 24, 3, colors[j]);
    mid(120, 63, &FONT_S, "Song recorder", SOFT);
    cv_blit(0, 77);
}
