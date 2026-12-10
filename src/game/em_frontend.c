/* Host services for em_startup. Original control flow lives in em_startup.c;
 * this file adapts disc exports, native movie playback, and native storage.
 * It deliberately keeps startup assets out of the gameplay fixture loader.
 */
#include "game/em_memcard.h"
#include "game/em_frontend.h"
#include "game/em_message_live.h"
#include "game/em_camera_live.h"
#include "game/em_random.h"
#include "game/em_start_at.h"
#include "game/em_area01_terminal_status.h"
#include "game/em_area11_interaction_host.h"
#include "game/em_options_live.h"
#include "game/em_stream_live.h"
#include "game/em_startup.h"
#include "game/em_startup_audio.h"
#include "game/em_frame.h"
#include "game/em_level_smoke_test.h"
#include "game/em_game.h"
#include "game/em_hud.h"
#include "game/em_task.h"
#include "game/em_scene_bindings.h"
#include "game/em_sfx.h"
#include "game/em_bgm.h"
#include "game/em_movie_field.h"
#include "game/em_gs_texture.h"
#include "game/em_module_loader.h"
#include "game/em_status_background.h"
#include "game/em_status_pages_live.h"
#include "game/em_status_runtime.h"
#include "game/em_render_context_live.h"
#include "game/em_status_gs_page.h"
#include "game/em_title_gs.h"
#include "game/em_pad_actuator.h"
#include "game/em_player.h"
#include "game/em_game_internal.h"
#include "em_input.h"
#include "em_movie.h"

#include <errno.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

enum { SCREEN_W = 512, SCREEN_H = 448, SCREEN_BYTES = SCREEN_W * SCREEN_H * 4 };
static struct {
    EmStartup flow;
    unsigned char *screens[6];
    int texture_screen, previous_screen, failed;
    EmMovie *movie;
    uint32_t movie_serial;
    int movie_skip, new_game_movie; /* new_game_movie: a game-task movie (D_00821058 = 1) */
    int movie_selector; /* D_00275C78 as the game stored it (001AD360 step 1, op0F); -1 = none */
    int playing_selector; /* the selector of the movie open (f.movie) */
    int installed;      /* em_frontend_install ran (the movie pump is registered) */
    int new_game_switch; /* EM_NEW_GAME=1: START held in the first game-task movie (cleared when it ends) */
    int reinstalled;     /* the title flow again after a death (001ADF00's 001AB790(001AC070)) */
    int interactive;     /* the last tick's view: the menu takes input */
    int title_audio;     /* the title's sounds are loaded (the boot resources) */
    int switch_boot;     /* EM_NEW_GAME=1 booted without the title */
    unsigned cursor;
    uint32_t attract_serial;
    int attract_demo;      /* D_00275BD4 of the running demo (the event's id) */
    int attract_exit;      /* state 3 left this tick: its 001FBC50 / 001D2880 */
    int attract_exit_seen; /* EM_STARTUP_TEST=attract: a demo has ended */
    int attract_ended;     /* EM_STARTUP_TEST=attract: demos ended so far */
    unsigned movie_frames;
    uint64_t movie_picture;
    double movie_pts;
    unsigned movie_width, movie_height;
    int have_movie_frame;
    int movie_field_now;        /* this step's vblank: its GS field (movie_vblank) */
    uint8_t *movie_pixels;      /* the shown picture, RGBA8 (the decoder's buffer is borrowed) */
    size_t movie_pixels_bytes;
    uint8_t movie_half[512 * 224 * 4]; /* the field the display shows (draw_movie) */
    EmMovieField movie_field;   /* 00203350 on the field clock (em_movie_field.h) */
    uint32_t movie_steps;       /* the movie iteration's steps, the arming one included */
    /* The movie's sound feed (em_stream_live.h "The movie sound's feed"): */
    uint8_t movie_header;       /* the sound stream's 0x28-byte header given to 00203E60 */
    uint8_t movie_pcm_end;      /* the PCM's last whole 256-frame block given */
    uint64_t movie_sound;       /* PCM frames given to the EE ring */
    uint64_t movie_sent;        /* bytes 00207290 sent to the IOP buffer */
    uint32_t movie_sound_first; /* the key-on's step (em_frame_vblanks), or UINT32_MAX */
    uint8_t movie_setup_sent;   /* 00206210 (002034C0's set-up) queued */
    uint8_t movie_keyon_sent;   /* 00206520 (the gate's key-on) queued */
    unsigned menu_ticks;
    unsigned menu_wait;  /* EM_STARTUP_MENU_WAIT (fixtures only) */
    unsigned load_dwell; /* EM_START_AT_DWELL (comparison only) */
    unsigned seen_screens;
    unsigned captured;
    uint32_t load_serial;  /* the title's load screen (001AC070 state 5) */
    int load_drawn;        /* this tick's 00225AC0 call left a draw stream */
    int card_drawn;        /* this tick's 0022A460 call drew a screen (00229C90 / 0022A020) */
    unsigned card_screens; /* the calls that drew one */
    int card_close;        /* the boot title's card binding closes after this tick's draw */
    uint32_t options_serial; /* the title's OPTIONS (001AC070 state 6) */
    uint32_t card_check_serial; /* the boot's card check (001AB9D0 state 3) */
    unsigned card_check_calls;
    int load_test;         /* EM_STARTUP_TEST=loadgame: the boot title's LOAD GAME */
    int start_at;          /* EM_START_AT=<name> (em_start_at.h): the same LOAD GAME on a start-point card */
    int reload;            /* EM_START_AT_RELOAD=<tick> (test aid): a death, the game over, LOAD GAME again */
    const char *capture_dir;
    const char *test;
    char error[512];
} f;

/* The EM_STARTUP_TEST fixtures that choose New Game on the title menu:
 * "newgame", "newgame-control" and "newgame-skip" (em_opening_control_test.c)
 * and "newgame-level" (the S13 level smoke, em_level_smoke_test.c). */
static int new_game_test(const char *test)
{
    return test && (strcmp(test, "newgame") == 0 || strcmp(test, "newgame-control") == 0 ||
           strcmp(test, "newgame-level") == 0 || strcmp(test, "newgame-skip") == 0);
}

/* The boot title's LOAD GAME is driven (the title load test, EM_START_AT)
 * and reported (block lines, the placement, control and the quit: the test,
 * and EM_START_AT under EM_START_AT_TEST=1). */
static int load_drive(void) { return f.load_test || f.start_at; }
static int load_report(void) { return f.load_test || (f.start_at && em_start_at_report()); }
static const char *load_prefix(void) { return f.load_test ? "startup test: loadgame" : "startup: EM_START_AT"; }
/* EM_STARTUP_TEST=cardscreen (tools/test_card_check_screens.py): the boot's
 * card check on cards taken out (EM_TEST_CARD_OUT=1: its no-card screen) or
 * an empty card with no room (EM_TEST_CARD_FREE_KIB: its cards-full screen):
 * the screen's 20th frame captured (EM_STARTUP_CAPTURE_DIR), Cross on its
 * 41st (the fork capture's press, on the first choice), the run ends when the
 * check returns 1. */
static int card_screen_test(void) { return f.test && strcmp(f.test, "cardscreen") == 0; }
#define CARD_SCREEN_SHOT 20u
#define CARD_SCREEN_CROSS 41u
/* EM_STARTUP_TEST=options: the boot title's OPTIONS (options_test_after_frame). */
static int options_test(void) { return f.test && strcmp(f.test, "options") == 0; }

static uint32_t le32(const unsigned char *p)
{
    return p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

static void load_test_block(const char *when);
static int attract_test(void);
static void load_pad_release(void);

static void fail(const char *message)
{
    if (f.failed) return;
    f.failed = 1;
    snprintf(f.error, sizeof f.error, "%s", message);
    fprintf(stderr, "startup: %s\n", f.error);
    em_frame_request_quit();
}

static int load_screen(unsigned index, const char *name)
{
    char path[256], error[320];
    snprintf(path, sizeof path, "assets/startup/%s.emui", name);
    FILE *in = fopen(path, "rb");
    unsigned char header[36];
    if (!in) {
        snprintf(error, sizeof error, "missing %s; run the decomp's tools/export_startup.py", path);
        fail(error);
        return 0;
    }
    int valid = fread(header, 1, sizeof header, in) == sizeof header &&
        !memcmp(header, "EMUI", 4) && le32(header + 4) == 1 &&
        le32(header + 8) == SCREEN_W && le32(header + 12) == SCREEN_H &&
        le32(header + 16) == 1;
    if (valid) {
        static const unsigned char sprite[16] =
            { 0,0, 0,0, 0,2, 192,1, 0,0, 0,0, 0,2, 192,1 };
        valid = !memcmp(header + 20, sprite, sizeof sprite);
    }
    unsigned char *pixels = valid ? malloc(SCREEN_BYTES) : NULL;
    valid = pixels && fread(pixels, 1, SCREEN_BYTES, in) == SCREEN_BYTES && fgetc(in) == EOF;
    fclose(in);
    if (!valid) {
        free(pixels);
        snprintf(error, sizeof error, "invalid composed screen %s", path);
        fail(error);
        return 0;
    }
    f.screens[index] = pixels;
    return 1;
}

static void capture(unsigned bit, const char *name)
{
    if (!f.capture_dir || (f.captured & bit)) return;
    char path[1024];
    snprintf(path, sizeof path, "%s/%s.bmp", f.capture_dir, name);
    em_gfx_request_capture(em_frame_gfx(), path);
    f.captured |= bit;
}

static void draw_texture(unsigned w, unsigned h)
{
    const float white[4] = {1, 1, 1, 1};
    EmGfx *gfx = em_frame_gfx();
    em_gfx_overlay_canvas(gfx, SCREEN_W, SCREEN_H);
    em_gfx_overlay_sprite(gfx, 0, 0, SCREEN_W, SCREEN_H, 0, 0, w, h, white);
    em_gfx_overlay_canvas(gfx, EM_GFX_OVERLAY_W, EM_GFX_OVERLAY_H);
}

/* A movie picture as the original's display shows it. The movie driver
 * (00203350 -> 00205050(buf, 0x200, 0xE0, ...)) shows 512 x 224 fields at
 * DISPFB width 512; the half of the 640 x 480 picture each field shows is
 * drawn by 00205240 (an asm body, not decoded). Measured on the PCSX2 fork's
 * capture of the New Game movie E900 (decomp build/youtube_video/native/
 * g01_title_newgame, vsyncs 516 to 9501, against the decoded pictures):
 * field h shows the picture's half h (lines 2j + h, 240 of them), columns
 * 64..575 one to one, and half lines 24..216 (picture lines 48..431)
 * stretched over its 224 rows with bilinear weights: row y samples half
 * line j = 24 + (y + 0.5 - (h == 0)) * 6/7 - 0.5, the field-0 half one row
 * lower than the field-1 half (best fit: j(0) 23.125 and 23.9375 in 1/16
 * steps, mean absolute difference 0.47..0.68 levels per channel against
 * the decoded picture, the decoders' rounding; the whole 640 x 480 fitted
 * to 512 x 448, what the port drew before 2026-12-05, gives 7.7..43). A
 * picture is shown first on its field-0 vblank, then on its field-1 one.
 * The movie's draw offset is 0, so both fields are shown on the whole line
 * (docs/GS_EXACT.md section 11): each field row over its two display lines.
 * A picture of another size is drawn whole. */
enum { MOVIE_PIC_W = 640, MOVIE_PIC_H = 480, MOVIE_COL0 = 64, MOVIE_HALF0 = 24, MOVIE_HALF_LINES = 192,
       MOVIE_FIELD_W = SCREEN_W, MOVIE_FIELD_H = SCREEN_H / 2 };

static void movie_field_half(const uint8_t *pic, int field)
{
    const unsigned h = (unsigned)(field & 1);
    for (unsigned y = 0; y < MOVIE_FIELD_H; ++y) {
        const double j = MOVIE_HALF0 + ((double)y + 0.5 - (h == 0 ? 1.0 : 0.0)) *
                         MOVIE_HALF_LINES / MOVIE_FIELD_H - 0.5;
        int j0 = (int)floor(j);
        const double t = j - j0;
        int l0 = 2 * j0 + (int)h, l1 = l0 + 2;
        if (l0 < 0) l0 = (int)h;
        if (l1 > MOVIE_PIC_H - 1) l1 = MOVIE_PIC_H - 2 + (int)h;
        if (l0 > MOVIE_PIC_H - 1) l0 = l1;
        const uint8_t *a = pic + ((size_t)l0 * MOVIE_PIC_W + MOVIE_COL0) * 4u;
        const uint8_t *b = pic + ((size_t)l1 * MOVIE_PIC_W + MOVIE_COL0) * 4u;
        uint8_t *o = f.movie_half + (size_t)y * MOVIE_FIELD_W * 4u;
        const float tf = (float)t;
        for (unsigned i = 0; i < MOVIE_FIELD_W * 4u; ++i)
            o[i] = (uint8_t)((float)a[i] + ((float)b[i] - (float)a[i]) * tf + 0.5f);
    }
}

static void draw_movie(unsigned w, unsigned h, int field)
{
    if (w != MOVIE_PIC_W || h != MOVIE_PIC_H) {
        if (!em_gfx_overlay_texture_set(em_frame_gfx(), EM_GFX_OVERLAY_TEX_UI, f.movie_pixels, w, h))
            fail("could not upload the decoded movie frame");
        draw_texture(w, h);
        return;
    }
    movie_field_half(f.movie_pixels, field);
    EmGfx *gfx = em_frame_gfx();
    if (!em_gfx_overlay_texture_set(gfx, EM_GFX_OVERLAY_TEX_UI, f.movie_half, MOVIE_FIELD_W, MOVIE_FIELD_H)) {
        fail("could not upload the movie's field");
        return;
    }
    const float white[4] = {1, 1, 1, 1};
    em_gfx_overlay_canvas(gfx, SCREEN_W, SCREEN_H);
    for (unsigned y = 0; y < MOVIE_FIELD_H; ++y) {
        const float v = (float)y + 0.5f;   /* the field row's texel centre, over its two display lines */
        em_gfx_overlay_sprite(gfx, 0, (float)(2u * y), SCREEN_W, 2, 0, v, MOVIE_FIELD_W, v, white);
    }
    em_gfx_overlay_canvas(gfx, EM_GFX_OVERLAY_W, EM_GFX_OVERLAY_H);
}

/* Keep the shown picture: the decoder's pixels are borrowed until its next
 * picture, and the picture is drawn on two vblanks (its two fields). */
static int keep_movie_picture(const EmMovieFrame *frame)
{
    const size_t bytes = (size_t)frame->width * frame->height * 4u;
    if (bytes != f.movie_pixels_bytes) {
        free(f.movie_pixels);
        f.movie_pixels = malloc(bytes);
        f.movie_pixels_bytes = f.movie_pixels ? bytes : 0;
        if (!f.movie_pixels) return 0;
    }
    memcpy(f.movie_pixels, frame->pixels, bytes);
    return 1;
}

/* The game's movie table: 00203350 -> 002034C0 opens D_00821010[D_00275C78]
 * ({lsn, size}, which the boot's 002032C0 fills by looking up each name of
 * the ELF's D_00264FB0 table on the disc). Selector 0 is \MOVIE\E900.PSS
 * (the intro, the title's attract movie and the New Game's 001AD360 step 1),
 * selector 1 \MOVIE\E001.PSS (the departure movie of Roger's script
 * 0x828A10, op0F; the exit capture's D_00821010[1] is E001.PSS's extent,
 * docs/FIRST_LEVEL_EXIT.md), selector 2 \MOVIE\E006S1.PSS (AREA00's switch
 * movie: the area script host's op 0x0F for the owner 00825920 at route_a00
 * a00_08; docs/LEVEL3_BINDING.md). The port decodes the remux of each file
 * (tools/export_movie.py), selectors 3 E007, 4 E008S4 and 5 E010 (below); the other three are not on the route
 * played so far and are not exported (a request for one fails).
 * Each movie's field-clock facts (em_movie_field.h; GS_EXACT.md 10.4): its
 * pictures (the fork's sends: 4,761 pairs in the New Game movie, 2,305 in
 * E001), the two held pictures (the stream's last coded picture and the
 * reference before it: P8 / P9 of E001's last GOP, B4 / P5 of E900's) and
 * the feed loop's end after the gate (fork New Game run d0: gate 289, end
 * 9907; E001 canon: 458 / 5189, d4: 457 / 5188; E006S1, decomp
 * build/fork_refs/probes_1020_e006s1/a00_08: 741 pairs, the last 2 sent
 * after the feed loop's end and a 127-vblank stall, gate 372, end 1976;
 * E008S4, selector 4, the AREA01 revisit's event movie (script 0x82AD10 at
 * a01r_01 rows 1069 -> 1070), decomp build/fork_refs/probes_1028_e008s4/
 * a01r_01: 315 pairs, the last 2 after the feed loop's end, a 129-vblank
 * stall, gate 1084, end 1839; the replay of the recorded beat equalled the
 * recording on all 1,077 rows; E007, selector 3, AREA00's exit movie (the
 * shaft door's script at a00_10 row 672), decomp build/fork_refs/
 * probes_1028_e007/a00_10: 691 pairs, the last 2 after the feed loop's
 * end, a 133-vblank stall, gate 686, end 1510; the replay equalled the
 * recording on all 1,095 rows; E010, selector 5 (D_00264FB0[5]), AREA02's
 * car movie (switch [31]'s script 0x826780 at a02_01 rows 489 -> 490): 826
 * pictures (the stream's), 2 held as in every measured movie, and the feed
 * end from the recording's vblank count across that iteration, 1800, which
 * the model gives with feed_end 1778 or 1779 (one model step count) after
 * the same entry as E007's (a00_10 rows 671 -> 672: 1532 recorded against
 * the model's 1520); not a fork probe). */
static const struct {
    const char *path;
    const char *name;
    EmMovieFieldConfig field;
} k_movies[] = {
    {"assets/startup/intro.mov", "E900.PSS", {4761, 2, 9618}},   /* 0: \MOVIE\E900.PSS */
    {"assets/movies/e001.mov", "E001.PSS", {2305, 2, 4731}},     /* 1: \MOVIE\E001.PSS */
    {"assets/movies/e006s1.mov", "E006S1.PSS", {741, 2, 1604}},  /* 2: \MOVIE\E006S1.PSS */
    {"assets/movies/e007.mov", "E007.PSS", {691, 2, 1510}},      /* 3: \MOVIE\E007.PSS */
    {"assets/movies/e008s4.mov", "E008S4.PSS", {315, 2, 755}},   /* 4: \MOVIE\E008S4.PSS */
    {"assets/movies/e010.mov", "E010.PSS", {826, 2, 1778}},      /* 5: \MOVIE\E010.PSS */
    /* 6: \MOVIE\E39S2.PSS (AREA19 sub 0's event, script 0x82B6E0 that 0x8250F0's sub-state
     * 0x825240 starts; the guided g11 vsync 3177): 240 pictures (tools/export_movie.py);
     * feed_end from the take's movie.tbl, one main-loop step of 641 vblanks (vsync 3177 ->
     * 3818), less the same 22 as E46S4's; derived, not a probe of its own. */
    {"assets/movies/e39s2.mov", "E39S2.PSS", {240, 2, 619}},
    /* 7: \MOVIE\E46S4.PSS (AREA15 sub 1's event, script 0x8277C0, a15b_01):
     * feed_end from the recording's one main-loop step of 747 vblanks, less
     * the 22 the fork's probes measured around E006S1's and E007's feed loop. */
    {"assets/movies/e46s4.mov", "E46S4.PSS", {300, 2, 725}},
    /* 8: \MOVIE\E64S5.PSS (AREA20's hovercraft, script 0x8270B0 started by [32]'s 0x823BE0;
     * the guided g75 row 1880): 689 pictures (tools/export_movie.py); feed_end from the take's
     * movie.tbl, one main-loop step of 1553 vblanks (vsync 1880 -> 3433), less the same 22 as
     * E46S4's; not a probe of its own. */
    {"assets/movies/e64s5.mov", "E64S5.PSS", {689, 2, 1531}},
};

static void begin_movie(uint32_t serial, int new_game, unsigned selector)
{
    em_startup_audio_stop();
    /* 00203350's sound prologue: 001FBC50 (every SFX track stopped, the
     * ambient cache and the delayed cues reset, both cores' effect return
     * 0x1999), then 001F9B20 (the streams stopped, the stream voices freed);
     * their commands leave with the next field's exchange, the movie's
     * first. Its 00113280(0) drive query has no host-speed effect. */
    if (em_scene_bindings_001FBC50() < 0 || em_stream_live_001F9B20() < 0) {
        fail("00203350: 001FBC50 / 001F9B20 (the movie's sound prologue)");
        return;
    }
    if (selector >= sizeof k_movies / sizeof k_movies[0] || !k_movies[selector].path) {
        fail("movie selector without an exported movie");
        return;
    }
    f.movie = em_movie_open(k_movies[selector].path);
    if (!f.movie) {
        char error[160];
        snprintf(error, sizeof error, "could not open %s (tools/export_movie.py, docs/STARTUP.md)",
                 k_movies[selector].path);
        fail(error);
        return;
    }
    EmMovieInfo info;
    if (em_movie_info(f.movie, &info) != 0) {
        fail(em_movie_error(f.movie));
        return;
    }
    if (info.pictures != k_movies[selector].field.pictures) {
        char error[200];
        snprintf(error, sizeof error, "%s has %u pictures, the original's %s %u (re-export it)",
                 k_movies[selector].path, info.pictures, k_movies[selector].name,
                 k_movies[selector].field.pictures);
        fail(error);
        return;
    }
    if (em_movie_field_begin(&f.movie_field, &k_movies[selector].field) != 0) {
        fail("the movie's field clock refused its configuration");
        return;
    }
    f.movie_serial = serial;
    f.movie_skip = 0;
    f.new_game_movie = new_game;
    f.movie_frames = 0;
    f.movie_picture = 0;
    f.movie_pts = 0;
    f.have_movie_frame = 0;
    f.movie_steps = 0;
    f.movie_header = 0;
    f.movie_pcm_end = 0;
    f.movie_sound = 0;
    f.movie_sent = 0;
    f.movie_sound_first = UINT32_MAX;
    f.movie_setup_sent = 0;
    f.movie_keyon_sent = 0;
    f.texture_screen = -1;
    em_frame_set_movie_active(1);
    f.playing_selector = (int)selector;
    printf("startup: movie %u (%s)%s, D_00810E80 %u, the first wait's field %u\n", selector,
           k_movies[selector].name, new_game ? " for the game task" : "", (unsigned)em_frame_parity(),
           (unsigned)*em_frame_d810E88());
}

/* em_frame's movie vblank hook: 00206030 and the waits on this vblank. */
static void movie_vblank(void *unused, int field, uint64_t vblank)
{
    (void)unused;
    (void)vblank;
    if (!f.movie || f.failed) return;
    f.movie_field_now = field;
    em_movie_field_vblank(&f.movie_field, field);
}

/* One pass of 002036E0's feed loop for the sound: the demultiplexer's audio
 * callback 00203E60 for each packet that fits the EE ring, then 00207290
 * (002065D0) to the IOP buffer. Stand-in: the demultiplexer itself. The
 * port reads the movie's PCM from its decoded track instead of the stream's
 * packets: the header first (its 0x28 bytes are not kept), then one packet
 * per 256 frames in the stream's own layout (512 bytes of left samples,
 * then 512 of right), as many as the ring takes now. The original's packets
 * arrive as the disc is read; at host speed the ring is kept full, which
 * the E900 capture's input shows the original never runs short of
 * (docs/IOP_STREAM.md "The PCM input path"). */
static void movie_feed(void)
{
    uint32_t room = 0, taken = 0;
    if (!f.movie_header) {
        if (em_stream_live_movie_packet(NULL, 0x28, &taken) < 0) {
            fail("00203E60: the movie sound's header");
            return;
        }
        f.movie_header = taken == 0x28;
    }
    while (f.movie_header && !f.movie_pcm_end) {
        if (em_stream_live_movie_room(&room) < 0) {
            fail("00203E60: the movie ring (002063B0)");
            return;
        }
        if (room < 0x400) break;
        int16_t pcm[2 * 256];
        uint8_t packet[0x400];
        const long got = em_movie_read_audio(f.movie, pcm, 256);
        if (got < 0) {
            fail(em_movie_error(f.movie));
            return;
        }
        if (got < 256) {    /* the PCM's end: a part block is not given */
            f.movie_pcm_end = 1;
            break;
        }
        for (int k = 0; k < 256; ++k) {
            const uint16_t l = (uint16_t)pcm[2 * k], r = (uint16_t)pcm[2 * k + 1];
            packet[2 * k] = (uint8_t)l;
            packet[2 * k + 1] = (uint8_t)(l >> 8);
            packet[0x200 + 2 * k] = (uint8_t)r;
            packet[0x200 + 2 * k + 1] = (uint8_t)(r >> 8);
        }
        if (em_stream_live_movie_packet(packet, sizeof packet, &taken) < 0 || taken != sizeof packet) {
            fail("00203E60: a movie sound packet the ring's room did not take");
            return;
        }
        f.movie_sound += 256;
    }
    int32_t sent = 0;
    if (em_stream_live_00207290(&sent) < 0) {
        fail("002036E0: 00207290 (the movie sound's feed to the IOP)");
        return;
    }
    f.movie_sent += (uint64_t)sent;
}

static int movie_pump(void *unused)
{
    (void)unused;
    if (!f.movie) return 0;
    if (em_startup_audio_tick() != 0) fail("startup audio event queue overflow");
    ++f.movie_steps;
    EmMovieField *mf = &f.movie_field;
    /* The movie player's own sound commands, queued in the period after the
     * vblank whose wait returned (this step's: the movie vblank hook ran
     * before the step's exchange), so they leave with the next field's
     * exchange: 002034C0's 00206210 once the second opening wait has
     * returned, 00206520 once 002061B0(1) opened the gate. */
    if (!f.failed && !f.movie_setup_sent && mf->phase != EM_MOVIE_FIELD_WAIT_SYNC2) {
        f.movie_setup_sent = 1;
        if (em_stream_live_00206210() < 0) fail("00203350: 002034C0's 00206210 (the movie's sound set-up)");
    }
    if (!f.failed && !f.movie_keyon_sent && mf->gate) {
        /* The gate opens only after 00203990 (00206500: the IOP buffer's
         * first fill done), which the feed met at host speed. */
        int ready = 0;
        f.movie_keyon_sent = 1;
        f.movie_sound_first = (uint32_t)em_frame_vblanks();
        if (em_stream_live_00203990(&ready) < 0 || !ready)
            fail("002036E0: the gate opened before 00203990 (the IOP buffer's first fill)");
        else if (em_stream_live_00206520() < 0)
            fail("00203350: 002036E0's 00206520 (the movie's sound key-on)");
    }
    /* The feed loop's passes in this period (each pass is idempotent until
     * the next exchange's status: a second pass finds nothing to send). */
    if (!f.failed && mf->phase == EM_MOVIE_FIELD_PLAY && mf->feeding) movie_feed();
    const int was_feeding = mf->feeding, was_ended = mf->ended;
    /* The decoder thread's part of this vblank's period. */
    em_movie_field_decode(mf);
    /* The picture the display shows: each one in display order, decoded
     * when its field-0 half is sent. */
    while (!f.failed && mf->shown >= 0 && (!f.have_movie_frame || f.movie_picture < (uint64_t)mf->shown)) {
        EmMovieFrame frame;
        const int r = em_movie_next_picture(f.movie, &frame);
        if (r < 0) {
            fail(em_movie_error(f.movie));
        } else if (r == 0 || frame.picture_index != (f.have_movie_frame ? f.movie_picture + 1 : 0)) {
            fail("the movie's pictures ran out or came out of order");
        } else if (frame.stride != frame.width * 4 || !keep_movie_picture(&frame)) {
            fail("could not keep the decoded movie frame");
        } else {
            f.movie_width = frame.width;
            f.movie_height = frame.height;
            f.have_movie_frame = 1;
            f.movie_pts = frame.pts_seconds;
            f.movie_picture = frame.picture_index;
            ++f.movie_frames;
        }
    }
    if (f.have_movie_frame && !f.failed) {
        draw_movie(f.movie_width, f.movie_height, f.movie_field_now);
        if (f.movie_pts >= 2.0 && f.playing_selector == 0) capture(8, "intro");
    }
    uint16_t held = em_frame_input()->held;
    /* EM_START_AT presses START on the boot's title movie only: a game
     * task's movie in the loaded game (the AREA01 revisit's E008S4) is the
     * player's to watch or skip. */
    if (!f.reinstalled && ((f.start_at && !f.new_game_movie) ||
                           (f.test && (strcmp(f.test, "skip") == 0 || new_game_test(f.test) || f.load_test ||
                                       attract_test() || options_test()))) &&
        f.movie_pts >= 2.0)
        held |= EM_PAD_START;
    /* EM_NEW_GAME=1: START is held from the movie's first picture, so the
     * original skip test below takes it at the first picture it accepts. */
    if (f.new_game_switch && f.new_game_movie)
        held |= EM_PAD_START;
    /* 002036E0's skip: the decoder's picture count D_002DF740 +8 >= 11
     * while the feed loop runs (em_movie_field_skip_ready). */
    const int skip_ready = em_movie_field_skip_ready(mf);
    if (f.new_game_movie) {
        /* 002036E0 skips on held & (spad 0x70003B90 ? 0x800 : 0x8F0). The
         * game task 001ACEC0 writes 0x70003B90 = 2 on every tick before
         * 001AD360 requests this movie, so only START skips; the 0x8F0 arm
         * is unreachable from the game task and is refused. The departure
         * movie (selector 1, op0F of 0x828A10) is requested from the same
         * task's world frame: 0x70003B90 is 2 there too (the exit capture's
         * movie frame, decomp build/c10/exit/exit_01_movie_arrival row 6). */
        if (em_scene_state()->spad3B90 == 0) fail("game-task movie with spad 3B90 == 0");
        if (skip_ready && (held & EM_PAD_START)) f.movie_skip = 1;
    } else {
        /* The title's movie: 0x70003B90 is 0 (001AC070 clears it every
         * tick), the 0x8F0 buttons (em_startup_movie_input). */
        em_startup_movie_input(&f.flow, held, skip_ready);
    }
    const int playing = !f.failed && em_movie_field_main(mf, f.movie_skip);
    /* 002036E0 after its feed loop: 00119978(0 / 1, 0, 0), both cores'
     * masters zero (the tail's mute); at the play loop's end 00206200, then
     * 00206320 (the movie sound's stop). */
    if (!f.failed && was_feeding && !mf->feeding && em_stream_live_002036E0_tail_mute() < 0)
        fail("00203350: 002036E0's 00119978 (the movie's tail mute)");
    if (!f.failed && !was_ended && mf->ended && em_stream_live_00206320() < 0)
        fail("00203350: 002036E0's 00206320 (the movie's sound stop)");
    if (playing) return 1;
    /* The sound's line: the key-on's step (em_frame_vblanks), the PCM given
     * to the EE ring and the bytes sent to the IOP buffer (the replay's
     * offline audio, tools/test_replay_movie_audio.py). */
    printf("startup: movie %s, %u displayed frames, last PTS %.3f; %u steps (gate at vblank %u, the play "
           "loop's end at %u, P field %d), %u no-picture vblanks, %u sounding fields (%llu PCM frames fed)\n",
           f.failed ? "failed" : f.movie_skip ? "skipped" : "completed", f.movie_frames, f.movie_pts,
           f.movie_steps, mf->gate_vblank, mf->end_vblank, (int)*em_frame_d810E88(), mf->no_picture,
           mf->sound_fields, (unsigned long long)f.movie_sound);
    printf("startup: movie sound: key-on at step %lld, %llu PCM frames to the EE ring, %llu bytes to the IOP "
           "buffer%s\n", f.movie_sound_first == UINT32_MAX ? -1LL : (long long)f.movie_sound_first,
           (unsigned long long)f.movie_sound, (unsigned long long)f.movie_sent,
           f.movie_pcm_end ? " (the PCM's end reached)" : "");
    em_movie_close(f.movie);
    f.movie = NULL;
    f.texture_screen = -1;
    /* 00203350's epilogue after its two closing vblank waits: 001F9BF0 (the
     * stream voices freed, both cores' master volume and effect mode, the
     * lanes' initial state 001F9820 again), then D_00821058 = 0. Its commands
     * leave with the next field's exchange (SOUND_SECOND_HALF.md 5 item 10). */
    if (!f.failed && em_stream_live_001F9BF0() < 0)
        fail("00203350: 001F9BF0 (the movie's sound epilogue)");
    if (!f.new_game_movie) {
        em_startup_complete(&f.flow, f.movie_serial, f.failed ? -1 : 1);
    }
    /* EM_NEW_GAME=1 holds START for its own New Game's intro movie only:
     * any later 001AD360 step 1 request plays and skips by the player's
     * pad alone, as on the title route. */
    if (f.new_game_movie)
        f.new_game_switch = 0;
    /* A game-task movie (001AD360 step 1, or op0F's) simply returns: the
     * blocking call 00203350 ends (D_00821058 = 0) and the main loop
     * resumes; the task chain goes on to 001AD360 step 2 (S12a), or op0F's
     * phase 3 sees D_00821058 = 0 on the next world frame. 001AD250's 001AEDB0 after step 5 and the
     * 001ADF50 load follow in the chain (em_scene_bindings.c); the loading
     * veil's particles (0021B1B0/0021B500) are not drawn, so the screen
     * stays black there (WP-17 residue). */
    return 0;
}

static int native_storage_ready(void)
{
    /* The host memory cards data/memcard/slot1 and slot2 (em_memcard, the
     * platform boundary of the card I/O) are made; the boot's own check
     * 0022A460 then asks both ports (card_check_frame). EM_NEW_GAME's
     * start, which has no boot, makes them only. */
    return em_memcard_boot_check();
}

/* 001AC070 state 3: one anim_frame_top_a (001ACA20, em_scene_attract_001ACA20
 * over this task's record) per tick; 2 (a button of 0x9F0 held, or 001ACE70)
 * or 3 (the 0xE10 recorded pads played, or the world's request at fade 2)
 * ends the demo, and em_startup leaves state 3 (docs/ATTRACT_DEMO.md). */
/* EM_STARTUP_TEST=attract (tools/test_attract_demo.py): the boot's title
 * idles into the demo; one row per 001ACA20 call; EM_ATTRACT_EXIT_AT=N holds
 * CROSS (0x40 of the held word the gate reads) at the call whose record
 * counter +0x16 is N; the run quits when the title is back. */
static int attract_test(void) { return f.test && strcmp(f.test, "attract") == 0; }

/* The player record's word at `offset` (D_008102B0, the camera view's
 * player bytes), little-endian as the capture reads it. */
static uint32_t attract_player_word(unsigned offset)
{
    const uint8_t *p = em_camera_live_player_bytes();
    if (!p) return 0;
    return (uint32_t)p[offset] | (uint32_t)p[offset + 1] << 8 | (uint32_t)p[offset + 2] << 16 |
           (uint32_t)p[offset + 3] << 24;
}

static int attract_rc = -100; /* this frame's 001ACA20 result; -100: no call */

/* EM_GS_DUMP_AT (comparison only) on the title's frames: a title menu frame
 * drawn by the GS model draws no world, so the render frame's after-frame
 * hook never sees it; its field is read here, after step V's kick
 * (em_start_at_gs_dump's c<counter> items). EM_START_AT runs keep their own
 * tail (the title is not drawn there before the load). */
static int title_dump_frame;
static void title_dump_tail(void)
{
    if (!title_dump_frame) return;
    title_dump_frame = 0;
    em_start_at_gs_dump();
}

/* The frame tail (em_frame_set_frame_tail): the row of this frame's call,
 * after the frame's fade step, as the capture reads it at the loop top. */
static void attract_row_tail(void)
{
    if (attract_rc == -100) return;
    int rc = attract_rc;
    attract_rc = -100;
    const EmTask *t = em_task_slot(0);
    const EmSceneState *sc = em_scene_state();
    const EmPadUnpack *pad = em_frame_pad_block();
    char task[64] = "";
    for (int i = 0; t && i < 16; ++i)
        snprintf(task + 2 * i, sizeof task - 2 * (size_t)i, "%02x", t->user[i]);
    printf("attract row demo %d task %s area %02x%02x%02x%02x pad %04x %02x %02x %02x pos %.5f %.5f %.5f "
           "yaw %.5f fade %d rand %08x rc %d act %08x\n", f.attract_demo, task, sc->d810700, sc->d810701, sc->d810702,
           sc->progress.bytes[3], pad->held, pad->lx, pad->ly, pad->gait, (double)g.pos[0], (double)g.pos[1],
           (double)g.pos[2], (double)g.yaw, (int)em_frame_transition()->substate, (unsigned)em_random_peek(), rc,
           (unsigned)attract_player_word(0x1F0));
}

static void attract_tick(int begin)
{
    /* All three demos play (docs/ATTRACT_DEMO.md section 4: 3600 of 3600
     * records equal to the original's capture each). */
    if (!f.attract_serial) return;
    if (attract_test()) {
        const EmTask *t = em_task_current();
        const char *at = getenv("EM_ATTRACT_EXIT_AT");
        if (t && at && at[0] && t->user[1] == 4 && t->user[3] == 1 &&
            (unsigned)(t->user[0x16 - 8] | t->user[0x17 - 8] << 8) == (unsigned)atoi(at))
            em_frame_scene_input_hold(em_scene_state(), 0x40);
    }
    int r = em_scene_attract_001ACA20(f.attract_demo, begin);
    if (attract_test()) attract_rc = r;
    if (r < 0) {
        fail("001ACA20: the attract demo faulted");
        return;
    }
    if (r != 2 && r != 3) return;
    uint32_t serial = f.attract_serial;
    f.attract_serial = 0;
    f.attract_exit = 1;
    f.attract_exit_seen = 1;
    em_startup_complete(&f.flow, serial, r);
}

/* The boot resources the title reads: the composed screens and the title
 * sounds (the boot's 001AB7E0 bank / screen loads, native preloads). */
static int boot_resources(void)
{
    int ready = 1;
    const char *names[] = {"logo_0", "logo_1", "logo_2", "title_0", "title_1", "title_2"};
    for (unsigned i = 0; i < 6 && ready; ++i)
        ready = f.screens[i] != NULL || load_screen(i, names[i]);
    if (ready && f.title_audio) return 1;
    if (ready && f.switch_boot) {
        /* EM_NEW_GAME=1 opened the audio device without the title's sounds,
         * which open it themselves: the title after a death cannot play. */
        fail("EM_NEW_GAME=1: the title after a death needs the boot's title sounds");
        return 0;
    }
    if (ready && em_startup_audio_init("assets/startup_audio/startup_audio.txt") != 0) {
        fail("could not load the original startup sound events");
        ready = 0;
    }
    f.title_audio = ready;
    return ready;
}

/* The boot's title has no world, so no AREA11 binding of the card screen
 * (em_area11_interaction_host_options, which serves the title after a
 * death). Its LOAD GAME runs the same translation (em_options_live, the
 * card screen 00225AC0(0) and 00227300 under it) on a binding of its own
 * (docs/SAVE_GAME.md section 6.4):
 *   - the GS memory: the status pages' file (em_gs_texture) cleared, since
 *     the boot's GS holds only the title's own uploads, which the file does
 *     not hold; the card screen's module 0x2A load (00225AC0 m[1] 2,
 *     001FF080(0, 0x2A)) runs the live loader's own steps, and its one chunk
 *     is applied as that module's step (the same chain check as the status
 *     runtime's, docs/MODULE_LOADER.md finding 1). A draw that needs a block
 *     the upload did not write is refused: the screen faults.
 *   - the workers as the AREA11 binding's: the cues 0 / 1 / 4 (0020CD40 /
 *     60 / A0: the system sound set, not exported: silent, reported once
 *     per cue while em_sfx_cue_state is 0, as status_sound),
 *     the colour fades, 001FBC50 / 001FABB0, 001D2830, 001B61C0; 00200970(1)
 *     is not reached on the title (00225AC0 calls it only when 0x70003B90 is
 *     2, the game task's value; the title clears it every tick) and faults.
 * Opened at the load entry, closed after the screen's last draw (the loader
 * chain released before any game task can bind its own). The card code's
 * buffers are not the binding's: em_options_live holds them once per
 * process, so a close and a new open keep them, as the original's .bss. */
static struct {
    EmGsTexture *gs;
    EmOptionsLive *options;
    int hooked;
} s_card;

static uint32_t card_le32(const uint8_t *p)
{
    return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

/* 001FF3F0 state 3's send of the screen module's chunk (00200830 of
 * D_00275C74): 0x2A (the card screen) or 0x2B (the title's OPTIONS). */
static int card_chain(void *context, uint32_t chain, const uint8_t *bytes, uint32_t size)
{
    (void)context;
    EmModuleLoader *ml = em_module_loader_live();
    const EmTask *record = em_module_loader_record(ml);
    const EmStatusSceneLoader *ld = em_module_loader_state(ml);
    const uint32_t module = record ? record->user[6] : 0;
    if (!bytes || !record || !ld || record->user[0] != 0 || (module != 0x2A && module != 0x2B) ||
        chain != ld->d275C74)
        return -1;
    const uint8_t *h = ld->header;
    if (card_le32(h) != module || (h[0x0E] | h[0x0F] << 8) != 1 || card_le32(h + 0x10) != 0 ||
        size < card_le32(h + 0x24))
        return -1;
    return em_gs_texture_apply(s_card.gs, module) ? 0 : -1;
}

static int card_sound(void *context, int32_t id, int32_t a1, int32_t a2, int32_t a3)
{
    (void)context;
    if ((id != 0 && id != 1 && id != 4) || a1 != 0x1000 || a2 != 0x1000 || a3 != 0x1000) return -1;
    /* As the AREA11 binding's status_sound: reported only while the cue
     * has no exported sample (em_sfx_cue_state 0), once per cue. */
    static unsigned reported;
    if (!em_sfx_cue_state((unsigned)id) && !(reported & (1u << id))) {
        reported |= 1u << id;
        fprintf(stderr, "startup: the card screen's cue 0x%X has no exported sample "
                        "(system sound set, WP-14); silent\n", (unsigned)id);
    }
    em_sfx_play((unsigned)id);
    return 0;
}

static int card_module_load(void *context, uint32_t module)
{
    (void)context;
    return (module == 0x2A || module == 0x2B) &&
           em_module_loader_request_001FF080(em_module_loader_live(), 0, module) == 0;
}

static int card_restore(void *context)
{
    (void)context;
    fprintf(stderr, "startup: 00200970(1) on the boot's title (0x70003B90 is 0 there)\n");
    return 0;
}

static int card_fade(void *context, int out, int32_t a0, int32_t a1)
{
    (void)context;
    em_frame_fade_start_colour(out ? 1 : -1, (int16_t)a0, (uint8_t)a1);
    return 1;
}

static int card_stop_sounds(void *context)
{
    (void)context;
    return em_scene_bindings_001FBC50() == 0;
}

static int card_stop_streams(void *context)
{
    (void)context;
    return em_scene_bindings_001FABB0() == 0;
}

static int card_draw_context(void *context, int32_t a0, int32_t a1)
{
    (void)context;
    return em_rcl_001D2830(a0, a1) >= 0;
}

static int card_rumble(void *context, int32_t big, int32_t small, int32_t duration, int32_t force)
{
    (void)context;
    return em_pad_actuator_001B61C0((uint8_t)big, (uint8_t)small, duration, force) == 0;
}

static void card_close(void)
{
    if (s_card.hooked) em_module_loader_set_chain_hook(em_module_loader_live(), NULL, NULL);
    s_card.hooked = 0;
    em_options_live_free(s_card.options);
    em_gs_texture_free(s_card.gs);
    s_card.options = NULL;
    s_card.gs = NULL;
}

/* The boot title's card binding (s_card), made once; card_open hooks the
 * screen modules for the load screen. */
static int card_binding(void)
{
    static const EmOptionsHost host = {NULL, card_sound, card_module_load, card_restore, card_fade,
                                       card_stop_sounds, card_stop_streams, card_draw_context, card_rumble};
    if (!s_card.options) {
        s_card.gs = em_gs_texture_load("assets/status_pages/status_pages.emsp");
        if (!s_card.gs) {
            fprintf(stderr, "startup: assets/status_pages/status_pages.emsp is missing "
                            "(python3 tools/export_status_pages.py)\n");
            return 0;
        }
        em_gs_texture_clear(s_card.gs);
        /* The boot's screen module 0x28, loaded before 001AB9D0 state 3: its
         * window and font, which the card check's no-card and cards-full
         * screens draw (docs/SAVE_GAME.md section 6.9). An older export has
         * no such step: only those two screens need it. */
        if (!em_gs_texture_apply(s_card.gs, 0x28))
            fprintf(stderr, "startup: status_pages.emsp has no step 0x28 (the boot's screen module); "
                            "re-export it (python3 tools/export_status_pages.py) before the card check's screens\n");
        /* 0020A7A0's sine 0011E2A8 reads the SDK tables of the user's ELF. */
        if (!em_status_background_load_sdk("assets/sdk_math_tables.emsm") ||
            !(s_card.options = em_options_live_create(s_card.gs, &host))) {
            card_close();
            return 0;
        }
    }
    return 1;
}

static int card_open(void)
{
    EmModuleLoader *ml = em_module_loader_live();
    if (!ml || !card_binding()) return 0;
    em_module_loader_set_chain_hook(ml, card_chain, NULL);
    s_card.hooked = 1;
    return 1;
}

/* The card screen's binding of this title: the AREA11 one after a death,
 * the boot title's own before any game. */
static EmOptionsLive *load_options(void)
{
    return f.reinstalled ? em_area11_interaction_host_options() : s_card.options;
}

/* The title's load screen (docs/OPTIONS.md section 4.3): 001AC070 state
 * 2's load verdict runs 00225A00 (the card record D_00810040 cleared) and
 * sets D_00275BE0 = 1; state 5 then calls 00225AC0(0) every tick through
 * the options binding the AREA11 interaction host keeps (em_options_live,
 * the card screen's module 0x2A in the status pages' GS memory, the card
 * I/O em_memcard): 1 (the screen's exit) goes back to the menu, 2 (a game
 * loaded: 00227300's LOAD GAME read the slot into D_00810700, the whole
 * block one storage) runs 001AF150 and hands off to 001AC070 state 4 with
 * id 1, the game task for a loaded game (docs/SAVE_GAME.md section 6.3).
 * After a death the binding is the AREA11 host's; on the boot's title it is
 * the title's own (s_card above, section 6.4). The first level's recordings
 * reach the load screen from the title after a death (decomp CAPTURES_C10.md
 * dmg_05); no recording of the boot title's load screen exists. */
static void load_begin(uint32_t serial)
{
    f.load_serial = 0;
    if (!f.reinstalled && !card_open()) {
        fail("the boot title's load screen 00225AC0 could not be bound");
        return;
    }
    if (!load_options()) {
        fail("the load screen 00225AC0 has no options binding");
        return;
    }
    if (em_area01_terminal_reset(em_scene_state()) != 0) {
        fail("00225A00 (the card record's clear)");
        return;
    }
    em_scene_state()->d275BE0 = 1;
    f.load_serial = serial;
}

static void load_frame(void)
{
    EmOptionsLive *options = load_options();
    EmSceneState *scene = em_scene_state();
    EmTask *task = em_task_current();      /* 001AC070 in slot 0 */
    if (!f.load_serial || !options || !task || task != em_task_slot(0)) {
        fail("001AC070 state 5 without its load screen");
        return;
    }
    EmOptionsFrame frame = {
        .settings = scene->d810118,
        .task_address = 0x0028A750u,        /* slot 0: 001AC070's record */
        .task = task->user,
        .mc = scene->d810040,
        .progress = scene->progress.bytes,
        .message = em_message_live_block(),
        .busy = &scene->d275BD8,
        .masks = scene->spad3B74,
        .offset = &scene->spad3B94,
        .read_phase = em_stream_live_read_phase(),
        .fade = em_frame_transition()->substate,
        .held = scene->d810E70,
        .pressed = scene->d810E74,
        .repeat = em_frame_pad_block()->repeat,
        .pad_mode = em_frame_d810E6A(),
        .pad_phase = scene->d810E50,
        .spad3B90 = scene->spad3B90,
        .spad3B93 = scene->spad3B93,
    };
    uint32_t r = 0;
    if (em_options_live_00225AC0(options, &frame, 0, &r) < 0) {
        fail("00225AC0 (the title's load screen) faulted");
        return;
    }
    f.load_drawn = 1;
    if (r == 2 && em_options_live_001AF150(options, &frame) < 0) {
        /* 001AC070 state 5's r == 2: 001AF150 (the settings, the button
         * masks and the screen offset back from the block just read), then
         * D_00275BE0 = 1 (already 1 since state 2) and state 4. */
        fail("001AF150 (the settings from the loaded block) faulted");
        return;
    }
    if (r != 0) {
        const uint32_t serial = f.load_serial;
        f.load_serial = 0;
        /* The boot title's binding goes after this tick's draw; 00225AC0
         * loads module 0x2A again at the next entry. */
        if (!f.reinstalled) f.card_close = 1;
        em_startup_complete(&f.flow, serial, (int)r);
    }
}

/* The title's OPTIONS (001AC070 state 6, docs/OPTIONS.md section 4.5):
 * 001AC070 sets the record's +0xC = 0 at the menu's verdict, then calls
 * 00200A40 every tick through the same options binding as the load screen
 * (after a death the AREA11 host's, on the boot's title its own s_card,
 * whose loader hook applies screen module 0x2B as 00200A40's state 1
 * loads it). Its result 1 (the fade-out after exit, Circle or Triangle
 * is done) completes the request in the same tick: the flow is back in
 * state 2, whose sub 0 loads the title's module 1 again. */
static void options_begin(uint32_t serial)
{
    f.options_serial = 0;
    if (!f.reinstalled && !card_open()) {
        fail("the title's OPTIONS 00200A40 could not be bound");
        return;
    }
    EmTask *task = em_task_current();
    uint8_t *state = task ? em_scene_task_byte(task->user, EM_SCENE_TASK_0C) : NULL;
    if (!load_options() || !state) {
        fail("the title's OPTIONS 00200A40 has no options binding");
        return;
    }
    *state = 0;
    f.options_serial = serial;
}

static void options_frame(void)
{
    EmOptionsLive *options = load_options();
    EmSceneState *scene = em_scene_state();
    EmTask *task = em_task_current();      /* 001AC070 in slot 0 */
    if (!f.options_serial || !options || !task || task != em_task_slot(0)) {
        fail("001AC070 state 6 without its OPTIONS screen");
        return;
    }
    EmOptionsFrame frame = {
        .settings = scene->d810118,
        .task_address = 0x0028A750u,        /* slot 0: 001AC070's record */
        .task = task->user,
        .mc = scene->d810040,
        .progress = scene->progress.bytes,
        .message = em_message_live_block(),
        .busy = &scene->d275BD8,
        .masks = scene->spad3B74,
        .offset = &scene->spad3B94,
        .read_phase = em_stream_live_read_phase(),
        .fade = em_frame_transition()->substate,
        .held = scene->d810E70,
        .pressed = scene->d810E74,
        .repeat = em_frame_pad_block()->repeat,
        .pad_mode = em_frame_d810E6A(),
        .pad_phase = scene->d810E50,
        .spad3B90 = scene->spad3B90,
        .spad3B93 = scene->spad3B93,
    };
    uint32_t r = 0;
    if (em_options_live_00200A40(options, &frame, &r) < 0) {
        fail("00200A40 (the title's OPTIONS) faulted");
        return;
    }
    f.load_drawn = 1;
    if (r != 0) {
        const uint32_t serial = f.options_serial;
        f.options_serial = 0;
        if (!f.reinstalled) f.card_close = 1;
        em_startup_complete(&f.flow, serial, (int)r);
    }
}

/* One call of 0022A460(0): 0 and its result, or -1. Its tree reads no
 * task bytes; EM_NEW_GAME's start, which has no running task, gives a
 * blank record for the binding's view. */
static int card_check_call(uint32_t *r)
{
    EmSceneState *scene = em_scene_state();
    EmTask *task = em_task_current();      /* 001AB7E0 */
    static uint8_t no_task[24];
    int slot = 0;
    for (int i = 0; i < EM_TASK_SLOTS; ++i)
        if (task && em_task_slot(i) == task) slot = i;
    if (!s_card.options) return -1;
    EmOptionsFrame frame = {
        .settings = scene->d810118,
        .task_address = 0x0028A750u + 0x20u * (uint32_t)slot,
        .task = task ? task->user : no_task,
        .mc = scene->d810040,
        .progress = scene->progress.bytes,
        .message = em_message_live_block(),
        .busy = &scene->d275BD8,
        .masks = scene->spad3B74,
        .offset = &scene->spad3B94,
        .read_phase = em_stream_live_read_phase(),
        .fade = em_frame_transition()->substate,
        .held = scene->d810E70,
        .pressed = scene->d810E74,
        .repeat = em_frame_pad_block()->repeat,
        .pad_mode = em_frame_d810E6A(),
        .pad_phase = scene->d810E50,
        .spad3B90 = scene->spad3B90,
        .spad3B93 = scene->spad3B93,
    };
    if (card_screen_test() && f.card_screens + 1 == CARD_SCREEN_CROSS)
        frame.held = frame.pressed = 0x40; /* test input: Cross on this frame */
    return em_options_live_0022A460(s_card.options, &frame, 0, r);
}

/* 001AB9D0 state 3 sub 0: the boot's card check 0022A460(0), once a frame
 * from the request's tick until it returns 1 (docs/SAVE_GAME.md section
 * 6.9), em_card_0022A460 on the boot title's card binding over the record
 * D_00810040 and the host cards: with their immediate answers 13 calls
 * when a card holds the game's directory, 14 when neither does (the
 * original's code over em_memcard counts the same). Its no-card and
 * cards-full screens (00229C90 / 0022A020) draw through the binding's page
 * stream, presented on that tick's frame (card_drawn). */
static void card_check_frame(void)
{
    uint32_t r = 0;
    if (!f.card_check_serial) {
        fail("001AB9D0 state 3 without its card check");
        return;
    }
    if (card_check_call(&r) < 0) {
        fail("0022A460 (the boot's card check) faulted");
        return;
    }
    ++f.card_check_calls;
    /* The no-card or cards-full screen drew this frame (its 00207D00 first). */
    f.card_drawn = em_options_live_calls(s_card.options, 0x00207D00u) != 0;
    if (f.card_drawn && ++f.card_screens == CARD_SCREEN_SHOT && card_screen_test())
        capture(1u << 30, "card_screen");
    if (r == 1) {
        const uint32_t serial = f.card_check_serial;
        f.card_check_serial = 0;
        printf("startup: the boot's card check 0022A460 done after %u calls, engine frame %u\n", f.card_check_calls,
               em_frame_counter());
        em_startup_complete(&f.flow, serial, 1);
        if (card_screen_test()) {
            const uint8_t *m = em_scene_state()->d810040;
            printf("card screen test: %s: %u calls, %u drew the screen, record %02X %02X %02X %02X %02X %02X\n",
                   f.card_screens == CARD_SCREEN_CROSS && m[0] == 3 ? "PASS" : "FAIL (not ended by the press on the first choice)",
                   f.card_check_calls, f.card_screens, m[0], m[1], m[3], m[5], m[9], m[0x16]);
            em_frame_request_quit();
        }
    }
}

static void notify(void *unused, const EmStartupEvent *event)
{
    (void)unused;
    int ready = 1;
    switch (event->kind) {
    case EM_STARTUP_BOOT_RESOURCES:
        ready = boot_resources();
        break;
    case EM_STARTUP_SCREEN_MODULE:
        /* 001FF080(0, module)'s GS upload (the logos' 0x28 / 0x29, the
         * title's 1): onto the Original profile's GS model, which draws the
         * title menu (em_title_gs). */
        if (em_title_gs_module(em_frame_gfx(), (unsigned)event->id) < 0) {
            fail("a screen module's GS upload");
            break;
        }
        ready = f.screens[0] != NULL && f.screens[5] != NULL;
        break;
    case EM_STARTUP_RESOURCE_BANK:
    case EM_STARTUP_TITLE_RESOURCES:
        /* The synchronous native export/preload has already resolved these
         * module/bank resources. The FSM still observes its original wait. */
        ready = f.screens[0] != NULL && f.screens[5] != NULL;
        break;
    case EM_STARTUP_CARD_CHECK:
        if (!native_storage_ready()) {
            fail("the host memory cards data/memcard/slot1, slot2 are unavailable");
            break;
        }
        if (!card_binding()) {
            fail("the boot's card check 0022A460 could not be bound");
            break;
        }
        f.card_check_serial = event->serial;
        card_check_frame();
        return;
    case EM_STARTUP_MOVIE:
        begin_movie(event->serial, 0, 0);
        return;
    case EM_STARTUP_MOVIE_SKIP:
        f.movie_skip = 1;
        return;
    case EM_STARTUP_FADE_FULL:
        em_frame_fade_full(EM_FADE_BLACK);
        return;
    case EM_STARTUP_FADE_IN:
        em_frame_fade_start(-1, event->value);
        return;
    case EM_STARTUP_FADE_OUT:
        em_frame_fade_start(1, event->value);
        return;
    case EM_STARTUP_AUDIO_STOP:
        if (f.attract_exit) {
            /* 001AC070 state 3's exit: 001FBC50, then 001D2880 (the render
             * context); its 001AEDB0(0) is the FADE_FULL that follows. */
            f.attract_exit = 0;
            em_startup_audio_stop();
            if (em_scene_bindings_001FBC50() < 0 || em_rcl_001D2880() < 0)
                fail("001AC070 state 3: 001FBC50 / 001D2880");
            return;
        }
        /* 001AC3B0 state 0: 001FBC50 (em_sfx_stop_all and its two 00119828
         * calls) and 001FABB0 on the stream lanes. */
        em_startup_audio_stop();
        if (em_scene_bindings_001FBC50() < 0 || em_scene_bindings_001FABB0() < 0)
            fail("001FBC50 / 001FABB0 (the stream lanes)");
        return;
    case EM_STARTUP_AUDIO_LEVEL:
        /* PS2 master hardware gain is adapted by the native audio service. */
        return;
    case EM_STARTUP_EFFECT_LEVEL:
        /* Separate PS2 effect-return control (00119828); not master gain. */
        return;
    case EM_STARTUP_CUE:
        if (em_startup_audio_play((unsigned)event->id) != 0)
            fail("missing or unavailable startup sound cue");
        return;
    case EM_STARTUP_NEW_GAME:
        /* 001AC070 state 4: 001AB790(001ACEC0) replaces slot 0 with the game
         * task; id 1 is a loaded game (D_00275BE0 = 1). The intro movie of
         * a New Game is requested later by the chain itself, at 001AD360
         * step 1 (em_frontend_movie_request). */
        if (event->id != 0 && load_report()) load_test_block("read");
        card_close();
        /* The title's blocks stay in the GS model's memory, as in the
         * original's; their file is read again when the title comes back. */
        em_title_gs_free();
        if (event->id != 0) {
            /* A loaded game (state 5's 00225AC0(0) returned 2): the same
             * 001AB790(001ACEC0) with D_00275BE0 = 1, whose chain enters the
             * block's area: after a death em_game_reinstall_loaded_001AC070,
             * on the boot's title em_game_install_loaded_001AC070 (the game
             * state as at the boot's New Game, the block the slot's). */
            if ((f.reinstalled ? em_game_reinstall_loaded_001AC070() : em_game_install_loaded_001AC070()) != 0)
                fail("001AC070 state 4: the game task for a loaded game");
            else if (load_drive())
                printf("%s: the loaded game's handoff at engine frame %u, area %02X %02X %02X\n", load_prefix(),
                       em_frame_counter(), em_scene_state()->d810700, em_scene_state()->d810701,
                       em_scene_state()->d810702);
            if (load_report()) load_test_block("handoff");
            /* EM_START_AT: the pad is the player's from the handoff on, in
             * a report run (EM_START_AT_TEST=1) as in a developer's run;
             * the report run's handback probe (em_frontend_load_test_
             * before_frame, phase 5) checks it. */
            if (f.start_at) load_pad_release();
            return;
        }
        /* After a death the same handoff replaces this task with the game
         * task again (001AB790(001ACEC0)); the cold boot installs it. */
        if (f.reinstalled) {
            if (em_game_reinstall_new_001AC070() != 0) fail("001AC070 state 4: the game task");
            return;
        }
        em_game_install_new();
        return;
    case EM_STARTUP_ATTRACT:
        /* The attract demo, D_00275BD4 = id: its first 001ACA20 call is
         * this tick's (the state-0 gate can end it at once). */
        f.attract_serial = event->serial;
        f.attract_demo = event->id;
        if (attract_test() && getenv("EM_ATTRACT_DEMO_ID"))
            f.attract_demo = atoi(getenv("EM_ATTRACT_DEMO_ID")); /* constructed: another demo first */
        attract_tick(1);
        return;
    case EM_STARTUP_LOAD_GAME:
        load_begin(event->serial);
        return;
    case EM_STARTUP_LOAD_GAME_FRAME:
        load_frame();
        return;
    case EM_STARTUP_OPTIONS:
        options_begin(event->serial);
        return;
    case EM_STARTUP_OPTIONS_FRAME:
        options_frame();
        return;
    }
    em_startup_complete(&f.flow, event->serial, ready ? 1 : -1);
}

/* EM_STARTUP_TEST=loadgame (test input only; tools/test_title_load_game.py)
 * and EM_START_AT=<name> (em_start_at.h; the same presses):
 * the boot's title, LOAD GAME (load_test's menu presses), then on the card
 * screen the policy of tools/test_card_screen_reference.py (slot 0 on port 0,
 * Yes; the level smoke's DS_LOAD_SLOT) once the screen is up with the fade
 * idle and 60 ticks: each press is the card record's game word as pad
 * buttons (em_pad_swap), held two ticks, then the policy waits until the
 * record D_00810040 changes (30 ticks at most, 40 presses at most). After
 * the handoff the world frames (em_frontend_load_test_before_frame) wait
 * for the placement and control in the loaded area, then 60 ticks. */
static struct {
    int phase;          /* 0 the title, 1 the screen up, 2 pressing, 3 the game */
    int ticks, hold, tries, presses;
    uint8_t mc[0x18];
    uint32_t placed_counter, control_counter;
    int handback;       /* EM_START_AT_TEST: the handback probe saw its button */
} lt;

/* EM_START_AT_RELOAD=<tick> (a test aid, never evidence: the port-side
 * fail-stop finder of FINISH_LINE.md C01 / C02). With EM_START_AT=<name>
 * (and not EM_START_AT_TEST): <tick> world frames after control in the
 * loaded area the pending health damage +0x224 (its one storage
 * g.pd_pend_hp) is set to 1000.0, as a hit's producer stores it; the
 * original stage's 0021C440 then takes its generic arm (0021C350 floors the
 * health, +4 = 2, +5 = 1: 0021E240's death), and the death, 001AD140's game
 * over and 001ADF00's title follow on the original code. On that title the
 * cursor is on LOAD GAME (001AC480 after a death); the fixture presses its
 * CROSS and plays the card screen's slot-0 Yes policy (load_test_after_
 * frame) on the same start-point card, then waits for the placement and
 * control in the slot's area and quits 120 ticks later. Each step prints a
 * "reload:" line; a step that never comes fails the run (exit 1). */
static struct {
    int stage;          /* 0 before the kill, 1 dying, 2 the title, 3 the second load */
    int ticks, menu_ticks, crossed, tries;
    uint32_t kill_tick;
    int death_seen, gameover_seen;
    int wall;           /* frames from the kill (every frame, the frame tail) */
} rl;

/* EM_START_AT_TEST's handback probe button (L3: no use in a first-level
 * area's play, and the run quits 60 ticks after control). */
#define HANDBACK_PROBE EM_PAD_L3

/* The whole progress block D_00810700..D_00810D3F as hex, for the test's
 * byte-for-byte comparison with the slot's EX_DATA.00. */
static void load_test_block(const char *when)
{
    const uint8_t *b = em_scene_progress_at(em_scene_state(), 0x00810700u, 0x640u);
    if (!b) {
        fprintf(stderr, "%s: FAIL: the progress block is not one canonical storage\n", load_prefix());
        fail("the progress block is not one canonical storage");
        return;
    }
    printf("%s: block %s ", load_prefix(), when);
    for (unsigned i = 0; i < 0x640u; i++) printf("%02X", b[i]);
    printf("\n");
}

/* The driven pad: the outer input layer (em_input_set_filter) replaces
 * the whole pad, the keyboard's and a physical controller's, with these
 * buttons and centred sticks while the drive holds it. */
static struct {
    int on;
    uint16_t buttons;
} drive;

static void load_pad_filter(EmPadState *pad, void *user)
{
    (void)user;
    const EmPadState driven = {drive.buttons, 0, 0, 0, 0};
    *pad = driven;
}

static void load_test_pad(uint16_t buttons)
{
    drive.buttons = buttons;
    if (!drive.on) {
        em_input_set_filter(load_pad_filter, NULL);
        drive.on = 1;
    }
}

static void load_pad_release(void)
{
    if (drive.on) em_input_set_filter(NULL, NULL);
    drive.on = 0;
    drive.buttons = 0;
}

static void load_test_fail(const char *why)
{
    fprintf(stderr, "%s: FAIL at engine frame %u: %s\n", load_prefix(), em_frame_counter(), why);
    fail(why);
}

static void load_test_after_frame(void)
{
    unsigned major = 0, sub = 0;
    em_frontend_title_state(&major, &sub);
    const uint8_t *mc = em_scene_state()->d810040;
    if (lt.phase == 0) {
        if (major == 5 && mc[0] == 1 && em_frame_transition()->substate == 0) {
            lt.phase = 1;
            lt.ticks = 0;
            printf("%s: the card screen up at engine frame %u (card %u %u %u)\n", load_prefix(),
                   em_frame_counter(), mc[0], mc[1], mc[0x15]);
        } else if (++lt.ticks > 4000) {
            load_test_fail("the boot title's load screen did not come up");
        }
        return;
    }
    if (lt.phase == 1) {
        load_test_pad(0);
        if (++lt.ticks >= 60) {
            lt.phase = 2;
            lt.ticks = 0;
        }
        return;
    }
    if (lt.phase != 2) return;
    if (major != 5) {
        if (!lt.presses) {
            load_test_fail("the load screen ended before a press");
            return;
        }
        load_test_pad(0);
        lt.phase = 3;
        lt.ticks = 0;
        printf("%s: the load screen ends at engine frame %u (title state %u, card %u %u %u %u) after %d "
               "presses\n", load_prefix(), em_frame_counter(), major, mc[0], mc[1], mc[0x15], mc[0x16], lt.presses);
        return;
    }
    if (lt.hold > 0 && lt.hold < 3) {
        if (++lt.hold == 3) load_test_pad(0);
        return;
    }
    if (lt.hold == 3) {
        load_test_pad(0);
        if (memcmp(lt.mc, mc, sizeof lt.mc) == 0 && ++lt.ticks <= 30) return;
        lt.hold = lt.ticks = 0;
        return;
    }
    const uint8_t screen = mc[1], step = mc[2], st3 = mc[3], yes = mc[9], cur = mc[0xA];
    uint16_t word = 0;
    if (screen == 2) {
        if (step == 0) word = cur > 0 ? 0x1000 : 0x40;
        else if (step == 1 && st3 == 1) word = yes == 0 ? 0x8000 : 0x40;
    } else if (screen == 4) {
        if (step == 0) word = cur > 0 ? 0x1000 : 0x40;
        else if (step == 1 && st3 == 1) word = 0x40;
    }
    load_test_pad(0);
    if (!word) {
        if (++lt.ticks > 2000) load_test_fail("the load screen's load did not end");
        return;
    }
    if (++lt.tries > 40) {
        load_test_fail("the load screen's presses had no effect");
        return;
    }
    printf("%s: press %04X at engine frame %u (card %u %u %u %u %u %u)\n", load_prefix(), word,
           em_frame_counter(), mc[0], screen, step, st3, yes, cur);
    memcpy(lt.mc, mc, sizeof lt.mc);
    ++lt.presses;
    load_test_pad(em_pad_swap(word));
    lt.hold = 1;
    lt.ticks = 0;
}

static uint8_t load_test_task_byte(unsigned offset)
{
    EmTask *task = (EmTask *)em_task_slot(0);
    const uint8_t *b = task ? em_scene_task_byte(task->user, offset) : NULL;
    return b ? *b : 0xFF;
}

static float load_test_f32(const uint8_t *p)
{
    float v;
    memcpy(&v, p, 4);
    return v;
}

/* EM_STARTUP_TEST=options (test input only; tools/test_title_options.py):
 * the boot's title, Down twice to OPTIONS and its CROSS (menu ticks 13, 14
 * and 15, after the fixtures' common presses), then the closed-loop policy of the original's capture
 * (tools/capture_title_options.py, "title_options_v1"): every page of
 * 00200A40 in the row order of its action table, each press the game word
 * as pad buttons (em_pad_swap) held two ticks after the condition has held
 * for ten, then back to the title and 30 idle ticks. Every tick prints one
 * "options row" line (the sample the test compares with the capture's
 * rows) and the page captures land in EM_STARTUP_CAPTURE_DIR. */
static struct {
    int phase;          /* 0 the title, 1 the screen, 2 back on the title, 3 done */
    int target, step;   /* the row action being visited and its page step */
    int idle, hold, settle, wait, end;
    uint16_t button;
    uint8_t before[64];
    int pre_fade, pre_mono; /* at the tick's start: after the previous frame's steps H and 001AEE70 */
} ot;


static unsigned ot_key(uint8_t *out)
{
    const EmSceneState *sc = em_scene_state();
    EmTask *task = (EmTask *)em_task_slot(0);
    unsigned n = 0;
    memcpy(out + n, task ? task->user : (const uint8_t *)"", task ? EM_TASK_USER_BYTES : 0);
    n += EM_TASK_USER_BYTES;
    memcpy(out + n, sc->d810118, 0x10);
    n += 0x10;
    memcpy(out + n, &sc->spad3B94, 2);
    memcpy(out + n + 2, &sc->spad3B96, 2);
    n += 4;
    memcpy(out + n, sc->spad3B74, 16);
    return n + 16;
}

static uint8_t ot_byte(unsigned offset) { return load_test_task_byte(offset); }

static unsigned ot_cursor(void)
{
    return ot_byte(0x1C) | (unsigned)ot_byte(0x1D) << 8;
}

/* The row's action, D_00264EC0[cursor] as the binding's .data window holds
 * it (read through the original's own table, never a copy). */
static int ot_action(void)
{
    const unsigned cur = ot_cursor();
    return cur < 7 ? (int)cur : -1; /* checked against the capture's table (0..6) by the test */
}

static void options_test_row(unsigned major, unsigned sub)
{
    const EmSceneState *sc = em_scene_state();
    const uint8_t *mode = em_stream_live_output_mode();
    const uint8_t *pad = em_pad_actuator_block();
    printf("options row %u %u %u", em_frame_counter(), major, sub);
    for (unsigned i = 0; i < EM_TASK_USER_BYTES; i++) printf(i ? "%02X" : " %02X", ot_byte(8 + i));
    for (unsigned i = 0; i < 0x10; i++) printf(i ? "%02X" : " %02X", sc->d810118[i]);
    printf(" %d %d ", sc->spad3B94, sc->spad3B96);
    for (unsigned i = 0; i < 8; i++) printf("%04X", sc->spad3B74[i]);
    printf(" %d %u %d %u %04X %04X %04X %u %d %d\n", (int)em_frame_transition()->substate,
           (unsigned)sc->d275BD8, mode ? (int)*mode : -1, pad ? (unsigned)pad[0x16] : 0u, (unsigned)sc->d810E74,
           (unsigned)em_frame_pad_block()->repeat, (unsigned)em_frame_d810E6A(), ot.button, ot.pre_fade,
           ot.pre_mono);
}

/* The page step's condition and press; 0 when the target's page is done. */
static int ot_page(int *cond, uint16_t *button, const char **snap)
{
    const uint8_t tc = ot_byte(0x0C), td = ot_byte(0x0D);
    const int menu = tc == 4 && em_frame_transition()->substate == 0;
    static const char *names[7] = {"p0_vibration", "p1_sound", "p2_screen_position", "p3_brightness",
                                   "p4_button_config", "p5_default", "menu"};
    *snap = NULL;
    if (ot.step == 0) {            /* the row: Down until the cursor is on it, then CROSS */
        *cond = menu;
        if (menu && ot_action() != ot.target) {
            *button = 0x4000;
            return 1;
        }
        *button = 0x40;
        if (ot.target == 6) *snap = names[6];
        return 1;
    }
    const int s = ot.step;
    switch (ot.target) {
    case 0:
    case 1:
        *cond = tc == 5 && td == 1;
        *button = s == 1 ? 0x2000 : 0x40;
        if (s == 2) *snap = names[ot.target];
        return s <= 2;
    case 2:
        *cond = tc == 7;
        *button = s == 1 ? 0x8000 : s == 2 ? 0x1000 : 0x40;
        if (s == 3) *snap = names[2];
        return s <= 3;
    case 3:
        *cond = tc == 8;
        *button = 0x40;
        *snap = names[3];
        return s <= 1;
    case 4:
        *cond = tc == 9 && (s == 2 || td == 1);
        *button = s == 1 ? 0x2000 : 0x40;
        if (s == 2) *snap = names[4];
        return s <= 2;
    case 5:
        *cond = tc == 6 && td == 1;
        *button = 0x40;
        *snap = names[5];
        return s <= 1;
    default:
        return 0;
    }
}

static void options_test_after_frame(void)
{
    unsigned major = 0, sub = 0;
    em_frontend_title_state(&major, &sub);
    if (f.menu_ticks < 15) {            /* the boot and the title before its CROSS */
        if (++ot.wait > 6000) load_test_fail("the title menu did not come up");
        return;
    }
    options_test_row(major, sub);
    if (ot.phase == 0) {
        if (major == 6) {
            ot.phase = 1;
            ot.target = em_frame_d810E6A() == 7 ? 0 : 1;
            printf("startup test: options entered at engine frame %u (pad mode %u)\n", em_frame_counter(),
                   (unsigned)em_frame_d810E6A());
        } else if (++ot.wait > 4000) {
            load_test_fail("the title's OPTIONS did not open");
        }
        return;
    }
    if (ot.phase == 2) {
        if (major == 2 && sub == 2 && em_frame_transition()->substate == 0) {
            if (++ot.end > 30) {
                ot.phase = 3;
                printf("startup test: options PASS (back on the title at engine frame %u)\n", em_frame_counter());
                em_frame_request_quit();
            }
        } else if (++ot.wait > 2000) {
            load_test_fail("the title did not come back after OPTIONS");
        }
        return;
    }
    if (ot.phase != 1) return;
    if (ot.hold) {                       /* the press: two ticks */
        if (++ot.hold > 2) {
            ot.hold = 0;
            ot.button = 0;
            load_test_pad(0);
            ot.settle = 1;
        }
        return;
    }
    uint8_t key[64];
    if (ot.settle) {                     /* until the press shows (30 ticks at most) */
        const unsigned n = ot_key(key);
        if (memcmp(key, ot.before, n) == 0 && ++ot.settle <= 30) return;
        ot.settle = 0;
    }
    if (major == 6 && ot.target == 7) return;    /* exit pressed: the fade-out */
    if (major != 6) {
        if (ot.target != 7) {
            load_test_fail("the title's OPTIONS ended before its exit row");
            return;
        }
        ot.phase = 2;
        ot.wait = 0;
        return;
    }
    int cond = 0;
    uint16_t button = 0;
    const char *snap = NULL;
    if (!ot_page(&cond, &button, &snap)) {
        ot.target = ot.target == 6 ? 7 : ot.target + 1;
        ot.step = 0;
        ot.idle = 0;
        if (!ot_page(&cond, &button, &snap)) return;
    }
    if (!cond) {
        ot.idle = 0;
        if (++ot.wait > 2000) load_test_fail("an OPTIONS page's condition never held");
        return;
    }
    ot.wait = 0;
    if (++ot.idle <= 10) return;
    if (snap) {
        capture(1u << (11 + ot.target), snap);
        printf("startup test: options page %s at engine frame %u\n", snap, em_frame_counter());
    }
    ot_key(ot.before);
    ot.button = button;
    load_test_pad(em_pad_swap(button));
    ot.hold = 1;
    ot.idle = 0;
    if (!(ot.step == 0 && button == 0x4000)) ++ot.step;
    if (ot.step == 1 && ot.target == 6) ot.target = 7;
}

/* EM_START_AT_RELOAD's world-frame step (the loaded game's frames after
 * control, lt.phase 6): the kill, then the death and the game over. */
static void reload_world_tick(void)
{
    const EmPlayerLiveActor *a = player_states_actor();
    const EmSceneState *sc = em_scene_state();
    /* The kill waits for frames the player owns (0x70003B8D clear, +4 = 1):
     * a scene's state 4 does not run 0021C440, so a hit stays pending until
     * the scene ends; a hit that another reaction took first (a bug latch,
     * D_0081083C) is repeated, 10 times at most. */
    const int free_frame = a && sc->spad3B8D == 0 && em_live_u8(a, 4) == 1;
    if (rl.stage == 1 && !rl.death_seen && free_frame && g.pd_pend_hp == 0.0f && sc->d810858 > 0.0f &&
        rl.ticks >= 120 && rl.tries < 10) {
        rl.stage = 0;
        rl.ticks = (int)rl.kill_tick;
    }
    if (rl.stage == 0) {
        if (!free_frame || (uint32_t)++rl.ticks < rl.kill_tick) return;
        g.pd_pend_hp = 1000.0f;
        rl.stage = 1;
        rl.ticks = 0;
        ++rl.tries;
        printf("reload: pending damage 1000 at engine frame %u in area %02X %02X %02X at (%.3f,%.3f,%.3f), "
               "health %.1f\n", em_frame_counter(), sc->d810700, sc->d810701, sc->d810702, g.pos[0], g.pos[1],
               g.pos[2], sc->d810858);
        return;
    }
    if (rl.stage != 1) return;
    if (!rl.death_seen && a && em_live_u8(a, 4) == 2 && em_live_u8(a, 5) == 1) {
        rl.death_seen = (int)em_frame_counter();
        printf("reload: the death reaction (+4 2, +5 1) at engine frame %u, health %.1f\n", em_frame_counter(),
               sc->d810858);
    }
    if (!rl.gameover_seen && load_test_task_byte(EM_SCENE_TASK_09) == 2 &&
        load_test_task_byte(EM_SCENE_TASK_08) == 3) {
        rl.gameover_seen = (int)em_frame_counter();
        printf("reload: the game over (task +8 3, +9 2) at engine frame %u\n", em_frame_counter());
    }
    if (++rl.ticks % 500 == 0 && a)
        printf("reload: %d frames after the kill: +0 %u +4 %u +5 %02X +1F0 %02X pending %.1f health %.1f "
               "3B8D %u task +8 %u +9 %u +B %u\n", rl.ticks, em_live_u8(a, 0), em_live_u8(a, 4), em_live_u8(a, 5),
               em_live_u8(a, 0x1F0), g.pd_pend_hp, sc->d810858, sc->spad3B8D, load_test_task_byte(EM_SCENE_TASK_08),
               load_test_task_byte(EM_SCENE_TASK_09), load_test_task_byte(EM_SCENE_TASK_0B));
    if (rl.ticks > 3000) fail("reload: no title within 3000 frames of the kill");
}

/* EM_START_AT without EM_START_AT_TEST: the run is the player's after the
 * handoff; the placement and control are only reported, and the frames are
 * paced again at control (or when it does not come). */
static void start_at_give_up(const char *why)
{
    fprintf(stderr, "%s: %s at engine frame %u; the run goes on paced\n", load_prefix(), why, em_frame_counter());
    em_frame_set_unpaced(0);
    lt.phase = 6;
}

/* EM_START_AT_PAD's clock steps once per frame: in a world frame at its
 * head (below), in a status frame (frame-machine state 3, the world frozen:
 * no world-frame head runs) at its close-out, so a recorded press on the
 * status screen (Triangle closing the revisit's item page) is played. */
static int start_at_pad_stepped;

/* The pad script's end: where the player is and the whole progress block,
 * for a beat's end-state comparison with its recording (tools/
 * mid_route_beats.py compares the block with the recording's end state;
 * the engine frame places it in a card run's capture, tools/
 * beat_card_proof.py). */
static void start_at_pad_end(void)
{
    const EmSceneState *sc = em_scene_state();
    printf("%s: pad end at (%.3f,%.3f,%.3f) area %02X %02X %02X 3B8D %u engine %u\n", load_prefix(), g.pos[0],
           g.pos[1], g.pos[2], sc->d810700, sc->d810701, sc->d810702, sc->spad3B8D, em_frame_counter());
    /* The comparison-only drive replay's account (EM_PS2_DRIVE_REPLAY):
     * which recorded reads the run served, the stream lanes' and the module
     * loader's (tools/guided_chain.py stops the run at the block below). */
    if (getenv("EM_PS2_DRIVE_REPLAY")) {
        em_stream_live_drive_report(stdout);
        em_scene_bindings_module_loader_report(stdout);
    }
    load_test_block("at the pad end");
    fflush(stdout);
}

/* A mark of EM_START_AT_MARKS (a chained beat's end): its block. */
static void start_at_pad_mark(void)
{
    if (!em_start_at_pad_mark()) return;
    const EmSceneState *sc = em_scene_state();
    char when[48];
    snprintf(when, sizeof when, "at pad mark %d", em_start_at_pad_clock());
    printf("%s: pad mark %d at (%.3f,%.3f,%.3f) area %02X %02X %02X 3B8D %u rand %08x engine %u\n", load_prefix(),
           em_start_at_pad_clock(), g.pos[0], g.pos[1], g.pos[2], sc->d810700, sc->d810701, sc->d810702,
           sc->spad3B8D, (unsigned)em_random_peek(), em_frame_counter());
    load_test_block(when);
    fflush(stdout);
}

/* A frame whose head stepped no hook (a status page: frame-machine states
 * 3 and 5 run no world frame) steps the script at the frame's end. That
 * step samples what a recording's row samples at the next loop top, so it
 * waits until the frame's later tasks have run (em_frame calls
 * em_frontend_start_at_after_tasks after the task table): the screen
 * loader in slot 2 clears D_00275BD8 after slot 0's page tick, and a
 * sample taken between the two saw the load one frame longer than the
 * recording (g79 row 416: EM_START_AT_PHASES anchored the load's end a
 * frame late, so the page's close and its music cue came a row early). */
static int start_at_end_pending;

void em_frontend_start_at_after_frame(void)
{
    if (f.start_at && lt.phase == 6) em_start_at_frame_end(em_frame_counter(), g.pos, g.yaw);
    em_start_at_gs_dump();
    start_at_end_pending = f.start_at && lt.phase == 6 && !start_at_pad_stepped;
    start_at_pad_stepped = 0;
}

/* EM_START_AT_SAVE's driver state (save_tick below). */
static struct {
    int on, stage, t, tries, stable, presses, card_seen, card_done, ctl, done, stuck_t, uses, charge, reuses;
    unsigned round, round_key, presses_key;   /* the press round on an unchanged screen */
    float x, y, z, rot, use_d, last_x, last_z;
    uint16_t buttons;
    uint8_t lx, ly, key[0x60];
    unsigned use_frame, card_frame;
} sv;

/* EM_START_AT_MENU=quit|load (with EM_START_AT_RELOAD; a test aid): taps
 * through the test buttons (ORed into the pad) counted on engine frames
 * from control, frames no pad script steps (the options screen freezes the
 * world): SELECT, Up to the Quit row (8) and its Yes, or Up three times to
 * the Load row (6), CROSS, then the card screen's slot 0 and its Yes. */
static const struct { int f; uint16_t buttons; } k_menu_quit[] = {
    {100, EM_PAD_SELECT}, {160, EM_PAD_UP}, {200, EM_PAD_CROSS}, {250, EM_PAD_RIGHT}, {290, EM_PAD_CROSS}, {0, 0}};
static const struct { int f; uint16_t buttons; } k_menu_load[] = {
    {100, EM_PAD_SELECT}, {160, EM_PAD_UP}, {190, EM_PAD_UP}, {220, EM_PAD_UP}, {260, EM_PAD_CROSS}, {0, 0}};
static struct { int on, load, t, next, card_seen, card_done, presses, played; } menu;

/* The card screen of the options' Load row: the slot-0 Yes policy of
 * load_test_after_frame on the card record D_00810040 (a press, then 20
 * frames), until the screen's record leaves state 1. */
static void menu_card(int t)
{
    const uint8_t *mc = em_scene_state()->d810040;
    if (menu.card_done) return;
    if (mc[0] == 1) menu.card_seen = 1;
    if (!menu.card_seen) return;
    if (mc[0] != 1) {
        menu.card_done = 1;
        printf("reload: the options' card screen ends at engine frame %u (card %u %u %u %u, result +16 %u) after "
               "%d presses\n", em_frame_counter(), mc[0], mc[1], mc[2], mc[3], mc[0x16], menu.presses);
        return;
    }
    if (t < menu.next || em_frame_transition()->substate != 0) return;
    uint16_t b = 0;
    if (mc[1] == 2 && mc[2] == 0) b = mc[0xA] > 0 ? EM_PAD_UP : EM_PAD_CROSS;
    else if (mc[1] == 2 && mc[2] == 1 && mc[3] == 1) b = mc[9] == 0 ? EM_PAD_LEFT : EM_PAD_CROSS;
    if (!b) return;
    em_input_set_test_buttons(b);
    menu.next = t + 20;
    ++menu.presses;
    printf("reload: card press %04X at engine frame %u (card %u %u %u %u yes %u cur %u)\n", b, em_frame_counter(),
           mc[0], mc[1], mc[2], mc[3], mc[9], mc[0xA]);
}

/* EM_START_AT_RELOAD_PLAY for the options' Load row (default 120 frames). */
static int menu_play(void)
{
    const char *v = getenv("EM_START_AT_RELOAD_PLAY");
    return v && atoi(v) > 0 ? atoi(v) : 120;
}

static void menu_tick(void)
{
    if (!menu.on || lt.phase != 6 || rl.stage != 0) return;
    if (sv.on && !sv.done) return;      /* EM_START_AT_SAVE: the Quit after the save */
    const int t = menu.t++;
    if (t != menu.next - 19) em_input_set_test_buttons(0);   /* a card press is held two frames */
    if (menu.load && t > 300) menu_card(t);
    if (menu.load && menu.card_done && load_test_task_byte(EM_SCENE_TASK_09) == 1 &&
        load_test_task_byte(EM_SCENE_TASK_0B) == 1 && ++menu.played >= menu_play()) {
        const EmSceneState *sc = em_scene_state();
        printf("reload: PASS (the options' Load row: slot 0 read, the area read, %d frames of play in area %02X %02X "
               "%02X at (%.2f,%.2f,%.2f), health %.1f)\n", menu_play(), sc->d810700, sc->d810701, sc->d810702, g.pos[0], g.pos[1],
               g.pos[2], sc->d810858);
        menu.on = 0;
        em_frame_request_quit();
        return;
    }
    if (menu.load && t > 6000) {
        fail("reload: the options' Load row did not return to play within 6000 frames");
        return;
    }
    if (t >= 250 && t % 100 == 0) {
        const EmSceneState *sc = em_scene_state();
        const uint8_t *mc = sc->d810040;
        printf("reload: menu frame %d: task +8 %u +9 %u +B %u, card %u %u %u %u yes %u cur %u, area %02X %02X %02X, "
               "busy %u at (%.2f,%.2f,%.2f)\n", t, load_test_task_byte(EM_SCENE_TASK_08),
               load_test_task_byte(EM_SCENE_TASK_09), load_test_task_byte(EM_SCENE_TASK_0B), mc[0], mc[1], mc[2],
               mc[3], mc[9], mc[0xA], sc->d810700, sc->d810701, sc->d810702, (unsigned)sc->d275BD8, g.pos[0],
               g.pos[1], g.pos[2]);
    }
    for (int i = 0;; ++i) {
        const int f = menu.load ? k_menu_load[i].f : k_menu_quit[i].f;
        if (!f) break;
        if (t == f || t == f + 1) {
            em_input_set_test_buttons(menu.load ? k_menu_load[i].buttons : k_menu_quit[i].buttons);
            if (t == f)
                printf("reload: menu press %04X at engine frame %u (frame %d from control)\n",
                       menu.load ? k_menu_load[i].buttons : k_menu_quit[i].buttons, em_frame_counter(), t);
        }
    }
}

/* EM_RELOAD_TRACE=<file> (comparison only, lane FIN-A2's captures with
 * EM_START_AT_RELOAD / EM_START_AT_MENU; tools/fina2_compare.py): one JSON
 * line per engine frame at its very end, what the original capture's tick
 * table samples at the next loop top: the fixture's phases, the title's
 * state, the game task record slot 0 (+8..+0x1F), the card record
 * D_00810040, the transition D_0028A9A0, the player's +0 / +4 / +5, the
 * position, health D_00810858, the pending damage +0x224, the rand() word,
 * 0x70003B8D, the area bytes, the pad word D_00810E70 and the frame index
 * D_00810E80, the world clock 0x70003B68 and the frame counter D_00810750,
 * the camera block D_008101E0..4F and the eye / target D_008105D0..EF;
 * and the whole progress block at each control in a loaded area (and at
 * EM_RELOAD_TRACE_BLOCKS' frames). */
static void reload_trace_frame(void)
{
    static FILE *tf;
    static int opened, last_phase;
    if (!opened) {
        const char *path = getenv("EM_RELOAD_TRACE");
        opened = 1;
        tf = path && *path ? fopen(path, "w") : NULL;
    }
    if (!tf) return;
    const EmSceneState *sc = em_scene_state();
    const EmPlayerLiveActor *a = player_states_actor();
    unsigned major = 0, sub = 0;
    em_frontend_title_state(&major, &sub);
    uint16_t e80 = 0, e88 = 0;
    em_frame_loop_top(&e80, &e88, NULL);
    /* EM_RELOAD_SEED2=<hex> (comparison only): the rand() state at the
     * second control (a LOAD GAME after a death or the options' Quit / Load
     * does not reseed rand(), so the loaded game's stream depends on how
     * many frames the title and the load took, which the port's host-speed
     * disc shortens): set at the end of the second load's placement frame
     * (task +8 3, +0xB 1, 0x70003B8D clear: 001B07C0(0); the player's +0 /
     * +4 are still 0 there, FINISH_LINE.md C02), the original capture's word
     * on its row before control, so the first stage's draws use it. */
    static int controls, was_control, seeded;   /* seeded once, in the reload (EM_START_AT_SAVE: not after its prompts) */
    const int is_control = sc->spad3B8D == 0 && load_test_task_byte(EM_SCENE_TASK_08) == 3 &&
                           load_test_task_byte(EM_SCENE_TASK_0B) == 1 && a;
    if (is_control && !was_control && ++controls >= 2 && rl.stage == 3 && !seeded && getenv("EM_RELOAD_SEED2")) {
        seeded = 1;
        em_random_seed((uint32_t)strtoul(getenv("EM_RELOAD_SEED2"), NULL, 16));
        printf("reload: EM_RELOAD_SEED2: rand() state %08x at engine frame %u (comparison only)\n",
               (unsigned)em_random_peek(), em_frame_counter());
    }
    was_control = is_control;
    fprintf(tf, "{\"e\": %u, \"ph\": %d, \"rs\": %d, \"mt\": %d, \"tm\": %u, \"tsub\": %u, \"task\": \"",
            em_frame_counter(), lt.phase, rl.stage, menu.t, major, sub);
    for (unsigned o = EM_SCENE_TASK_FIRST; o < EM_SCENE_TASK_END; ++o) fprintf(tf, "%02x", load_test_task_byte(o));
    fputs("\", \"mc\": \"", tf);
    for (unsigned i = 0; i < 0x18; ++i) fprintf(tf, "%02x", sc->d810040[i]);
    fprintf(tf, "\", \"fd\": [%d, %d], ", em_frame_transition()->substate, em_frame_transition()->level);
    if (a) fprintf(tf, "\"pl\": [%u, %u, %u], ", em_live_u8(a, 0), em_live_u8(a, 4), em_live_u8(a, 5));
    /* lane FIN-CAPS round 10 (K3): during HEALING's count-up the original's D_00810858 is the counted
     * value (the port keeps it apart until the commit: em_status_pages_live_counted_health) */
    float hp = sc->d810858;
    {
        EmStatusRuntime *rt = em_area11_interaction_host_status();
        EmStatusPagesLive *pages = rt ? em_status_runtime_pages(rt) : NULL;
        float counted;
        if (rt && em_status_runtime_counted_health(rt, &counted)) hp = counted;
        else if (pages && em_status_pages_live_counted_health(pages, &counted)) hp = counted;
    }
    fprintf(tf, "\"pos\": [%.5f, %.5f, %.5f], \"hp\": %.3f, \"pend\": %.3f, \"rand\": %u, \"s8d\": %u, "
            "\"area\": [%u, %u, %u], \"pad\": %u, \"e80\": %u, \"clk\": %d, \"wfc\": %d", g.pos[0], g.pos[1],
            g.pos[2], hp, g.pd_pend_hp, (unsigned)em_random_peek(), sc->spad3B8D, sc->d810700, sc->d810701,
            sc->d810702, (unsigned)sc->d810E70, e80, (int)sc->spad3B68, (int)sc->d810750);
    /* lane FIN-A04C: D_00275BD8 (a screen module's load in progress) and the status background's pulse
     * layers 1 / 2 (D_002655A0 +0x28 phase, +0x2C timer, +0x48, +0x4C), as the capture's 'bd8' column and
     * a CREATURES_WATCHW over D_002655A0 read them */
    {
        EmStatusBackground bg;
        em_status_background_live_state(&bg);
        fprintf(tf, ", \"bd8\": %u, \"bg\": [%.2f, %d, %.2f, %d]", sc->d275BD8, bg.layer[1].phase,
                (int)bg.layer[1].timer, bg.layer[2].phase, (int)bg.layer[2].timer);
    }
    /* lane FIN-CAPS round 4 (the sights, K4 / K5): the live camera's block D_008101E0..D_0081024F (the action
     * and state bytes E0..E7, the zoom word D_00810248) and the eye / target D_008105D0..D_008105EF, as
     * tools/creatures_capture.py's 'cam' and 'eye' columns; a row without the live camera has no "cam" */
    if (em_camera_live_bound()) {
        const uint8_t *blk = em_camera_live_bytes(0x008101E0u, 0x70u);
        const uint8_t *eye = em_camera_live_bytes(0x008105D0u, 0x20u);
        if (blk && eye) {
            fputs(", \"cam\": \"", tf);
            for (unsigned i = 0; i < 0x70u; ++i) fprintf(tf, "%02x", blk[i]);
            fputs("\", \"eye\": \"", tf);
            for (unsigned i = 0; i < 0x20u; ++i) fprintf(tf, "%02x", eye[i]);
            fputc('"', tf);
        }
    }
    fputs("}\n", tf);
    /* EM_RELOAD_HOLD=<EM_PAD_* word, hex> (comparison only): hold that pad from
     * the first card screen's end (lt.phase 3) until 300 frames after the
     * first control, so the first moving frame after a LOAD GAME can be
     * compared with the original's. */
    static int hold_word = -1, hold_after;
    if (hold_word < 0) {
        const char *v = getenv("EM_RELOAD_HOLD");
        hold_word = v ? (int)strtol(v, NULL, 16) : 0;
    }
    if (hold_word && hold_after < 300) {
        if (lt.phase >= 6 || (lt.phase == 5 && last_phase >= 5)) ++hold_after;
        em_input_set_test_buttons(lt.phase >= 3 && hold_after < 300 ? (uint16_t)hold_word : 0);
    }
    /* EM_RELOAD_TRACE_BLOCKS=<n>,... (comparison only, tools/beat_card_proof.py): the progress block also
     * at the end of the n-th frame after the first control (+8 3, +B 1, 0x70003B8D clear, the player's +4
     * 1): a card run's beat ends, against the original's capture. Counted in trace rows, so a game over's
     * counter reset or a load's length does not move them. */
    static unsigned at_rows[256], at_count, rows_after;
    static int at_parsed, at_control;
    if (!at_parsed) {
        at_parsed = 1;
        const char *v = getenv("EM_RELOAD_TRACE_BLOCKS");
        for (char *end; v && *v && at_count < 256u; v = *end ? end + 1 : end) {
            at_rows[at_count++] = (unsigned)strtoul(v, &end, 10);
            if (end == v) break;
        }
    }
    int at_frame = 0;
    if (at_count) {
        if (!at_control && is_control && em_live_u8(a, 4) == 1) at_control = 1;
        else if (at_control) ++rows_after;
        for (unsigned i = 0; at_control && i < at_count; ++i) at_frame |= at_rows[i] == rows_after;
    }
    if ((lt.phase >= 5 && last_phase == 4) || at_frame) {
        const uint8_t *b = em_scene_progress_at((EmSceneState *)sc, 0x00810700u, 0x640u);
        fprintf(tf, "{\"block_at\": %u, \"block\": \"", em_frame_counter());
        for (unsigned i = 0; b && i < 0x640u; ++i) fprintf(tf, "%02x", b[i]);
        fputs("\"}\n", tf);
    }
    last_phase = lt.phase;
    fflush(tf);
}

/* EM_START_AT_SAVE=<x>,<y>,<z>,<rot>[,<charge>] (a test aid, never evidence; with
 * EM_START_AT_RELOAD=<n beyond reach>, EM_START_AT_MENU=quit and
 * EM_START_AT_CARD_RW; the save-terminal finder of FINISH_LINE.md C03):
 * from control in the loaded area the pad walks the player to the save
 * terminal placed at (x, y, z) with rotation rot (its overview record):
 * with <charge>, the charge D_00810CB2 is set to it first (a test aid for
 * cards whose route spent it; a save costs 4 half-units);
 * first to 16 units in front of it (when a wall stops that walk for 90
 * frames, the player is put there at y + 2: a test aid), then toward it
 * to the use place 8.8 units in
 * front (00157CE0's 001B6F00 alignment), the stick camera-relative as
 * EM_START_AT_PATH's; one-frame stick taps (every 3 frames) turn the
 * player to face it (within 0.12); then CROSS (Use). Its prompts are answered by a
 * closed-loop policy on a key of the screen state (the game task record,
 * the card record D_00810040, D_008106B0.., 0x70003B8D, the fade): when
 * the key (with the message block's mode, phase and record) has held 30
 * frames, a Yes / No prompt (mode 4, phase 1: its cursor starts on No)
 * gets LEFT, then CROSS, any other held screen CROSS; a screen a press did
 * not change gets the next of the round LEFT, CROSS, TRIANGLE, CIRCLE
 * (back in play with no card screen, as when a neighbour such as a
 * recharger took the Use, the terminal is used again);
 * on the card screen (D_00810040 +0 == 1) the slot-0 Yes policy of
 * load_test_after_frame (UP to slot 0, CROSS, LEFT to Yes, CROSS, CROSS
 * on "complete"). Once the card screen has ended and control has held 60
 * frames, EM_START_AT_MENU's Quit runs (its frames counted from then) and
 * the reload steps load slot 0 again. Every pad change prints a "save: pad"
 * line with the frame from control (tools/fina3_capture.py replays the
 * walk's lines on the original). */

static void save_pad_filter(EmPadState *pad, void *user)
{
    (void)user;
    pad->buttons = sv.buttons | em_input_test_buttons();
    pad->lx = ((int)sv.lx - 128) / 128.0f;
    pad->ly = ((int)sv.ly - 128) / 128.0f;
    pad->rx = pad->ry = 0.0f;
}

static void save_set_pad(uint16_t buttons, float lx, float ly)
{
    int bx = 0x80 + (int)(lx * 128.0f), by = 0x80 + (int)(ly * 128.0f);
    bx = bx < 0 ? 0 : bx > 255 ? 255 : bx;
    by = by < 0 ? 0 : by > 255 ? 255 : by;
    if (buttons != sv.buttons || bx != sv.lx || by != sv.ly)
        printf("save: pad %d %04X %02X %02X (engine frame %u)\n", sv.t, buttons, bx, by, em_frame_counter());
    sv.buttons = buttons;
    sv.lx = (uint8_t)bx;
    sv.ly = (uint8_t)by;
}

/* The stick toward world (tx, tz) at magnitude m, relative to the camera's
 * forward as EM_START_AT_PATH steers (stick up = the camera's forward). */
static float save_stick_toward(float tx, float tz, float m)
{
    const float dx = tx - g.pos[0], dz = tz - g.pos[2], d = sqrtf(dx * dx + dz * dz);
    const float n = sqrtf(g.cam.fwd[0] * g.cam.fwd[0] + g.cam.fwd[2] * g.cam.fwd[2]);
    if (d < 1e-4f || n < 1e-4f) {
        save_set_pad(0, 0.0f, 0.0f);
        return d;
    }
    const float wx = dx / d, wz = dz / d, fx = g.cam.fwd[0] / n, fz = g.cam.fwd[2] / n;
    save_set_pad(0, m * (-wx * fz + wz * fx), -m * (wx * fx + wz * fz));
    return d;
}

static unsigned save_key(uint8_t *out)
{
    EmSceneState *sc = (EmSceneState *)em_scene_state();
    unsigned n = 0;
    for (unsigned i = 0; i < EM_TASK_USER_BYTES; ++i) out[n++] = load_test_task_byte(8 + i);
    memcpy(out + n, sc->d810040, 0x18);
    n += 0x18;
    memcpy(out + n, em_scene_req_at(sc, 0x008106B0u), 0x10);
    n += 0x10;
    out[n++] = sc->spad3B8D;
    out[n++] = (uint8_t)em_frame_transition()->substate;
    const EmMessageBlock *mb = em_message_live_block();
    if (mb) {
        out[n++] = (uint8_t)mb->mode;
        out[n++] = (uint8_t)mb->phase;
        out[n++] = (uint8_t)mb->loaded;
        out[n++] = (uint8_t)mb->record;
        out[n++] = (uint8_t)mb->status;
    }
    return n;
}

static int save_control(void)
{
    const EmSceneState *sc = em_scene_state();
    const EmPlayerLiveActor *a = player_states_actor();
    return a && sc->spad3B8D == 0 && em_live_u8(a, 4) == 1 && load_test_task_byte(EM_SCENE_TASK_08) == 3 &&
           load_test_task_byte(EM_SCENE_TASK_0B) == 1 && !em_game_player_interact_busy();
}

static void save_tick(void)
{
    if (!sv.on || sv.done || lt.phase != 6 || rl.stage != 0) return;
    const int t = sv.t++;
    EmSceneState *sc = (EmSceneState *)em_scene_state();
    const float fx = sinf(sv.rot), fz = cosf(sv.rot);
    if (t == 0) {
        uint8_t *cb = em_scene_progress_at(sc, 0x00810CB2u, 2);
        if (cb && sv.charge >= 0) {     /* a test aid: a card whose route left no charge */
            printf("save: test aid: the charge D_00810CB2 %d -> %d\n", (int16_t)(cb[0] | cb[1] << 8), sv.charge);
            cb[0] = (uint8_t)sv.charge;
            cb[1] = (uint8_t)(sv.charge >> 8);
        }
        em_input_set_filter(save_pad_filter, NULL);
        printf("save: start at (%.3f,%.3f,%.3f) in area %02X %02X %02X, the terminal at (%.2f,%.2f) rot %.5f, "
               "charge %d\n", g.pos[0], g.pos[1], g.pos[2], sc->d810700, sc->d810701, sc->d810702, sv.x, sv.z, sv.rot,
               cb ? (int)(int16_t)(cb[0] | cb[1] << 8) : -1);
        sv.use_d = 8.8f;
        sv.last_x = g.pos[0];
        sv.last_z = g.pos[2];
    }
    if (sv.stage <= 1) {                     /* the walk: 16 units out, then the use place */
        const float d = sv.stage == 0 ? 16.0f : sv.use_d;
        const float tx = sv.x + d * fx, tz = sv.z + d * fz;
        const float dx = tx - g.pos[0], dz = tz - g.pos[2], dist = sqrtf(dx * dx + dz * dz);
        /* The near approach ends at the place or where the terminal's own
         * body stops the walk (within 4 units, 20 frames without 0.3 of
         * movement: route_capture's stuck_ok approach). */
        int blocked = 0;
        if (sv.stage == 1 && dist < 4.0f && t - sv.stuck_t >= 20) {
            const float mx = g.pos[0] - sv.last_x, mz = g.pos[2] - sv.last_z;
            blocked = mx * mx + mz * mz < 0.09f;
            sv.stuck_t = t;
            sv.last_x = g.pos[0];
            sv.last_z = g.pos[2];
        }
        if (blocked || dist < (sv.stage == 0 ? 1.5f : 0.4f)) {
            save_set_pad(0, 0.0f, 0.0f);
            if (sv.stage == 0) {
                sv.stage = 1;
            } else {
                sv.stage = 5;
                sv.stable = 0;
                printf("save: at the use place (%.3f,%.3f,%.3f) heading %.4f at frame %d\n", g.pos[0], g.pos[1],
                       g.pos[2], g.yaw, t);
            }
            return;
        }
        save_stick_toward(tx, tz, dist > 6.0f ? 1.0f : 0.5f);
        if (t >= 150 && t - sv.stuck_t >= 90) {     /* the loaded game's placement hold first */
            const float mx = g.pos[0] - sv.last_x, mz = g.pos[2] - sv.last_z;
            if (mx * mx + mz * mz < 1.0f) {
                /* A wall between the card's place and the terminal: the
                 * player is put at the 16-unit place (a test aid; the walk
                 * toward the terminal then runs as before). */
                EmPlayerLiveActor *pa = player_states_actor_mut();
                if (sv.stage != 0 || sv.tries++ || !pa) {
                    fprintf(stderr, "save: FAIL: the walk is stuck at (%.3f,%.3f,%.3f) %0.1f from its target "
                            "(stage %d)\n", g.pos[0], g.pos[1], g.pos[2], dist, sv.stage);
                    fail("save: the walk to the terminal is stuck");
                    return;
                }
                printf("save: test aid: the walk is stuck at (%.3f,%.3f,%.3f); the player is put at (%.3f,%.3f,%.3f) "
                       "at frame %d, engine frame %u\n", g.pos[0], g.pos[1], g.pos[2], tx, sv.y + 2.0f, tz, t,
                       em_frame_counter());
                g.pos[0] = tx;
                g.pos[1] = sv.y + 2.0f;
                g.pos[2] = tz;
                memcpy(pa->bytes + 0xB0, g.pos, 12);
            }
            sv.stuck_t = t;
            sv.last_x = g.pos[0];
            sv.last_z = g.pos[2];
        }
        if (t > 3000) fail("save: the walk took 3000 frames");
        return;
    }
    if (sv.stage == 5) {                     /* face the terminal: one-frame stick taps (route_capture face) */
        const float want = atan2f(sv.x - g.pos[0], sv.z - g.pos[2]);
        float diff = want - g.yaw;
        while (diff > 3.14159265f) diff -= 6.2831853f;
        while (diff < -3.14159265f) diff += 6.2831853f;
        if (sv.stable % 3 == 0 && fabsf(diff) > 0.12f && sv.stable < 120) {
            save_stick_toward(g.pos[0] + 100.0f * sinf(want), g.pos[2] + 100.0f * cosf(want), 0.6f);
        } else {
            save_set_pad(0, 0.0f, 0.0f);
            if (fabsf(diff) <= 0.12f || sv.stable >= 120) {
                printf("save: facing the terminal (heading %.4f, wanted %.4f) at (%.3f,%.3f,%.3f), frame %d\n",
                       g.yaw, want, g.pos[0], g.pos[1], g.pos[2], t);
                sv.stage = 2;
                sv.stable = 0;
                return;
            }
        }
        ++sv.stable;
        return;
    }
    if (sv.stage == 2) {                     /* settle 20 frames, then Use (CROSS, 2 frames) */
        if (++sv.stable == 20 || sv.stable == 21) {
            save_set_pad(EM_PAD_CROSS, 0.0f, 0.0f);
            if (sv.stable == 20) printf("save: Use (CROSS) at frame %d, engine frame %u\n", t, em_frame_counter());
            return;
        }
        save_set_pad(0, 0.0f, 0.0f);
        if (sv.stable > 21 && !save_control()) {
            sv.stage = 3;
            sv.stable = 0;
            sv.use_frame = em_frame_counter();
            printf("save: the terminal took the Use at engine frame %u, frame %d (3B8D %u)\n", sv.use_frame, t,
                   sc->spad3B8D);
            save_key(sv.key);
        } else if (sv.stable > 60) {
            if (++sv.uses > 4) {
                fail("save: the terminal did not take the Use");
                return;
            }
            sv.use_d -= 1.0f;
            sv.stage = 1;
            sv.stable = 0;
            printf("save: no reaction; the use place %.1f units out\n", sv.use_d);
        }
        return;
    }
    /* stage 3: the prompts, the card screen, the return to control */
    const uint8_t *mc = sc->d810040;
    if (mc[0] == 1 && !sv.card_seen) {
        sv.card_seen = 1;
        sv.card_frame = em_frame_counter();
        printf("save: the card screen up at engine frame %u (card %u %u %u %u mode %u)\n", sv.card_frame, mc[0], mc[1],
               mc[2], mc[3], mc[0x14]);
    }
    if (sv.card_seen && !sv.card_done && mc[0] != 1) {
        sv.card_done = 1;
        printf("save: the card screen ends at engine frame %u (card %u %u %u %u result +16 %u) after %d presses\n",
               em_frame_counter(), mc[0], mc[1], mc[2], mc[3], mc[0x16], sv.presses);
    }
    if (sv.buttons) {                        /* a press: two frames */
        if (++sv.stable >= 2) {
            save_set_pad(0, 0.0f, 0.0f);
            sv.stable = 0;
            save_key(sv.key);
        }
        return;
    }
    uint8_t key[sizeof sv.key];
    const unsigned n = save_key(key);
    if (memcmp(key, sv.key, n) != 0) {
        memcpy(sv.key, key, n);
        sv.stable = 0;
        ++sv.presses_key;
        if (getenv("EM_SAVE_VERBOSE")) {
            printf("save: key %d", t);
            for (unsigned i = 0; i < n; ++i) printf(i % 0x18 ? "%02X" : " %02X", key[i]);
            printf("\n");
        }
    }
    if (sv.card_done && save_control()) {
        if (++sv.ctl >= 60) {
            sv.done = 1;
            const uint8_t *pose = em_scene_progress_at(sc, 0x00810710u, 0x20);
            printf("save: done at engine frame %u (frame %d): control at (%.3f,%.3f,%.3f), the pose saved "
                   "(%.3f,%.3f,%.3f) heading %.5f; the options' Quit follows\n", em_frame_counter(), t, g.pos[0],
                   g.pos[1], g.pos[2], pose ? load_test_f32(pose) : -1.0f, pose ? load_test_f32(pose + 4) : -1.0f,
                   pose ? load_test_f32(pose + 8) : -1.0f, pose ? load_test_f32(pose + 0x14) : -1.0f);
            em_input_set_filter(NULL, NULL);
        }
        return;
    }
    sv.ctl = 0;
    if (++sv.stable < 30) return;
    uint16_t b = 0;
    if (mc[0] == 1) {
        const uint8_t screen = mc[1], step = mc[2], st3 = mc[3], yes = mc[9], cur = mc[0xA];
        if ((screen == 2 || screen == 4) && step == 0) b = cur > 0 ? EM_PAD_UP : EM_PAD_CROSS;
        else if (screen == 2 && step == 1 && st3 == 1) b = yes == 0 ? EM_PAD_LEFT : EM_PAD_CROSS;
        else if (screen == 4 && step == 1 && st3 == 1) b = EM_PAD_CROSS;
        else if (sv.stable < 400) return;
        else b = EM_PAD_CROSS;
    } else {
        /* A Yes / No prompt (the message block in mode 4, phase 1: the
         * BATTERY page's confirmation, its cursor on No): LEFT, then CROSS;
         * any other held screen: CROSS. Back in play with no card screen
         * is a refusal (the charge, or the prompt answered No). */
        const EmMessageBlock *mb = em_message_live_block();
        const int prompt = mb && mb->mode == 4 && mb->phase == 1;
        if (save_control() && !sv.card_seen) {
            /* Something else took the Use (a neighbour, a DATABASE page):
             * Use the terminal again, three times at most. */
            if (++sv.reuses > 3) {
                fail("save: back in play without the card screen");
                return;
            }
            printf("save: back in play without the card screen at frame %d; Use again\n", t);
            sv.stage = 2;
            sv.stable = 0;
            return;
        }
        /* A screen the press did not change gets the next of the round
         * (a DATABASE page, request 3, closes on neither LEFT nor CROSS);
         * the round starts again when the screen moves. */
        static const uint16_t round[4] = {EM_PAD_LEFT, EM_PAD_CROSS, EM_PAD_TRIANGLE, EM_PAD_CIRCLE};
        if (sv.round_key != sv.presses_key) sv.round = 0;
        if (!prompt && sv.round == 0) sv.round = 1;
        b = round[sv.round & 3];
        sv.round = (sv.round + 1) & 3;
        if (sv.round == 0) sv.round = prompt ? 0 : 1;
        sv.round_key = sv.presses_key;
    }
    if (++sv.presses > 60) {
        fail("save: the prompts did not end within 60 presses");
        return;
    }
    printf("save: press %04X at frame %d, engine frame %u (card %u %u %u %u yes %u cur %u, 3B8D %u)\n", b, t,
           em_frame_counter(), mc[0], mc[1], mc[2], mc[3], mc[9], mc[0xA], sc->spad3B8D);
    save_set_pad(b, 0.0f, 0.0f);
    sv.stable = 0;
    if (t > 20000) fail("save: no return to control within 20000 frames");
}

void em_frontend_start_at_after_tasks(void)
{
    if (f.start_at && lt.phase == 6) em_start_at_frame_tail();
    reload_trace_frame();
    save_tick();
    menu_tick();
    if (f.reload && rl.stage >= 1 && rl.stage < 4 && ++rl.wall > 20000)
        fail("reload: no loaded game's control within 20000 frames of the kill");
    if (!start_at_end_pending) return;
    start_at_end_pending = 0;
    if (!f.start_at || lt.phase != 6) return;
    em_start_at_trace_position(g.pos, g.yaw);
    if (em_start_at_pad_frame(em_frame_counter(), NULL, g.cam.fwd, NULL, 1) == 1)
        start_at_pad_end();
    else
        start_at_pad_mark();
}

void em_frontend_load_test_before_frame(void)
{
    start_at_pad_stepped = 1;
    /* EM_START_AT_PATH follows the path only while the player has control
     * (0x70003B8D clear): a scripted stretch moves the player itself, so
     * the clock does not wait on the recorded position there. */
    const int path_control = f.start_at && lt.phase == 6 && ((const EmSceneState *)em_scene_state())->spad3B8D == 0;
    if (f.start_at && lt.phase == 6) em_start_at_trace_position(g.pos, g.yaw);
    float start_at_heading = 0.0f;
    const EmPlayerLiveActor *start_at_actor = player_states_actor();
    if (start_at_actor) memcpy(&start_at_heading, start_at_actor->bytes + 0xC4, 4);
    const int pad_step = f.start_at && lt.phase == 6 ?
                         em_start_at_pad_frame(em_frame_counter(), path_control ? g.pos : NULL, g.cam.fwd,
                                               start_at_actor ? &start_at_heading : NULL, 0) : 0;
    if (pad_step == 1)
        start_at_pad_end();
    else if (pad_step == 0 && f.start_at && lt.phase == 6)
        start_at_pad_mark();
    if (f.start_at && lt.phase == 6 && pad_step == 0 && em_start_at_pad_progress(em_frame_counter())) {
        /* EM_START_AT_PAD's progress line every 300 frames: where the player
         * is and the AREA01 revisit's story bytes (D_008107DF event stage,
         * D_008107E0 bridge counter, D_0081075F, D_00810760). */
        EmSceneState *sc = (EmSceneState *)em_scene_state();
        const uint8_t *df = em_scene_progress_at(sc, 0x008107DFu, 2);
        const uint8_t *e5f = em_scene_progress_at(sc, 0x0081075Fu, 2);
        printf("%s: pad frame %d at (%.2f,%.2f,%.2f) area %02X %02X 3B8D %u DF %02X E0 %02X 75F %02X 760 %02X "
               "health %.1f infection %.1f latch %d\n",
               load_prefix(), em_start_at_pad_clock(), g.pos[0], g.pos[1], g.pos[2], sc->d810700,
               sc->d810701, sc->spad3B8D, df ? df[0] : 0xEEu, df ? df[1] : 0xEEu, e5f ? e5f[0] : 0xEEu,
               e5f ? e5f[1] : 0xEEu, sc->d810858, sc->d81085C, g.pd_infected);
        fflush(stdout);
    }
    if (f.reload && lt.phase == 6) reload_world_tick();
    if (!load_drive() || f.failed || lt.phase < 3 || lt.phase > 5) return;
    const EmSceneState *sc = em_scene_state();
    const EmPlayerLiveActor *a = player_states_actor();
    const int report = load_report();
    /* The title load test keeps its pad driven (and zero) to the end;
     * EM_START_AT released it at the handoff. */
    if (report && !f.start_at) load_test_pad(0);
    if (lt.phase == 3) {
        if (sc->d275BE0 == 0 && load_test_task_byte(EM_SCENE_TASK_08) == 3 &&
            load_test_task_byte(EM_SCENE_TASK_09) == 1 && a) {
            /* 001B07C0(0) with D_00275BE0 == 1 placed the player from the
             * load pose D_00810710 / 720 and 001B0460 cleared it. */
            const uint8_t *pose = em_scene_progress_at((EmSceneState *)sc, 0x00810710u, 0x20);
            lt.placed_counter = em_frame_counter();
            lt.phase = 4;
            printf("%s: placed at engine frame %u in area %02X %02X %02X at (%.3f,%.5f,%.3f) "
                   "heading %.5f, the load pose (%.3f,%.5f,%.3f) heading %.5f, health %.1f\n",
                   load_prefix(), lt.placed_counter, sc->d810700, sc->d810701, sc->d810702, g.pos[0], g.pos[1], g.pos[2], g.yaw,
                   pose ? load_test_f32(pose) : -1.0f,
                   pose ? load_test_f32(pose + 4) : -1.0f, pose ? load_test_f32(pose + 8) : -1.0f,
                   pose ? load_test_f32(pose + 0x14) : -1.0f, sc->d810858);
            if (report) load_test_block("placed");
        } else if (++lt.ticks > 6000) {
            if (report) load_test_fail("no placement in the loaded area");
            else start_at_give_up("no placement in the loaded area");
        }
        return;
    }
    if (lt.phase == 4) {
        if (sc->spad3B8D == 0 && !player_pose_owned() && !em_game_player_interact_busy() &&
            load_test_task_byte(EM_SCENE_TASK_0B) == 1 && a && em_live_u8(a, 4) == 1) {
            lt.control_counter = em_frame_counter();
            lt.phase = 5;
            lt.ticks = 0;
            printf("%s: control in the loaded area %02X at engine frame %u (%.3f,%.5f,%.3f) heading %.5f "
                   "health %.1f\n", load_prefix(), sc->d810700, lt.control_counter,
                   load_test_f32(a->bytes + 0xA0), load_test_f32(a->bytes + 0xA4), load_test_f32(a->bytes + 0xA8),
                   load_test_f32(a->bytes + 0xC4), sc->d810858);
            if (report) load_test_block("control");
            if (f.start_at && !f.reload) em_frame_set_unpaced(0);
            if (f.reload && rl.stage == 3) {
                printf("reload: control again in area %02X %02X %02X at engine frame %u, health %.1f\n",
                       sc->d810700, sc->d810701, sc->d810702, lt.control_counter, sc->d810858);
            } else if (f.start_at && !report) {
                lt.phase = 6;
                em_start_at_pad_control(lt.control_counter);
            }
        } else if (++lt.ticks > 6000) {
            if (report) load_test_fail("no control in the loaded area");
            else start_at_give_up("no control in the loaded area");
        }
        return;
    }
    if (lt.phase == 5 && f.start_at && report && !lt.handback) {
        /* EM_START_AT_TEST's handback probe: from control the probe holds
         * HANDBACK_PROBE through the test buttons (em_input_set_test_
         * buttons), ORed into the pad before the outer input layer; a
         * driven pad (em_input_set_filter) would erase it. It must reach
         * the unpacked held mask D_00810E70 (em_frame_input) within 10
         * ticks: the pad is the player's. */
        if (lt.ticks == 1) em_input_set_test_buttons(HANDBACK_PROBE);
        if (lt.ticks >= 1 && (em_frame_input()->held & HANDBACK_PROBE)) {
            em_input_set_test_buttons(0);
            lt.handback = 1;
            printf("%s: the pad is the player's after the handoff: a held %04X reached D_00810E70 at engine "
                   "frame %u\n", load_prefix(), (unsigned)HANDBACK_PROBE, em_frame_counter());
        } else if (lt.ticks > 10) {
            em_input_set_test_buttons(0);
            load_test_fail("the pad is not the player's after the handoff (a held button did not reach "
                           "D_00810E70: the driven pad is still installed)");
            return;
        }
    }
    if (lt.phase == 5 && f.reload && rl.stage == 3) {
        /* EM_START_AT_RELOAD_PLAY=<ticks> (comparison only; default 120):
         * the loaded game's play before the run quits. */
        static int play = -1;
        if (play < 0) {
            const char *v = getenv("EM_START_AT_RELOAD_PLAY");
            play = v && atoi(v) > 0 ? atoi(v) : 120;
        }
        if (++lt.ticks >= play) {
            lt.phase = 6;
            rl.stage = 4;
            if (sv.on)
                printf("reload: PASS (the save at the terminal, the options' Quit, the title, LOAD GAME into area "
                       "%02X, %d ticks of play)\n", sc->d810700, play);
            else
                printf("reload: PASS (death at engine frame %d, game over %d, the title, LOAD GAME into area %02X, "
                       "%d ticks of play)\n", rl.death_seen, rl.gameover_seen, sc->d810700, play);
            em_frame_request_quit();
        }
        return;
    }
    if (lt.phase == 5 && ++lt.ticks >= 60) {
        if (f.start_at && report && !lt.handback) {
            load_test_fail("no handback probe");
            return;
        }
        lt.phase = 6;
        printf("%s: PASS (the boot title's LOAD GAME, area %02X, control at engine frame %u)\n", load_prefix(),
               sc->d810700, lt.control_counter);
        em_frame_request_quit();
    }
}

/* The title menu's frame through the GS model (docs/FINISH_LINE.md section
 * 78): 001AC480 called 001AC7F0 this tick with the cursor byte `cursor`.
 * With the GS frame on and module 1 on the GS model, the frame's slot 1
 * takes 001AC7F0's sprites (em_title_gs) and 001AC070's tail 001D2830(3, 1)
 * selects the black clear; the transition fade appends its REF after them
 * and step V draws the list (em_sgp_kick). 1, or 0 (the overlay draws the
 * composed picture: the GPU renderer, or an install without
 * screen_modules.emsb). */
static int title_gs_frame(unsigned cursor)
{
    if (!em_title_gs_ready() || em_sgp_title_claim() != 1) return 0;
    if (em_rcl_001D2830(3, 1) < 0) {
        fail("001AC070's 001D2830(3, 1) under the title");
        return 0;
    }
    if (!em_title_gs_001AC7F0(cursor)) {
        fail("001AC7F0's packets (the title menu)");
        return 0;
    }
    return 1;
}

/* EM_TITLE_PAD=<frame>:<hex>[,...] (comparison only, with EM_GS_DUMP_AT; the
 * decomp-side capture is tools/boot_card_capture.py titlemenu): each entry
 * holds the EM_PAD_* buttons <hex> for the two frames from the first title GS
 * frame + <frame>, then releases them, as that capture presses the original's
 * pad two ticks from its D + offset. The fork's pad set before tick n is read
 * by the game's step C in tick n + 2 (measured there: a Down set before tick
 * P moves the cursor byte at loop top P + 3), so the port's step C reads the
 * press in the frames first + <frame> + 2 and + 3. Not a game feature. */
static struct {
    int n, done;
    unsigned base, have_base;
    unsigned at[8];
    uint16_t buttons[8];
} tpad;

/* Read EM_TITLE_PAD (em_frontend_install, with EM_GS_DUMP_AT only). */
static void title_pad_parse(void)
{
    const char *v = getenv("EM_TITLE_PAD");
    while (v && *v && tpad.n < 8) {
        char *end = NULL;
        const unsigned long at = strtoul(v, &end, 10);
        if (!end || *end != ':') break;
        const unsigned long b = strtoul(end + 1, &end, 16);
        tpad.at[tpad.n] = (unsigned)at;
        tpad.buttons[tpad.n++] = (uint16_t)b;
        v = end && *end == ',' ? end + 1 : NULL;
    }
    if (tpad.n) printf("startup: EM_TITLE_PAD: %d presses from the first title GS frame\n", tpad.n);
}

static void title_pad_step(int title_gs)
{
    if (!tpad.n || tpad.done) return;
    if (!tpad.have_base) {
        if (!title_gs) return;
        tpad.base = em_frame_counter();
        tpad.have_base = 1;
    }
    const unsigned next = em_frame_counter() + 1u - tpad.base;
    uint16_t b = 0;
    for (int i = 0; i < tpad.n; ++i)
        if (next == tpad.at[i] + 2u || next == tpad.at[i] + 3u) b = tpad.buttons[i];
    load_test_pad(b);
    if (next > tpad.at[tpad.n - 1] + 4u) {
        load_pad_release();
        tpad.done = 1;
    }
}

static void startup_task(void)
{
    if (em_startup_audio_tick() != 0) fail("startup audio event queue overflow");
    if (f.reinstalled && em_level_smoke_test_active()) {
        /* The level smoke's title rows (tools/level_smoke_damage.py): the
         * state after the previous frame (its fade step and the loader task
         * in slot 2 ran): 001AC070's state +8, 001AC480's sub-state +9 (the
         * menu's), the fade D_0028A9A0, the busy byte D_00275BD8 and the card
         * record D_00810040 +0, +1, +0x14, +0x15, +0x16. */
        const EmSceneState *scene = em_scene_state();
        printf("startup: title row counter %u state %u sub %u fade %d busy %u card %u %u %u %u %u\n",
               em_frame_counter(), f.flow.major, f.flow.major == 2 ? f.flow.sub : 0,
               (int)em_frame_transition()->substate, (unsigned)scene->d275BD8, scene->d810040[0],
               scene->d810040[1], scene->d810040[0x14], scene->d810040[0x15], scene->d810040[0x16]);
    }
    /* 001AC070 (and the boot's flow before it) clears the scratchpad byte
     * 0x70003B90 on entry every tick; the game task 001ACEC0 writes 2. */
    em_scene_state()->spad3B90 = 0;
    /* D_00810E74 / E70 / E50 as this frame's step C left them (the title's
     * load screen reads them), as at the start of every game-task tick. */
    em_frame_scene_input(em_scene_state());
    f.load_drawn = f.card_drawn = 0;
    if (f.card_check_serial) card_check_frame();
    if (options_test()) {
        const uint8_t *mode = em_stream_live_output_mode();
        ot.pre_fade = em_frame_transition()->substate;
        ot.pre_mono = mode ? *mode : -1;
    }
    const EmFrameInput *pad = em_frame_input();
    EmStartupInput input = {pad->held, pad->pressed,
                            em_frame_transition()->substate, 0, em_scene_state()->d275BDC,
                            em_stream_live_read_phase()};
    attract_tick(0);
    int expected_cursor = -1;
    /* The fixtures drive the boot's title only; after a death the player's
     * pad (the level smoke's driver) drives it. */
    if (f.attract_exit_seen && attract_test() && em_startup_view(&f.flow, &input).interactive) {
        /* EM_ATTRACT_DEMOS=N (default 1): quit once N demos have ended. */
        const char *n = getenv("EM_ATTRACT_DEMOS");
        f.attract_exit_seen = 0;
        printf("startup test: attract: the title is back at engine frame %u\n", em_frame_counter());
        if (++f.attract_ended >= (n && n[0] ? atoi(n) : 1)) em_frame_request_quit();
    }
    if ((f.test || f.start_at) && !attract_test() && !f.reinstalled &&
        em_startup_view(&f.flow, &input).interactive) {
        /* End-to-end fixture: exercise the rendered menu through the same
         * state-machine input boundary as the frame's unpacked pad. */
        input.held = input.pressed = 0;
        switch (f.menu_ticks) {
        case 2: input.held = input.pressed = EM_PAD_DOWN; expected_cursor = 1; break;
        case 4: input.held = input.pressed = EM_PAD_DOWN; expected_cursor = 2; break;
        case 6: input.held = input.pressed = EM_PAD_DOWN; expected_cursor = 2; break;
        case 8: input.held = input.pressed = EM_PAD_UP; expected_cursor = 1; break;
        case 10: input.held = input.pressed = EM_PAD_UP; expected_cursor = 0; break;
        case 12: input.held = input.pressed = EM_PAD_UP; expected_cursor = 0; break;
        }
        /* The CROSS at menu tick 15: the New Game movie's iteration then
         * has D_00810E80 = 1, as in the canonical fork run of the original
         * (decomp build/fork_refs/probes_1016/newgame/d0), so the field
         * relation after it is the reference recordings' (GS_EXACT.md
         * 10.4: after a movie the relation follows the parity it was
         * entered on). A player's press decides it in real play; both
         * outcomes are original. EM_STARTUP_MENU_WAIT=N (0..14) holds the
         * title N more idle ticks before the CROSS
         * (tools/test_new_game_switch.py: title routes of both field
         * parities and dwells; below the 30-tick menu test). */
        if (f.menu_ticks == 15 + f.menu_wait && new_game_test(f.test))
            input.held = input.pressed = EM_PAD_CROSS;
        /* EM_STARTUP_TEST=loadgame: Down to LOAD GAME at tick 13, its
         * CROSS at tick 15 (the boot title's load entry, state 5). */
        if (load_drive() && f.menu_ticks == 13) {
            input.held = input.pressed = EM_PAD_DOWN;
            expected_cursor = 1;
        }
        if (load_drive() && f.menu_ticks == 15 + f.load_dwell)
            input.held = input.pressed = EM_PAD_CROSS;
        /* EM_STARTUP_TEST=options: Down twice to OPTIONS, its CROSS. */
        if (options_test() && ot.phase == 0 && (f.menu_ticks == 13 || f.menu_ticks == 14)) {
            input.held = input.pressed = EM_PAD_DOWN;
            expected_cursor = f.menu_ticks == 13 ? 1 : 2;
        }
        if (options_test() && ot.phase == 0 && f.menu_ticks == 15) input.held = input.pressed = EM_PAD_CROSS;
    }
    if (f.reload && rl.stage == 2 && f.reinstalled && em_startup_view(&f.flow, &input).interactive) {
        /* After a death 001AC480 opens the menu on its second entry, LOAD
         * GAME: its CROSS at the fixture's menu tick 15. */
        input.held = input.pressed = 0;
        if (++rl.menu_ticks == 15) {
            if (em_startup_view(&f.flow, &input).cursor != 1) {
                fail("reload: the title after a death does not open on LOAD GAME");
            } else {
                input.held = input.pressed = EM_PAD_CROSS;
                rl.crossed = 1;
                rl.stage = 3;
                printf("reload: LOAD GAME's CROSS at engine frame %u\n", em_frame_counter());
            }
        }
    }
    em_startup_tick(&f.flow, &input);
    EmStartupView view = em_startup_view(&f.flow, &input);
    f.seen_screens |= 1u << view.screen;
    if (expected_cursor >= 0 && view.cursor != (unsigned)expected_cursor)
        fail("startup test: menu navigation/clamp mismatch");
    if ((int)view.screen != f.previous_screen) {
        printf("startup: screen %d, engine frame %u\n", view.screen, em_frame_counter());
        fflush(stdout);
        f.previous_screen = view.screen;
    }
    EmGfx *gfx = em_frame_gfx();
    const float black[4] = {0, 0, 0, 1};
    /* 001AC7F0 in the Original profile: its sprites into slot 1 and the
     * frame through the GS model (em_title_gs); otherwise the composed
     * picture below, through the overlay. */
    const int title_gs = view.title_drawn && title_gs_frame(view.title_cursor);
    title_dump_frame = title_gs;
    title_pad_step(title_gs);
    /* The demo's world frame draws itself (001AE5E0 / 001AE6B0). The black
     * frame is the overlay pass's bottom fill, under the backdrop quads:
     * the load screen's and the OPTIONS' 0020A7A0 background draws there
     * (an overlay rect would cover it; docs/OPTIONS.md section 4.5). A
     * title frame drawn by the GS model shows its field instead. */
    if (!f.attract_serial && !title_gs)
        em_gfx_overlay_backdrop_fill(gfx, black);
    int screen = -1;
    if (view.screen >= EM_STARTUP_SCREEN_LOGO_A && view.screen <= EM_STARTUP_SCREEN_LOGO_C)
        screen = view.screen - EM_STARTUP_SCREEN_LOGO_A;
    else if (view.screen == EM_STARTUP_SCREEN_TITLE)
        screen = 3 + (int)view.cursor;
    if (title_gs) {
        if (em_frame_transition()->substate == 0) {
            const char *names[] = {"title_0", "title_1", "title_2"};
            capture(1u << (4u + view.title_cursor), names[view.title_cursor]);
        }
    } else if (screen >= 0 && f.screens[screen]) {
        if (f.texture_screen != screen) {
            if (!em_gfx_overlay_texture_set(gfx, EM_GFX_OVERLAY_TEX_UI,
                                           f.screens[screen], SCREEN_W, SCREEN_H))
                fail("could not upload the startup screen");
            f.texture_screen = screen;
        }
        draw_texture(SCREEN_W, SCREEN_H);
        if (em_frame_transition()->substate == 0) {
            const char *names[] = {"warning", "sony", "deep_space", "title_0", "title_1", "title_2"};
            capture(1u << (screen < 3 ? screen : screen + 1), names[screen]);
        }
    }
    /* The load screen's (00225AC0) or the OPTIONS' (00200A40) draw stream
     * of this tick's call. */
    if (f.card_drawn && em_options_live_render(s_card.options, gfx) != 1)
        fail("the boot's card check screen's draw stream");
    if (f.load_drawn) {
        if (em_options_live_render(load_options(), gfx) != 1)
            fail("the load screen's draw stream");
        const uint8_t *card = em_scene_state()->d810040;
        if (card[0] == 1 && card[0x15] == 1 && em_frame_transition()->substate == 0)
            capture(1u << 10, "load_screen");   /* the slot choice, idle */
    }
    if (f.card_close) {
        f.card_close = 0;
        card_close();
    }
    if (load_drive()) load_test_after_frame();
    if (options_test() && !f.reinstalled) options_test_after_frame();
    f.interactive = view.interactive;
    f.cursor = view.cursor;
    /* The level smoke drives the title after a death with the pad (its
     * after-frame hook, as at every world frame's close-out). */
    if (f.reinstalled) em_level_smoke_test_after_frame();
    if (view.interactive && !f.reinstalled && ++f.menu_ticks == 30 && f.test && !attract_test() &&
        !options_test()) {
        unsigned required = (1u << EM_STARTUP_SCREEN_LOGO_A) |
            (1u << EM_STARTUP_SCREEN_LOGO_B) | (1u << EM_STARTUP_SCREEN_LOGO_C) |
            (1u << EM_STARTUP_SCREEN_MOVIE) | (1u << EM_STARTUP_SCREEN_TITLE);
        if ((f.seen_screens & required) != required || !f.movie_frames)
            fail("startup test: did not present every required startup stage");
        if (!f.failed) printf("startup test: PASS (logos, movie, title navigation/clamps)\n");
        em_frame_request_quit();
    }
}

/* 001ADF00's 001AB790(001AC070): the title flow again, replacing the game
 * task in slot 0 (em_task_replace_current, 001AB790's clear of the task
 * record), from 001AC070 state 0, whose D_00275BDC (now 1) opens the menu
 * with the cursor on its second entry. Under EM_NEW_GAME=1 the boot loaded
 * no title screens: they and the title sounds load here. 0, or -1. */
int em_frontend_install_001AC070(void)
{
    if (!f.installed) {
        fprintf(stderr, "startup: 001AC070 without the native frontend (EM_SKIP_STARTUP)\n");
        return -1;
    }
    if (!boot_resources()) return -1;
    em_startup_reinstall_001AC070(&f.flow);
    f.reinstalled = 1;
    if (f.reload && rl.stage <= 1) {
        /* After the kill's death, or a game over the pad chose (the
         * options' Quit, Yes: 0022B420's r == 3 runs 001AD140). */
        rl.stage = 2;
        rl.ticks = rl.menu_ticks = rl.crossed = 0;
        memset(&lt, 0, sizeof lt);
        printf("reload: the title after the game over at engine frame %u\n", em_frame_counter());
    }
    f.texture_screen = -1;
    f.previous_screen = -1;
    f.attract_serial = 0;
    f.attract_exit = 0;
    if (!em_task_replace_current(startup_task)) return -1;
    printf("startup: 001AC070 again (D_00275BDC = %u), engine frame %u\n",
           (unsigned)em_scene_state()->d275BDC, em_frame_counter());
    return 0;
}

int em_frontend_movie_select(uint8_t selector)
{
    f.movie_selector = selector;
    return 0;
}

int em_frontend_movie_selector(void) { return f.movie_selector; }

int em_frontend_movie_request(uint8_t value)
{
    if (!f.installed) {
        /* EM_SKIP_STARTUP: no frontend, so no movie pump for step M. */
        fprintf(stderr, "startup: movie request without the native frontend (EM_SKIP_STARTUP)\n");
        em_frame_request_quit();
        return -1;
    }
    if (value != 1 || f.movie_selector < 0 ||
        (size_t)f.movie_selector >= sizeof k_movies / sizeof k_movies[0] ||
        !k_movies[f.movie_selector].path || f.movie) {
        char error[128];
        snprintf(error, sizeof error, "movie request D_00821058=%u with selector %d is not exported",
                 (unsigned)value, f.movie_selector);
        fail(error);
        return -1;
    }
    begin_movie(0, 1, (unsigned)f.movie_selector);
    return f.failed ? -1 : 0;
}

void em_frontend_install(void)
{
    memset(&f, 0, sizeof f);
    f.texture_screen = f.previous_screen = -1;
    f.movie_selector = -1;
    f.installed = 1;
    f.capture_dir = getenv("EM_STARTUP_CAPTURE_DIR");
    f.test = getenv("EM_STARTUP_TEST");
    if (attract_test()) em_frame_set_frame_tail(attract_row_tail);
    else if (getenv("EM_GS_DUMP_AT")) {
        em_frame_set_frame_tail(title_dump_tail);
        title_pad_parse();
    }
    f.load_test = f.test && strcmp(f.test, "loadgame") == 0;
    /* Test input only (EM_STARTUP_TEST runs, and a replay, whose saves must
     * not reach the player's card): the host card folder for the whole run,
     * set before the boot's card check (the level smoke's dmg_load_game loads
     * a copy of a start-point card). */
    const char *play = getenv("EM_INPUT_PLAY");
    const char *card = f.test || (play && play[0]) ? getenv("EM_TEST_MEMCARD_ROOT") : NULL;
    if (card && card[0])
        em_memcard_set_root(card);
    /* Test input only, as EM_TEST_MEMCARD_ROOT: EM_TEST_CARD_FRESH=N, the
     * host card answers as the fork's fresh, unformatted cards do until the
     * counter 0x70003B64 reaches N (1: the whole run), for a take played on
     * them (tools/watch_takes.py; docs/SAVE_GAME.md section 6.2). */
    const char *fresh = f.test || (play && play[0]) ? getenv("EM_TEST_CARD_FRESH") : NULL;
    if (fresh && fresh[0])
        em_memcard_set_fresh((uint32_t)strtoul(fresh, NULL, 0), em_frame_counter);
    /* Test input only, as EM_TEST_MEMCARD_ROOT: EM_TEST_CARD_OUT=1 both
     * cards out from the boot, EM_TEST_CARD_FREE_KIB=N the host free space
     * (em_memcard_set_test_out / _free_kib; the card check's screens). */
    const char *out = f.test ? getenv("EM_TEST_CARD_OUT") : NULL;
    if (out && out[0] == '1') em_memcard_set_test_out(1);
    const char *kib = f.test ? getenv("EM_TEST_CARD_FREE_KIB") : NULL;
    if (kib && kib[0]) em_memcard_set_test_free_kib((int32_t)strtol(kib, NULL, 0));
    /* EM_START_AT=<name> (em_start_at.h, checked at launch): the start-point
     * card, read-only, for the whole run; the boot runs unpaced to the
     * loaded area's control. */
    if (em_start_at_name()) {
        f.start_at = 1;
        em_frame_set_frame_tail(em_frontend_start_at_after_tasks);
        /* EM_START_AT_CARD_RW=<folder> (comparison only): a copy of the
         * start-point card the caller made, served read-write, so a save
         * the run makes (the ending's clear save, chain g21) lands there. */
        const char *rw = getenv("EM_START_AT_CARD_RW");
        em_memcard_set_root(rw && rw[0] ? rw : em_start_at_card_root());
        em_memcard_set_read_only(!(rw && rw[0]));
        em_frame_set_unpaced(1);
        const char *reload = getenv("EM_START_AT_RELOAD");
        if (reload && reload[0] && !em_start_at_report()) {
            f.reload = 1;
            rl.kill_tick = (uint32_t)strtoul(reload, NULL, 10);
            const char *m = getenv("EM_START_AT_MENU");
            if (m && (strcmp(m, "quit") == 0 || strcmp(m, "load") == 0)) {
                menu.on = 1;
                menu.load = strcmp(m, "load") == 0;
            }
            const char *save = getenv("EM_START_AT_SAVE");
            sv.charge = -1;
            if (save && sscanf(save, "%f,%f,%f,%f,%d", &sv.x, &sv.y, &sv.z, &sv.rot, &sv.charge) >= 4) sv.on = 1;
        }
    }
    const char *wait = f.test ? getenv("EM_STARTUP_MENU_WAIT") : NULL;
    f.menu_wait = wait ? (unsigned)strtoul(wait, NULL, 10) : 0;
    if (f.menu_wait > 14)
        f.menu_wait = 14;
    /* EM_START_AT_DWELL=<n> (0..14; comparison only, STARTUP.md "Guided
     * chains"): the title holds n more idle ticks before LOAD GAME's CROSS,
     * as a player's later press does. Every frame after it comes n frames
     * later, so the loaded game's frame index D_00810E80 flips when n is
     * odd: tools/guided_chain.py starts a chain in the recording's bank. */
    const char *dwell = getenv("EM_START_AT") ? getenv("EM_START_AT_DWELL") : NULL;
    f.load_dwell = dwell ? (unsigned)strtoul(dwell, NULL, 10) : 0;
    if (f.load_dwell > 14)
        f.load_dwell = 14;
    em_startup_init(&f.flow, notify, NULL);
    em_frame_set_movie_pump(movie_pump, NULL);
    em_frame_set_movie_vblank(movie_vblank, NULL);
    em_task_register(0, startup_task);
}

/* EM_NEW_GAME=1 (em_new_game_switch.h): the frontend's host services only
 * (the movie player for 001AD360 step 1), no startup task, and the title's
 * New Game handoff at once: 001AC070 state 4 with D_00275BE0 = 0, the same
 * em_game_install_new the EM_STARTUP_NEW_GAME event calls. The startup
 * flow's screens and sound sequencer never run; the boot's card check
 * does (the card server's state it leaves, em_memcard_boot_check, is game
 * state the options' load row reads). What the game state at the opening's
 * first frame owes the title is checked by tools/test_new_game_switch.py. */
void em_frontend_install_new_game(void)
{
    memset(&f, 0, sizeof f);
    f.texture_screen = f.previous_screen = -1;
    f.movie_selector = -1;
    f.installed = 1;
    f.new_game_switch = 1;
    f.switch_boot = 1;
    /* The shared audio device opens at the boot, as the frontend's boot
     * resources open it (em_startup_audio_init); the title's own sounds are
     * not loaded, since nothing after New Game plays them. */
    if (em_bgm_device_ensure(48000) != 0) {
        fail("could not open the audio device");
        return;
    }
    if (!native_storage_ready()) {
        fail("the host memory cards data/memcard/slot1, slot2 are unavailable");
        return;
    }
    /* The boot's card check, whose record D_00810040 and GetDir table the
     * title's New Game starts with: its calls back to back (the host
     * cards answer at once; 13 or 14 calls, as on the boot). */
    {
        uint32_t r = 0;
        unsigned calls = 0;
        while (r != 1 && calls < 64) {
            if (!card_binding() || card_check_call(&r) < 0) {
                fail("0022A460 (the boot's card check) faulted");
                return;
            }
            ++calls;
        }
        if (r != 1) {
            fail("0022A460 (the boot's card check) did not end in 64 calls");
            return;
        }
        card_close();       /* as the title route's binding is closed by New Game */
    }
    em_frame_set_movie_pump(movie_pump, NULL);
    em_frame_set_movie_vblank(movie_vblank, NULL);
    printf("startup: EM_NEW_GAME=1: no frontend; New Game (001AC070 state 4)\n");
    em_game_install_new();
}

void em_frontend_shutdown(void)
{
    card_close();
    em_startup_audio_stop();
    em_frame_set_movie_pump(NULL, NULL);
    em_frame_set_movie_vblank(NULL, NULL);
    if (f.movie) em_movie_close(f.movie);
    f.movie = NULL;
    for (unsigned i = 0; i < 6; ++i) {
        free(f.screens[i]);
        f.screens[i] = NULL;
    }
    em_title_gs_free();
}

int em_frontend_failed(void) { return f.failed; }

int em_frontend_title_menu(unsigned *cursor)
{
    if (cursor) *cursor = f.cursor;
    return f.installed && f.interactive && em_task_slot(0) && em_task_slot(0)->fn == startup_task;
}

void em_frontend_title_state(unsigned *state, unsigned *sub)
{
    const int held = f.installed && em_task_slot(0) && em_task_slot(0)->fn == startup_task;
    if (state) *state = held ? f.flow.major : 0;
    if (sub) *sub = held && f.flow.major == 2 ? f.flow.sub : 0;
}

const void *em_frontend_host_state(size_t *size)
{
    *size = sizeof f;
    return &f;
}

void em_frontend_service_state(int32_t out[4])
{
    out[0] = f.installed;
    out[1] = f.movie_selector;
    out[2] = f.movie != NULL;
    out[3] = f.failed;
}
