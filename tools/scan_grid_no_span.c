/* Build (port root): cc -std=c11 -O1 -ffp-contract=off -Isrc tools/scan_grid_no_span.c \
 *   src/game/em_coll_probe_original.c src/game/em_collision.c src/game/em_sdk_math_original.c \
 *   src/game/em_actor_collision.c src/game/em_actor_pool.c src/game/em_effect_original.c \
 *   src/game/em_coll_grid_hull.c -lm -o build/fing/nospan; then run it on every assets .emcl file.
 * Prints sizes and distances only. */
/* R06: can 0019DB50 / 0019D770 / 0019D330 reach the no-span path on a grid?
 * Per axis, the span of table i depends only on that axis's two keys (L low point, H high point).
 * Even i: diff = (rank0(H)+1) - helper[rank0(L)];  odd i: diff = helper'[rank1(H)] - rank1(L).
 * No-span needs diff >= n for all six. */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <math.h>
#include "game/em_collision.h"
#include "game/em_coll_probe_original.h"

static int cmpf(const void *a, const void *b){ float x=*(const float*)a,y=*(const float*)b; return x<y?-1:x>y; }

int main(int argc, char **argv)
{
    for (int a = 1; a < argc; ++a) {
        EmCollision c; EmCollProbeGrid g;
        if (em_collision_load(&c, argv[a]) != 0) { printf("%s: load fail\n", argv[a]); continue; }
        if (em_coll_probe_grid_load(&g, &c, argv[a]) != 0) { printf("%s: no grid ranks\n", argv[a]); continue; }
        const int n = (int)g.count;
        printf("%s: n=%d\n", argv[a], n); double mingap2 = 0;
        for (int ax = 0; ax < 3; ++ax) {
            /* candidate keys */
            size_t cap = (size_t)n * 12 + 8, m = 0;
            float *keys = malloc(cap * sizeof(float));
            for (int i = 0; i < n; ++i) for (int k = 0; k < 6; ++k) {
                if (k >> 1 != ax) continue;
                float v = g.verts[3 * g.words[12 * i + k] + ax];
                keys[m++] = v; keys[m++] = nextafterf(v, -INFINITY); keys[m++] = nextafterf(v, INFINITY);
            }
            keys[m++] = -1e30f; keys[m++] = 1e30f;
            qsort(keys, m, sizeof(float), cmpf);
            int min_lo_e = 1<<30, max_hi_e = -1, min_lo_o = 1<<30, max_hi_o = -1;
            const int16_t *he = g.tables + (size_t)(6 + 2*ax) * n, *ho = g.tables + (size_t)(7 + 2*ax) * n;
            EmCollProbeState s; 
            for (size_t j = 0; j < m; ++j) {
                float p[3] = {keys[j], keys[j], keys[j]};
                memset(&s, 0, sizeof s);
                if (em_coll_probe_0019F1A0(&g, &s, p, 3u << (2*ax))) { printf("rank fault\n"); return 1; }
                int r0 = s.rank[2*ax], r1 = s.rank[2*ax+1];
                int loe = he[r0], hie = r0 + 1, loo = r1, hio = ho[r1];
                if (loe < min_lo_e) min_lo_e = loe; if (hie > max_hi_e) max_hi_e = hie;
                if (loo < min_lo_o) min_lo_o = loo; if (hio > max_hi_o) max_hi_o = hio;
            }
            float vmin = keys[1], vmax = keys[m-2];
            printf("  axis %d: even diff max %d (n=%d) odd diff max %d; keys %zu [%g .. %g]\n",
                   ax, max_hi_e - min_lo_e, n, max_hi_o - min_lo_o, m, vmin, vmax);
            /* where do full spans need the keys? */
            float Lmax=-1e30f,Hmin=1e30f; int haveL=0,haveH=0;
            for (size_t j = 0; j < m; ++j) {
                float p[3] = {keys[j], keys[j], keys[j]};
                memset(&s, 0, sizeof s);
                em_coll_probe_0019F1A0(&g, &s, p, 3u << (2*ax));
                int r0 = s.rank[2*ax], r1 = s.rank[2*ax+1];
                int Lok = (he[r0] == min_lo_e) && (r1 == min_lo_o);
                int Hok = (r0 + 1 == max_hi_e) && (ho[r1] == max_hi_o);
                if (Lok) { if (keys[j] > Lmax) Lmax = keys[j]; haveL=1; }
                if (Hok) { if (keys[j] < Hmin) Hmin = keys[j]; haveH=1; }
            }
            printf("          ext %g lowslack %g highslack %g mingap %g L=%d H=%d\n",
                   c.bbox[3+ax]-c.bbox[ax], Lmax-c.bbox[ax], c.bbox[3+ax]-Hmin, Hmin-Lmax, haveL, haveH);
            mingap2 += (double)(Hmin-Lmax)*(Hmin-Lmax) * (Hmin>Lmax);
            free(keys);
        }
        printf("  MINIMUM SEGMENT LENGTH %.1f\n", sqrt(mingap2));
        em_coll_probe_grid_free(&g); em_collision_free(&c);
    }
    return 0;
}
