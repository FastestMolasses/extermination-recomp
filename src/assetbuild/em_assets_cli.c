/* em_assets_cli.c - command line over em_assets_build:
 *
 *   build/em_assets --disc /path/to/Extermination.iso --out assets
 *
 * Options: --list (the steps and which are native), --only a,b,c (run these steps),
 * --log FILE (every file each step wrote), --keep-going, --elf FILE (a pinned boot ELF for a disc
 * image whose SCUS_971.12 was rebuilt), --ref DIR (testing: read earlier steps' files from a
 * finished tree). Exit status: em_assets_build's code. */
#include "em_assets.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

static void progress(int done, int total, const char *step, void *ud)
{
    (void)ud;
    if (step)
        printf("[%d/%d] %s\n", done + 1, total, step);
    fflush(stdout);
}

static double now(void)
{
    struct timespec ts;
    timespec_get(&ts, TIME_UTC);
    return (double)ts.tv_sec + ts.tv_nsec * 1e-9;
}

int main(int argc, char **argv)
{
    em_assets_opts o;
    memset(&o, 0, sizeof o);
    o.progress = progress;
    int list = 0;
    const char *only[512];
    int nonly = 0;
    for (int i = 1; i < argc; i++) {
        const char *a = argv[i];
        const char *v = i + 1 < argc ? argv[i + 1] : NULL;
        if (!strcmp(a, "--list")) list = 1;
        else if (!strcmp(a, "--keep-going")) o.keep_going = 1;
        else if (!strcmp(a, "--disc") && v) { o.disc_path = v; i++; }
        else if (!strcmp(a, "--out") && v) { o.out_dir = v; i++; }
        else if (!strcmp(a, "--elf") && v) { o.elf_path = v; i++; }
        else if (!strcmp(a, "--log") && v) { o.log_path = v; i++; }
        else if (!strcmp(a, "--ref") && v) { o.ref_dir = v; i++; }
        else if (!strcmp(a, "--only") && v) {
            char *s = strdup(v);
            for (char *t = strtok(s, ","); t && nonly < 511; t = strtok(NULL, ","))
                only[nonly++] = t;
            i++;
        } else {
            fprintf(stderr, "usage: %s --disc IMAGE.iso --out DIR [--only a,b] [--log FILE] [--keep-going] [--list]\n", argv[0]);
            return 2;
        }
    }
    if (list) {
        int native = 0;
        for (int i = 0; i < em_assets_step_count(); i++) {
            printf("%3d %-40s %s\n", i + 1, em_assets_step_name(i), em_assets_step_native(i) ? "native" : "python");
            native += em_assets_step_native(i);
        }
        printf("%d of %d steps native\n", native, em_assets_step_count());
        return 0;
    }
    if (!o.disc_path || !o.out_dir) {
        fprintf(stderr, "give --disc IMAGE.iso and --out DIR\n");
        return 2;
    }
    if (nonly) {
        only[nonly] = NULL;
        o.only = only;
        for (int k = 0; k < nonly; k++) {
            int found = !strncmp(only[k], "check:", 6);   /* self-checks: tools/assetbuild/check_foundations.py */
            for (int i = 0; i < em_assets_step_count(); i++)
                found |= !strcmp(only[k], em_assets_step_name(i));
            if (!found) {
                fprintf(stderr, "no step named %s; --list shows them\n", only[k]);
                return 2;
            }
        }
    }
    double t0 = now();
    int rc = em_assets_build_ex(&o);
    double t = now() - t0;
    if (rc)
        fprintf(stderr, "em_assets: %s\n", em_assets_error());
    printf("%s in %.1f s\n", rc == 0 ? "done" : rc == EM_ASSETS_BUILD_INCOMPLETE ? "native steps done" : "failed", t);
    return rc;
}
