/* BGHall - Hall je Area und Area-Typ fuer BG2EE (x64), als vorgeschaltete OpenAL32.dll.
 * Alle OpenAL-Funktionen werden an soft_oal.dll (OpenAL Soft) weitergereicht (bghall.def).
 * Hier liegen nur alGenSources (Stereo-Musik unveraendert ausgeben) und alcMakeContextCurrent: Sobald das Spiel seinen Ton startet, werden zwei Aufrufe umgelenkt:
 *   CSoundMixer::SetEnvironment  (Areawechsel) -> Hall einstellen
 *   CSoundImp::CreateBuffer      (neuer Sound) -> Hallanteil nach Kanal
 * Raumklang: override/SNDRESRF.2DA (Area oder DUNGEON, FOREST, CITY, OUTDOOR, INDOOR -> Raum)
 *            override/SNDENVRN.2DA (Raum -> ENVIRONMENT, VOLUME, DECAY, DAMPING, REVERB_LEVEL)
 * Die Dateien des Spiels werden nicht veraendert. Fehlt eine Stelle, bleibt alles wie im Original. */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include "AL/al.h"
#include "AL/alc.h"
#include "AL/alext.h"
#include "AL/efx.h"
#include "AL/efx-presets.h"
#include "patterns.h"

#define VERSION_TEXT "BGHall 0.4"
#define NCHAN 21

/* Reihenfolge wie in SNDCHANN.2DA */
static const char *const CHANNEL[NCHAN] = {
    "NARRATIO","AREA_AMB","ACTIONS","SWINGS","CASTING","GUI","DIALOG",
    "CHARACT0","CHARACT1","CHARACT2","CHARACT3","CHARACT4","CHARACT5",
    "MONSTER","HITS","MISSILE","AMBIENTL","AMBIENTN","WALKINGC","WALKINGM","ARMOR" };
static const int CHANNEL_DEF[NCHAN] = {
    0, 0, 80, 80, 90, 0, 100,
    100, 100, 100, 100, 100, 100,
    100, 80, 80, 0, 30, 60, 60, 50 };

static const struct { const char *name; EFXEAXREVERBPROPERTIES p; } PRESET[] = {
#define P(n, m) { n, EFX_REVERB_PRESET_##m }
    P("Generic",GENERIC), P("PaddedCell",PADDEDCELL), P("Room",ROOM), P("Bathroom",BATHROOM),
    P("LivingRoom",LIVINGROOM), P("StoneRoom",STONEROOM), P("Auditorium",AUDITORIUM), P("ConcertHall",CONCERTHALL),
    P("Cave",CAVE), P("Arena",ARENA), P("Hangar",HANGAR), P("CarpetedHallway",CARPETEDHALLWAY),
    P("Hallway",HALLWAY), P("StoneCorridor",STONECORRIDOR), P("Alley",ALLEY), P("Forest",FOREST),
    P("City",CITY), P("Mountains",MOUNTAINS), P("Quarry",QUARRY), P("Plain",PLAIN),
    P("ParkingLot",PARKINGLOT), P("SewerPipe",SEWERPIPE), P("Underwater",UNDERWATER), P("Drugged",DRUGGED),
    P("Dizzy",DIZZY), P("Psychotic",PSYCHOTIC)
#undef P
};

enum { T_DUNGEON, T_FOREST, T_CITY, T_OUTDOOR, T_INDOOR, NTYPE };
static const char *const TYPE[NTYPE] = { "DUNGEON", "FOREST", "CITY", "OUTDOOR", "INDOOR" };   /* Zeilen in SNDRESRF.2DA */

static HMODULE g_self, g_soft;
static CRITICAL_SECTION g_lock;
static char g_dir[MAX_PATH], g_file[3][MAX_PATH + 32];     /* INI, SNDRESRF, SNDENVRN */
#define g_ini g_file[0]
static FILE *g_log;
static int g_log_sounds, g_sounds;

static struct {
    int enabled, strength, decay, distance, treble, treble_from;
    float send[NCHAN];
} cfg;
static FILETIME g_time[3];

#define MAXROWS 4096
static struct { char area[32], room[32]; } g_ref[MAXROWS];
static struct { char name[32]; int env; float volume, decay, damping, level; } g_room[MAXROWS];
static int g_nref, g_nroom;
static DWORD g_ini_check;

static int g_type = -1;             /* Typ der aktuellen Area, -1 = noch keine */
static char g_area[9];
static int g_hooked;                /* 0 noch nicht versucht, 1 aktiv, -1 nicht moeglich */
static ALCcontext *g_ctx;
static ALuint g_slot, g_effect, g_filter;
static int g_eax;

#define AL_FUNCS(X) \
    X(LPALGENEFFECTS, alGenEffects) X(LPALEFFECTI, alEffecti) X(LPALEFFECTF, alEffectf) X(LPALEFFECTFV, alEffectfv) \
    X(LPALGENFILTERS, alGenFilters) X(LPALFILTERI, alFilteri) X(LPALFILTERF, alFilterf) \
    X(LPALGENAUXILIARYEFFECTSLOTS, alGenAuxiliaryEffectSlots) X(LPALAUXILIARYEFFECTSLOTI, alAuxiliaryEffectSloti)
#define X(t, n) static t p_##n;
AL_FUNCS(X)
#undef X
static ALCboolean (ALC_APIENTRY *p_alcMakeContextCurrent)(ALCcontext *);
static ALCdevice *(ALC_APIENTRY *p_alcGetContextsDevice)(ALCcontext *);
static ALCboolean (ALC_APIENTRY *p_alcIsExtensionPresent)(ALCdevice *, const ALCchar *);
static void (AL_APIENTRY *p_alGenSources)(ALsizei, ALuint *);
static ALenum (AL_APIENTRY *p_alGetError)(void);
static const ALchar *(AL_APIENTRY *p_alGetString)(ALenum);
static void *(AL_APIENTRY *p_alGetProcAddress)(const ALchar *);
static void (AL_APIENTRY *p_alSourcei)(ALuint, ALenum, ALint);
static void (AL_APIENTRY *p_alSourcef)(ALuint, ALenum, ALfloat);
static void (AL_APIENTRY *p_alSource3i)(ALuint, ALenum, ALint, ALint, ALint);

typedef unsigned char (*fn_setenv)(void *mixer, void *resref);
typedef unsigned char (*fn_createbuf)(BYTE *sound);
static fn_setenv o_setenv;
static fn_createbuf o_createbuf;

static void logf_(const char *fmt, ...)
{
    va_list a;
    if (!g_log) return;
    va_start(a, fmt); vfprintf(g_log, fmt, a); va_end(a);
    fputc('\n', g_log); fflush(g_log);
}

static float clampf(float v, float lo, float hi) { return v < lo ? lo : v > hi ? hi : v; }
static int clampi(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }

/* ---------- Einstellungen ---------- */

static int ini_int(const char *sec, const char *key, int def)
{
    return (int)GetPrivateProfileIntA(sec, key, def, g_ini);
}

static void load_ini(void)
{
    cfg.enabled  = ini_int("BGHall", "Enabled", 1);
    cfg.strength = clampi(ini_int("BGHall", "Strength", 100), 0, 300);
    cfg.decay    = clampi(ini_int("BGHall", "Decay", 100), 10, 500);
    cfg.distance = clampi(ini_int("BGHall", "Distance", 50), 0, 100);
    cfg.treble   = clampi(ini_int("BGHall", "Treble", 100), 0, 200);
    cfg.treble_from = clampi(ini_int("BGHall", "TrebleFrom", 3000), 1000, 20000);
    g_log_sounds = ini_int("BGHall", "LogSounds", 1);
    for (int c = 0; c < NCHAN; c++)
        cfg.send[c] = clampi(ini_int("Channels", CHANNEL[c], CHANNEL_DEF[c]), 0, 100) / 100.0f;
}

/* ---------- Tabellen ---------- */

/* Zerlegt eine 2DA in Felder. Zeile 0 = Spaltennamen. Gibt die Zahl der Zeilen zurueck, -1 = Datei fehlt. */
typedef void (*row_fn)(int row, char **f, int n);
static int read_2da(const char *path, row_fn fn)
{
    char line[1024], *f[32];
    int no = 0, rows = -1;
    FILE *h = fopen(path, "r");
    if (!h) return -1;
    while (fgets(line, sizeof line, h)) {
        int n = 0;
        for (char *t = strtok(line, " \t\r\n"); t && n < 32; t = strtok(NULL, " \t\r\n")) f[n++] = t;
        if (!n) continue;
        if (no++ < 2) continue;                 /* Signatur und Vorgabewert */
        fn(++rows, f, n);
    }
    fclose(h);
    return rows < 0 ? 0 : rows;
}

static void row_ref(int row, char **f, int n)
{
    if (!row || n < 2 || g_nref >= MAXROWS) return;
    snprintf(g_ref[g_nref].area, 32, "%s", f[0]);
    snprintf(g_ref[g_nref++].room, 32, "%s", f[1]);
}

static void row_room(int row, char **f, int n)
{
    static const char *const name[5] = { "ENVIRONMENT", "VOLUME", "DECAY", "DAMPING", "REVERB_LEVEL" };
    static int col[5];
    float v[5] = { 0 };
    if (!row) {
        for (int k = 0; k < 5; k++) {
            col[k] = -1;
            for (int i = 0; i < n; i++) if (!_stricmp(f[i], name[k])) col[k] = i + 1;
        }
        return;
    }
    if (g_nroom >= MAXROWS) return;
    for (int k = 0; k < 5; k++) if (col[k] > 0 && col[k] < n) v[k] = (float)atof(f[col[k]]);
    snprintf(g_room[g_nroom].name, 32, "%s", f[0]);
    g_room[g_nroom].env = clampi((int)v[0], 0, 26);
    g_room[g_nroom].volume = clampf(v[1], 0, 1);
    g_room[g_nroom].decay = v[2];
    g_room[g_nroom].damping = clampf(v[3], 0, 1);
    g_room[g_nroom++].level = clampf(v[4], 0, 1);
}

static void load_tables(void)
{
    g_nref = g_nroom = 0;
    int a = read_2da(g_file[1], row_ref), b = read_2da(g_file[2], row_room);
    if (a < 0) logf_("FEHLER: override/SNDRESRF.2DA fehlt.");
    if (b < 0) logf_("FEHLER: override/SNDENVRN.2DA fehlt.");
    logf_("Tabellen: %d Zuordnungen, %d Raeume", g_nref, g_nroom);
}

static int find_ref(const char *key)
{
    for (int i = 0; i < g_nref; i++) if (!_stricmp(g_ref[i].area, key)) return i;
    return -1;
}

/* ---------- Hall ---------- */

static void apply_reverb(void)
{
    int ref, room = -1;
    const char *area = g_area[0] ? g_area : "?";
    if (!g_slot || g_type < 0) return;
    ref = find_ref(g_area);
    if (ref < 0) ref = find_ref(TYPE[g_type]);
    if (ref >= 0) {
        for (int i = 0; i < g_nroom; i++) if (!_stricmp(g_room[i].name, g_ref[ref].room)) room = i;
        if (room < 0) logf_("FEHLER: Raum %s steht nicht in SNDENVRN.2DA.", g_ref[ref].room);
    }
    p_alGetError();
    /* DECAY 0 heisst: kein Hall */
    if (!cfg.enabled || room < 0 || g_room[room].decay <= 0 || g_room[room].volume * g_room[room].level * cfg.strength <= 0) {
        p_alAuxiliaryEffectSloti(g_slot, AL_EFFECTSLOT_EFFECT, AL_EFFECT_NULL);
        logf_("Area %s, Typ %s, Eintrag %s: %s, kein Hall", area, TYPE[g_type], ref < 0 ? "-" : g_ref[ref].area, room < 0 ? "-" : g_room[room].name);
        return;
    }
    /* Die Nummern in SNDENVRN.2DA sind gegenueber EAX um 1 verschoben, 0 und 1 sind beide Generic. */
    int pi = g_room[room].env ? g_room[room].env - 1 : 0;
    const EFXEAXREVERBPROPERTIES *p = &PRESET[pi].p;
    float gain = clampf(g_room[room].volume * g_room[room].level * cfg.strength / 100.0f, 0.0f, 1.0f);
    float decay = clampf(g_room[room].decay * cfg.decay / 100.0f, 0.1f, 20.0f);
    /* DAMPING wie bei EAX: 1 = hell, 0 = dumpf. Bestimmt Lautstaerke und Nachhallzeit der Hoehen. */
    float d = g_room[room].damping, gainhf = clampf(d * d * cfg.treble / 100.0f, 0.0f, 1.0f);
    float hfratio = clampf(0.04f + 0.7f * d, 0.1f, 2.0f);
    if (g_eax) {
#define F(k, v) p_alEffectf(g_effect, AL_EAXREVERB_##k, v)
        F(DENSITY, p->flDensity); F(DIFFUSION, p->flDiffusion); F(GAIN, gain); F(GAINHF, gainhf); F(GAINLF, p->flGainLF);
        F(DECAY_TIME, decay); F(DECAY_HFRATIO, hfratio); F(DECAY_LFRATIO, p->flDecayLFRatio);
        F(REFLECTIONS_GAIN, p->flReflectionsGain); F(REFLECTIONS_DELAY, p->flReflectionsDelay);
        p_alEffectfv(g_effect, AL_EAXREVERB_REFLECTIONS_PAN, p->flReflectionsPan);
        F(LATE_REVERB_GAIN, p->flLateReverbGain); F(LATE_REVERB_DELAY, p->flLateReverbDelay);
        p_alEffectfv(g_effect, AL_EAXREVERB_LATE_REVERB_PAN, p->flLateReverbPan);
        F(ECHO_TIME, p->flEchoTime); F(ECHO_DEPTH, p->flEchoDepth);
        F(MODULATION_TIME, p->flModulationTime); F(MODULATION_DEPTH, p->flModulationDepth);
        F(AIR_ABSORPTION_GAINHF, p->flAirAbsorptionGainHF); F(HFREFERENCE, (float)cfg.treble_from); F(LFREFERENCE, p->flLFReference);
        F(ROOM_ROLLOFF_FACTOR, p->flRoomRolloffFactor);
        p_alEffecti(g_effect, AL_EAXREVERB_DECAY_HFLIMIT, p->iDecayHFLimit);
#undef F
    } else {
#define F(k, v) p_alEffectf(g_effect, AL_REVERB_##k, v)
        F(DENSITY, p->flDensity); F(DIFFUSION, p->flDiffusion); F(GAIN, gain); F(GAINHF, gainhf);
        F(DECAY_TIME, decay); F(DECAY_HFRATIO, hfratio);
        F(REFLECTIONS_GAIN, p->flReflectionsGain); F(REFLECTIONS_DELAY, p->flReflectionsDelay);
        F(LATE_REVERB_GAIN, p->flLateReverbGain); F(LATE_REVERB_DELAY, p->flLateReverbDelay);
        F(AIR_ABSORPTION_GAINHF, p->flAirAbsorptionGainHF); F(ROOM_ROLLOFF_FACTOR, p->flRoomRolloffFactor);
        p_alEffecti(g_effect, AL_REVERB_DECAY_HFLIMIT, p->iDecayHFLimit);
#undef F
    }
    p_alAuxiliaryEffectSloti(g_slot, AL_EFFECTSLOT_EFFECT, (ALint)g_effect);
    ALenum e = p_alGetError();
    logf_("Area %s, Typ %s, Eintrag %s: %s (%s), Nachhall %.2f s, Staerke %.0f %%, Hoehen %.0f %%%s", area, TYPE[g_type], g_ref[ref].area,
          g_room[room].name, PRESET[pi].name, decay, gain * 100, gainhf * 100, e ? "  [OpenAL-Fehler]" : "");
}

/* INI und Tabellen neu lesen, wenn sie gespeichert wurden: Aenderungen wirken im laufenden Spiel. */
static int files_changed(void)
{
    int c = 0;
    for (int i = 0; i < 3; i++) {
        WIN32_FILE_ATTRIBUTE_DATA d;
        if (!GetFileAttributesExA(g_file[i], GetFileExInfoStandard, &d) || !CompareFileTime(&d.ftLastWriteTime, &g_time[i])) continue;
        g_time[i] = d.ftLastWriteTime;
        c = 1;
    }
    return c;
}

static void check_ini(void)
{
    DWORD now = GetTickCount();
    if (now - g_ini_check < 500) return;
    g_ini_check = now;
    if (!files_changed()) return;
    logf_("Einstellungen neu gelesen");
    load_ini();
    load_tables();
    apply_reverb();
}

static void init_efx(ALCcontext *ctx)
{
    ALCdevice *dev = p_alcGetContextsDevice(ctx);
    g_slot = 0;
    logf_("OpenAL: %s", p_alGetString(AL_VERSION));
    if (!p_alcIsExtensionPresent(dev, "ALC_EXT_EFX")) { logf_("FEHLER: Dieses OpenAL kennt keine Effekte (EFX)."); return; }
#define X(t, n) if (!(p_##n = (t)p_alGetProcAddress(#n))) { logf_("FEHLER: %s fehlt", #n); return; }
    AL_FUNCS(X)
#undef X
    p_alGetError();
    p_alGenAuxiliaryEffectSlots(1, &g_slot);
    p_alGenEffects(1, &g_effect);
    p_alGenFilters(1, &g_filter);
    p_alFilteri(g_filter, AL_FILTER_TYPE, AL_FILTER_LOWPASS);
    p_alFilterf(g_filter, AL_LOWPASS_GAINHF, 1.0f);
    if (p_alGetError()) { g_slot = 0; logf_("FEHLER: Hall-Effekt liess sich nicht anlegen."); return; }
    p_alEffecti(g_effect, AL_EFFECT_TYPE, AL_EFFECT_EAXREVERB);
    g_eax = !p_alGetError();
    if (!g_eax) p_alEffecti(g_effect, AL_EFFECT_TYPE, AL_EFFECT_REVERB);
    apply_reverb();
}

/* ---------- Eingriffe ---------- */

/* area kommt aus RDI des Aufrufers (CGameArea). Resref +0x204, Area-Typ +0x40. */
static unsigned char hook_setenv(void *mixer, void *resref, const BYTE *area)
{
    char name[9] = { 0 };
    WORD t = *(const WORD *)(area + 0x40);
    memcpy(name, area + 0x204, 8);
    unsigned char r = o_setenv(mixer, resref);
    EnterCriticalSection(&g_lock);
    memcpy(g_area, name, 9);
    /* gleiche Reihenfolge wie im Spiel */
    g_type = t & 0x20 ? T_DUNGEON : t & 0x10 ? T_FOREST : t & 8 ? T_CITY : t & 1 ? T_OUTDOOR : T_INDOOR;
    check_ini();
    apply_reverb();
    LeaveCriticalSection(&g_lock);
    return r;
}

static unsigned char hook_createbuf(BYTE *snd)
{
    unsigned char r = o_createbuf(snd);
    if (!r || !g_slot) return r;
    EnterCriticalSection(&g_lock);
    check_ini();
    ALuint src = *(ALuint *)(snd + 0x68);
    int ch = *(int *)(snd + 0x50);
    float send = ch >= 0 && ch < NCHAN ? cfg.send[ch] : 0.0f;
    if (src && send > 0) {
        p_alFilterf(g_filter, AL_LOWPASS_GAIN, send);
        /* Koordinaten sind Pixel, nicht Meter: automatische Daempfung nach Entfernung waere viel zu stark */
        p_alSourcei(src, AL_AUXILIARY_SEND_FILTER_GAIN_AUTO, AL_FALSE);
        p_alSourcei(src, AL_AUXILIARY_SEND_FILTER_GAINHF_AUTO, AL_FALSE);
        p_alSourcef(src, AL_ROOM_ROLLOFF_FACTOR, cfg.distance / 100.0f);
        p_alSource3i(src, AL_AUXILIARY_SEND_FILTER, (ALint)g_slot, 0, (ALint)g_filter);
    }
    if (g_log_sounds && g_sounds < 1000) {
        char name[9] = { 0 };
        memcpy(name, snd + 0x10, 8);
        logf_("  Sound %-8s Kanal %2d %-8s Anteil %3d %%", name, ch, ch >= 0 && ch < NCHAN ? CHANNEL[ch] : "?", (int)(send * 100 + 0.5f));
        if (++g_sounds == 1000) logf_("  (weitere Sounds werden nicht mehr protokolliert)");
    }
    p_alGetError();
    LeaveCriticalSection(&g_lock);
    return r;
}

/* ---------- Stellen in der EXE finden ---------- */

static BYTE *find_pattern(BYTE *text, size_t size, const char *pat, int *hits)
{
    static short b[1024];
    int n = 0;
    BYTE *found = NULL;
    for (; *pat && n < 1024; pat++) {
        if (*pat == ' ') continue;
        if (*pat == '?') b[n++] = -1;
        else { char h[3] = { pat[0], pat[1], 0 }; b[n++] = (short)strtol(h, NULL, 16); }
        pat++;
    }
    *hits = 0;
    for (size_t i = 0; i + n <= size; i++) {
        int k = 0;
        while (k < n && (b[k] < 0 || text[i + k] == b[k])) k++;
        if (k == n) { found = text + i; ++*hits; }
    }
    return found;
}

static int find_calls(BYTE *text, size_t size, BYTE *target, BYTE **out, int max)
{
    int n = 0;
    for (size_t i = 0; i + 5 <= size; i++)
        if (text[i] == 0xE8 && text + i + 5 + *(int *)(text + i + 1) == target) { if (n < max) out[n] = text + i; n++; }
    return n;
}

static BYTE *alloc_near(BYTE *at)
{
    SYSTEM_INFO si;
    GetSystemInfo(&si);
    ULONG_PTR g = si.dwAllocationGranularity, base = (ULONG_PTR)at & ~(g - 1);
    for (ULONG_PTR d = g; d < 0x70000000; d += g) {
        BYTE *p = VirtualAlloc((void *)(base + d), 4096, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
        if (!p && base > d + 0x10000) p = VirtualAlloc((void *)(base - d), 4096, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
        if (p) return p;
    }
    return NULL;
}

static int patch_call(BYTE *at, BYTE *to)
{
    DWORD old;
    INT64 rel = to - (at + 5);
    if (rel != (int)rel || !VirtualProtect(at, 5, PAGE_EXECUTE_READWRITE, &old)) return 0;
    *(int *)(at + 1) = (int)rel;
    VirtualProtect(at, 5, old, &old);
    FlushInstructionCache(GetCurrentProcess(), at, 5);
    return 1;
}

static int install_hooks(BYTE *mod)
{
    IMAGE_NT_HEADERS64 *nt = (void *)(mod + ((IMAGE_DOS_HEADER *)mod)->e_lfanew);
    IMAGE_SECTION_HEADER *s = IMAGE_FIRST_SECTION(nt);
    BYTE *text = NULL, *fe, *fb, *ce[4], *cb[4], *stub;
    size_t size = 0;
    int he, hb, ne, nb;
    DWORD old;
    for (int i = 0; i < nt->FileHeader.NumberOfSections; i++)
        if (!memcmp(s[i].Name, ".text\0\0", 8)) { text = mod + s[i].VirtualAddress; size = s[i].Misc.VirtualSize; }
    if (!text) { logf_("FEHLER: Kein Codebereich gefunden."); return 0; }
    fe = find_pattern(text, size, PAT_SETENV, &he);
    fb = find_pattern(text, size, PAT_CREATEBUF, &hb);
    logf_("SetEnvironment: %d Treffer, CreateBuffer: %d Treffer", he, hb);
    if (he != 1 || hb != 1) return 0;
    ne = find_calls(text, size, fe, ce, 4);
    nb = find_calls(text, size, fb, cb, 4);
    logf_("Aufrufe: SetEnvironment %d, CreateBuffer %d", ne, nb);
    if (ne < 1 || ne > 4 || nb < 1 || nb > 4) return 0;
    /* Nach dem Aufruf muss test al,al / jne / movzx eax,word [rdi+40h] stehen, sonst ist RDI nicht die Area. */
    for (int i = 0; i < ne; i++) {
        static const BYTE want[] = { 0x0F, 0xB7, 0x47, 0x40 };
        if (ce[i][5] != 0x84 || ce[i][6] != 0xC0 || ce[i][7] != 0x75 || memcmp(ce[i] + 9, want, 4)) {
            logf_("FEHLER: Aufruf %d von SetEnvironment sieht anders aus als erwartet.", i + 1);
            return 0;
        }
    }
    if (!(stub = alloc_near(mod))) { logf_("FEHLER: Kein Speicher in der Naehe der EXE."); return 0; }
    /* mov r8, rdi / jmp [rip] hook_setenv */
    static const BYTE s1[] = { 0x49, 0x89, 0xF8, 0xFF, 0x25, 0, 0, 0, 0 };
    static const BYTE s2[] = { 0xFF, 0x25, 0, 0, 0, 0 };
    void *a1 = (void *)hook_setenv, *a2 = (void *)hook_createbuf;
    memcpy(stub, s1, sizeof s1); memcpy(stub + sizeof s1, &a1, 8);
    memcpy(stub + 32, s2, sizeof s2); memcpy(stub + 32 + sizeof s2, &a2, 8);
    VirtualProtect(stub, 4096, PAGE_EXECUTE_READ, &old);
    FlushInstructionCache(GetCurrentProcess(), stub, 64);
    o_setenv = (fn_setenv)fe;
    o_createbuf = (fn_createbuf)fb;
    for (int i = 0; i < ne; i++) if (!patch_call(ce[i], stub)) { logf_("FEHLER: Eingriff bei SetEnvironment nicht moeglich."); return 0; }
    for (int i = 0; i < nb; i++) if (!patch_call(cb[i], stub + 32)) { logf_("FEHLER: Eingriff bei CreateBuffer nicht moeglich."); return 0; }
    logf_("Beide Stellen gefunden und verbunden.");
    return 1;
}

/* ---------- Start ---------- */

static int load_soft(void)
{
    if (g_soft) return 1;
    if (!(g_soft = LoadLibraryA("soft_oal.dll"))) return 0;
#define G(n) p_##n = (void *)GetProcAddress(g_soft, #n)
    G(alcMakeContextCurrent); G(alcGetContextsDevice); G(alcIsExtensionPresent); G(alGetError); G(alGetString);
    G(alGetProcAddress); G(alSourcei); G(alSourcef); G(alSource3i); G(alGenSources);
#undef G
    return 1;
}

/* Bei Kopfhoerern (HRTF) stellt OpenAL Soft Stereo als zwei virtuelle Lautsprecher dar und mischt links und rechts.
 * Damit Musik klingt wie frueher, gehen Stereo-Kanaele direkt an die Lautsprecher. Mono bleibt unberuehrt. */
AL_API void AL_APIENTRY alGenSources(ALsizei n, ALuint *src)
{
    if (!load_soft()) return;
    p_alGenSources(n, src);
    if (n <= 0 || !src || p_alGetError() != AL_NO_ERROR) return;
    if (!GetPrivateProfileIntA("BGHall", "DirectStereo", 1, g_ini)) return;
    for (ALsizei i = 0; i < n; i++) p_alSourcei(src[i], AL_DIRECT_CHANNELS_SOFT, AL_REMIX_UNMATCHED_SOFT);
    p_alGetError();
}

#ifndef HOST_MODULE
#define HOST_MODULE GetModuleHandleA(NULL)
#endif

ALC_API ALCboolean ALC_APIENTRY alcMakeContextCurrent(ALCcontext *ctx)
{
    ALCboolean r;
    if (!load_soft()) return ALC_FALSE;
    r = p_alcMakeContextCurrent(ctx);
    if (!r || !ctx || ctx == g_ctx) return r;
    EnterCriticalSection(&g_lock);
    if (!g_log) {
        char path[MAX_PATH + 16], exe[MAX_PATH] = "";
        snprintf(path, sizeof path, "%sbghall.log", g_dir);
        g_log = fopen(path, "w");
        GetModuleFileNameA(NULL, exe, MAX_PATH);
        logf_("%s, %s", VERSION_TEXT, exe);
        files_changed();
        if (GetFileAttributesA(g_ini) == INVALID_FILE_ATTRIBUTES) logf_("bghall.ini fehlt, es gelten die Vorgaben.");
        load_ini();
        load_tables();
    }
    g_ctx = ctx;
    if (!g_hooked) g_hooked = install_hooks((BYTE *)HOST_MODULE) ? 1 : -1;
    if (g_hooked > 0) init_efx(ctx);
    else logf_("Hall ist aus, das Spiel laeuft normal weiter.");
    LeaveCriticalSection(&g_lock);
    return r;
}

BOOL WINAPI DllMain(HINSTANCE h, DWORD why, LPVOID res)
{
    (void)res;
    if (why == DLL_PROCESS_ATTACH) {
        char *p;
        g_self = h;
        InitializeCriticalSection(&g_lock);
        GetModuleFileNameA(h, g_dir, MAX_PATH);
        if ((p = strrchr(g_dir, '\\'))) p[1] = 0;
        snprintf(g_file[0], sizeof g_file[0], "%sbghall.ini", g_dir);
        snprintf(g_file[1], sizeof g_file[1], "%soverride\\sndresrf.2da", g_dir);
        snprintf(g_file[2], sizeof g_file[2], "%soverride\\sndenvrn.2da", g_dir);
        DisableThreadLibraryCalls(h);
    }
    return TRUE;
}
