/* spawn.h - the spawn tables D_0024D650 as tools/export_spawn_table.py walks them (elf_tables.c). */
#ifndef AB_SPAWN_H
#define AB_SPAWN_H
#include "../ab.h"

#define D_0024D650 0x24D650u
#define AREAS 0x17
#define ROOM_WORDS 4

typedef struct { uint32_t addr, size; } range_t;
typedef struct {
    int have[AREAS];
    uint32_t table[AREAS];
    uint32_t rooms[AREAS][ROOM_WORDS];
    int nrooms[AREAS];
    uint32_t starts[AREAS * ROOM_WORDS];   /* sorted unique entry arrays */
    int nstarts;
    uint32_t floor;
    range_t merged[256];
    int nmerged;
} spawn_t;

void spawn_walk(ab_ctx *c, spawn_t *s);

#endif
