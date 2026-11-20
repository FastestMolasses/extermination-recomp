/* EM_DOOR_SWEEP=<area>,<sub>,<entry>[,move] (lane FIN-E, docs/FINISH_LINE.md
 * L07): a TEST AID for the door sweep (tools/fine_door_sweep.py), a
 * fail-stop finder, never evidence. With EM_START_AT=<card>, after the
 * loaded game's first control (+ EM_DOOR_SWEEP_SETTLE frames, default 10)
 * it posts the request a door's commit would post and lets the original
 * chain load the destination:
 *   area change: 001B0C60(area, sub, entry), the byte-matched request
 *     (3B8D = 3, 001B0C00(4), B8 = 1, B5 / B6 / B7) that 001BC150 posts
 *     for a door id with bit 7 (sub 0xFF: D_00810730[area] & 0x7F, as a
 *     door record with rec[2] == 0 asks);
 *   room move (",move"): 3B8D = 3, 001AEDE0(4, 0), B8 = 2, B7 = entry, the
 *     bytes 001BC150 posts for a door id without bit 7 (the area and sub
 *     are the loaded game's; the first two fields must name them). No
 *     door program holds the player then, so the port's takeover
 *     bookkeeping refuses the re-placement (em_player_pose_host: "the
 *     takeover's end hook refused"): the bare room move is not a door's,
 *     and the driver posts a room move as an area change into the same
 *     area and sub instead (a reload placing the player at the entry).
 * The request is written into the scene state only; nothing else is set.
 * It then logs the arrival (the area bytes D_00810700..702 equal to the
 * destination and the request cleared), the frames from the request to
 * the arrival and to control, and quits EM_DOOR_SWEEP_RUN frames (default
 * 300) after the arrival with "door sweep: PASS" or a FAIL line (no
 * arrival within 1800 frames, another area, a scene fault).
 * EM_DOOR_SWEEP_NEXT=<area>,<sub>,<entry>: a second area change, posted
 * EM_DOOR_SWEEP_SETTLE frames after control returns in the first room. */
#ifndef EM_DOOR_SWEEP_TEST_H
#define EM_DOOR_SWEEP_TEST_H
void em_door_sweep_test_begin(void);
void em_door_sweep_test_after_frame(void);
void em_door_sweep_test_scene_stopped(void);
int em_door_sweep_test_failed(void);
#endif
