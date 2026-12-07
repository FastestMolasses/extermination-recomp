/* em_assets.c - the native asset builder's driver: check the disc, run the recipe's steps. */
#include "em_assets.h"
#include "ab_internal.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* The pinned boot ELF (the decomp's CLAUDE.md "Target identity"). */
static const char ELF_SHA1[] = "2cca045edce7db2af2c865bd80b46f79661608f0";

static char g_err[1200];

const char *em_assets_error(void) { return g_err; }
int em_assets_step_count(void) { return ab_nsteps; }
const char *em_assets_step_name(int i) { return i >= 0 && i < ab_nsteps ? ab_step_names[i] : NULL; }
int em_assets_step_native(int i) { return i >= 0 && i < ab_nsteps && ab_step_lookup(ab_step_names[i]) != NULL; }

static int set_err(int code, const char *fmt, const char *a, const char *b)
{
    snprintf(g_err, sizeof g_err, fmt, a, b);
    return code;
}

static int read_file(const char *path, uint8_t **p, size_t *n)
{
    FILE *f = fopen(path, "rb");
    if (!f)
        return -1;
    fseek(f, 0, SEEK_END);
    long len = ftell(f);
    fseek(f, 0, SEEK_SET);
    *p = malloc(len > 0 ? (size_t)len : 1);
    *n = (size_t)len;
    if (!*p || (len > 0 && fread(*p, 1, (size_t)len, f) != (size_t)len)) {
        fclose(f);
        free(*p);
        return -1;
    }
    fclose(f);
    return 0;
}

static int wanted(const em_assets_opts *o, const char *name)
{
    if (!o->only)
        return 1;
    for (const char *const *p = o->only; *p; p++)
        if (!strcmp(*p, name))
            return 1;
    return 0;
}

int em_assets_build_ex(const em_assets_opts *o)
{
    g_err[0] = 0;
    if (!o || !o->disc_path || !o->out_dir)
        return set_err(EM_ASSETS_BUILD_ERR_DISC, "no disc image or output folder given%s%s", "", "");
    ab_ctx *c = calloc(1, sizeof *c);
    if (!c)
        return set_err(EM_ASSETS_BUILD_ERR_STEP, "out of memory%s%s", "", "");
    int rc = EM_ASSETS_BUILD_OK;
    if (ab_disc_map(&c->disc, o->disc_path, c->err, sizeof c->err)) {
        rc = set_err(EM_ASSETS_BUILD_ERR_DISC, "%s%s", c->err, "");
        goto done;
    }
    /* the boot ELF: the disc's, or a given copy (a rebuilt test image); either way the pinned one */
    if (o->elf_path) {
        size_t n;
        if (read_file(o->elf_path, &c->elf_own, &n)) {
            rc = set_err(EM_ASSETS_BUILD_ERR_DISC, "cannot read the boot ELF %s%s", o->elf_path, "");
            goto done;
        }
        c->elf.p = c->elf_own;
        c->elf.n = n;
    } else {
        uint32_t ext, len;
        int dir;
        if (!ab_disc_find(&c->disc, "SCUS_971.12", &ext, &len, &dir) || dir ||
            (uint64_t)ext * 2048 + len > c->disc.n) {
            rc = set_err(EM_ASSETS_BUILD_ERR_DISC, "this disc has no SCUS_971.12: it needs the USA release of "
                         "Extermination (SCUS-97112)%s%s", "", "");
            goto done;
        }
        c->elf.p = c->disc.p + (size_t)ext * 2048;
        c->elf.n = len;
    }
    {
        uint8_t d[20];
        char hex[41];
        ab_sha1(c->elf.p, c->elf.n, d);
        for (int i = 0; i < 20; i++)
            snprintf(hex + 2 * i, 3, "%02x", d[i]);
        if (strcmp(hex, ELF_SHA1)) {
            rc = set_err(EM_ASSETS_BUILD_ERR_DISC, "this disc's SCUS_971.12 is not the one this port is built for: it "
                         "needs the USA release of Extermination (SCUS-97112), unmodified%s%s", "", "");
            goto done;
        }
    }
    if (ab_archive_open(&c->arc, &c->disc, c->err, sizeof c->err)) {
        rc = set_err(EM_ASSETS_BUILD_ERR_DISC, "%s%s", c->err, "");
        goto done;
    }
    snprintf(c->out, sizeof c->out, "%s", o->out_dir);
    {
        size_t n = strlen(c->out);
        while (n > 1 && c->out[n - 1] == '/')
            c->out[--n] = 0;
    }
    if (o->ref_dir)
        snprintf(c->ref, sizeof c->ref, "%s", o->ref_dir);
    if (ab_mkdirs(c->out)) {
        rc = set_err(EM_ASSETS_BUILD_ERR_OUTPUT, "cannot make the output folder %s%s", c->out, "");
        goto done;
    }
    if (o->log_path) {
        c->log = fopen(o->log_path, "w");
        if (!c->log) {
            rc = set_err(EM_ASSETS_BUILD_ERR_OUTPUT, "cannot write the log %s%s", o->log_path, "");
            goto done;
        }
    }
    int total = 0, done_n = 0, missing = 0, failed = 0;
    const char *first_missing = NULL;
    for (int i = 0; i < ab_nsteps; i++)
        if (wanted(o, ab_step_names[i]))
            total++;
    /* the recipe's steps in order, then any "check:" self-checks named in o->only (tools/assetbuild/) */
    int nonly = 0;
    if (o->only)
        while (o->only[nonly])
            nonly++;
    for (int i = 0; i < ab_nsteps + nonly; i++) {
        const char *name = i < ab_nsteps ? ab_step_names[i] : o->only[i - ab_nsteps];
        if (i < ab_nsteps ? !wanted(o, name) : strncmp(name, "check:", 6) != 0)
            continue;
        ab_step_fn fn = ab_step_lookup(name);
        if (i >= ab_nsteps && !fn) {
            rc = set_err(EM_ASSETS_BUILD_ERR_STEP, "no self-check %s%s", name, "");
            goto done;
        }
        if (o->progress && i < ab_nsteps)
            o->progress(done_n, total, name, o->ud);
        if (!fn) {
            if (!missing++)
                first_missing = name;
            done_n++;
            continue;
        }
        jmp_buf jb;
        c->jb = &jb;
        c->step = name;
        if (setjmp(jb) == 0) {
            fn(c);
        } else {
            if (!failed++)
                snprintf(g_err, sizeof g_err, "step %s failed: %s", name, c->err);
            rc = EM_ASSETS_BUILD_ERR_STEP;
            if (!o->keep_going) {
                c->jb = NULL;
                ab_arena_free(c);
                goto done;
            }
        }
        c->jb = NULL;
        ab_arena_free(c);
        if (i < ab_nsteps)
            done_n++;
        if (c->log)
            fflush(c->log);
    }
    if (o->progress)
        o->progress(total, total, NULL, o->ud);
    if (rc == EM_ASSETS_BUILD_OK && missing) {
        snprintf(g_err, sizeof g_err, "%d of %d steps have no native port yet (the first is %s); "
                 "run tools/setup_assets.py for those", missing, total, first_missing);
        rc = EM_ASSETS_BUILD_INCOMPLETE;
    }
done:
    if (c->log)
        fclose(c->log);
    ab_archive_close(&c->arc);
    ab_disc_unmap(&c->disc);
    free(c->elf_own);
    free(c);
    return rc;
}

int em_assets_build(const char *disc_path, const char *out_dir, em_assets_progress_fn progress, void *ud)
{
    em_assets_opts o;
    memset(&o, 0, sizeof o);
    o.disc_path = disc_path;
    o.out_dir = out_dir;
    /* the developer aid the setup stub honours too: a pinned boot ELF for a disc image whose
       SCUS_971.12 was rebuilt (it must still be the original's, by hash) */
    const char *elf = getenv("EM_DISC_ELF");
    o.elf_path = elf && elf[0] ? elf : NULL;
    o.progress = progress;
    o.ud = ud;
    return em_assets_build_ex(&o);
}
