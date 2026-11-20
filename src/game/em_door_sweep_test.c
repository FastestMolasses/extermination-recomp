/* EM_DOOR_SWEEP (em_door_sweep_test.h): the door sweep's test aid. */
#include "game/em_door_sweep_test.h"
#include "game/em_frame.h"
#include "game/em_game_internal.h"
#include "game/em_player.h"
#include "game/em_scene_bindings.h"
#include "game/em_start_at.h"
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { ARRIVAL_LIMIT = 1800 };

static struct {
    int active, failed, passed, move;
    int area, sub, entry, settle, run;
    int phase;                 /* 0 wait for control, 1 settle, 2 wait for arrival, 3 run */
    uint32_t last, control_at, request_at, arrival_at, control2_at;
    int target_sub;
    int next_area, next_sub, next_entry, has_next;  /* EM_DOOR_SWEEP_NEXT */
} t;

static void sweep_fail(const char *reason)
{
    fprintf(stderr, "door sweep: FAIL frame=%u: %s\n", (unsigned)em_frame_counter(), reason);
    t.failed = 1;
    em_frame_request_quit();
}

static int env_int(const char *name, int fallback)
{
    const char *v = getenv(name);
    return v && *v ? atoi(v) : fallback;
}

void em_door_sweep_test_begin(void)
{
    memset(&t, 0, sizeof t);
    const char *v = getenv("EM_DOOR_SWEEP");
    if (!v || !*v || !em_start_at_name()) return;
    char kind[16] = "";
    if (sscanf(v, "%i,%i,%i,%15s", &t.area, &t.sub, &t.entry, kind) < 3) {
        fprintf(stderr, "door sweep: FAIL: EM_DOOR_SWEEP expects area,sub,entry[,move]\n");
        t.failed = 1;
        return;
    }
    t.move = strcmp(kind, "move") == 0;
    t.settle = env_int("EM_DOOR_SWEEP_SETTLE", 10);
    t.run = env_int("EM_DOOR_SWEEP_RUN", 300);
    const char *n = getenv("EM_DOOR_SWEEP_NEXT");
    t.has_next = n && sscanf(n, "%i,%i,%i", &t.next_area, &t.next_sub, &t.next_entry) == 3;
    t.active = 1;
    t.last = 0xFFFFFFFFu;
}

static int in_control(void)
{
    const EmSceneState *s = em_scene_state();
    return s->spad3B91 == 0 && s->spad3B8D == 0 && em_frame_transition()->substate == 0 &&
           em_live_u8(player_states_actor(), 4) == 1;
}

void em_door_sweep_test_after_frame(void)
{
    if (!t.active || t.failed || t.passed) return;
    const uint32_t now = em_frame_counter();
    if (now == t.last) return;
    t.last = now;
    EmSceneState *s = em_scene_state();
    const uint8_t *area = em_scene_progress_at(s, 0x00810700u, 3);
    if (!area) {sweep_fail("no area bytes");return;}
    switch (t.phase) {
    case 0:
        if (!in_control()) return;
        t.control_at = now;
        fprintf(stderr, "door sweep: control at frame %u in area %02x sub %u entry %u\n", (unsigned)now,
                area[0], area[1], area[2]);
        t.phase = 1;
        return;
    case 1: {
        if (now < t.control_at + (uint32_t)t.settle) return;
        if (t.move && (area[0] != (uint8_t)t.area || area[1] != (uint8_t)t.sub)) {
            sweep_fail("a room move must name the loaded game's area and sub");
            return;
        }
        const uint8_t *subs = em_scene_progress_at(s, 0x00810730u + (uint32_t)(t.area & 0x1F), 1);
        t.target_sub = t.move ? area[1] : (t.sub == 0xFF ? (subs ? (*subs & 0x7F) : -1) : t.sub);
        t.request_at = now;
        if (t.move) {
            if (em_scene_request_room_move_test_aid(t.entry) < 0) {sweep_fail("the room move request faulted");return;}
        } else if (em_scene_request_area_change_001B0C60(t.area, t.sub, t.entry) < 0) {
            sweep_fail("001B0C60 faulted");
            return;
        }
        fprintf(stderr, "door sweep: request %s area %02x sub %d (as %d) entry %d at frame %u (test aid)\n",
                t.move ? "room move" : "area change", t.area, t.sub, t.target_sub, t.entry, (unsigned)now);
        t.phase = 2;
        return;
    }
    case 2:
        if (s->req[EM_SCENE_REQ_B8] == 0 && area[0] == (uint8_t)t.area && area[2] == (uint8_t)t.entry &&
            (t.target_sub < 0 || area[1] == (uint8_t)t.target_sub) && now > t.request_at + 1) {
            t.arrival_at = now;
            fprintf(stderr, "door sweep: arrived area %02x sub %u entry %u at frame %u (request + %u)\n",
                    area[0], area[1], area[2], (unsigned)now, (unsigned)(now - t.request_at));
            t.phase = 3;
        } else if (now > t.request_at + ARRIVAL_LIMIT) {
            char reason[96];
            snprintf(reason, sizeof reason, "no arrival within %d frames (area %02x sub %u entry %u, B8 %u)",
                     ARRIVAL_LIMIT, area[0], area[1], area[2], s->req[EM_SCENE_REQ_B8]);
            sweep_fail(reason);
        }
        return;
    default:
        if (!t.control2_at && in_control()) {
            t.control2_at = now;
            fprintf(stderr, "door sweep: control at frame %u (arrival + %u, request + %u)\n", (unsigned)now,
                    (unsigned)(now - t.arrival_at), (unsigned)(now - t.request_at));
            if (t.has_next) {
                /* EM_DOOR_SWEEP_NEXT: the second door, from the first one's room */
                t.has_next = 0;
                t.area = t.next_area;
                t.sub = t.next_sub;
                t.entry = t.next_entry;
                t.move = 0;
                t.control_at = now;
                t.control2_at = 0;
                t.phase = 1;
                return;
            }
        }
        if (now < t.arrival_at + (uint32_t)t.run) return;
        fprintf(stderr, "door sweep: PASS area %02x sub %u entry %u ran %u frames after the arrival "
                "(control %s)\n", area[0], area[1], area[2], (unsigned)(now - t.arrival_at),
                t.control2_at ? "returned" : "not returned");
        t.passed = 1;
        em_frame_request_quit();
        return;
    }
}

void em_door_sweep_test_scene_stopped(void)
{
    if (!t.active || t.failed || t.passed) return;
    char reason[96];
    snprintf(reason, sizeof reason, "the scene coordinator faulted at %08X (code %d)",
             (unsigned)em_scene_state()->fault.address, (int)em_scene_state()->fault.code);
    sweep_fail(reason);
}

int em_door_sweep_test_failed(void)
{
    if (t.active && !t.failed && !t.passed) {
        fprintf(stderr, "door sweep: FAIL: the run ended before its verdict (phase %d)\n", t.phase);
        t.failed = 1;
    }
    return t.failed;
}
